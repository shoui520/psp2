/*
 * shell_svc_telephony.cpp: SceShellSvc Telephony IPMI channel 0x00050000
 * (86 sync methods 0x050000..0x050055, per-session General/SMS event queues
 * with notify flags 22/23, disconnect cleanup, and SceTelephony client helpers)
 * (3.650.011-CEX: 0x81269C00..0x8126E4EB).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include "../../telephony_plugin/src/general/tel_general_internal.h"
#include <std/string>
#include <std/vector>
#include <std/map>
#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include <ipmi/session.h>
#include <ipmi/client.h>

extern int shellSvcNotifyEvent(IPMI::Session *session, int eventIndex);
extern int shellIncomingDialogServerAsyncDispatch(IPMI::Session *session, SceUInt32 reqId,
						  SceUInt32 methodId, const IPMI::DataInfo *inList,
						  SceUInt32 inCount);

extern "C" {
IPMI::Client *SceShellSvc_B31E7F1C(void);
}

using namespace telephony;

namespace {

static const SceSize kMaxSessionEventQueue = 32;
static const SceSize kMaxSubscribedSessions = 4;
static const int kGeneralEventNotifyBit = 22;
static const int kSmsEventNotifyBit = 23;
static const int kErrTooManyClients = -2146424815;	/* 0x80102011 */
static const int kErrInvalidPointer = -2146424823;	/* 0x80102009 */
static const int kErrUnsupportedMethod = -2147351103;	/* 0x800205C1 */
static const char *s_fallbackUpdateListUrl =
	"http://upd.bf1.jp/update3/psp2-updatelist-err.xml";

/* Wire payload for SMS update-status request (0x050017) */
struct TelIpcSmsUpdateStatusReq {
	SceUInt64 messageId;
	int status;
};

/* Wire payload for network registration info (0x05002D, 0x050043) */
struct TelIpcNetRegistrationInfo {
	int mcc;
	int mnc;
	int networkType;
	int roamingState;
};

/* Wire payload for CheckImsiForOperatorCode (0x05004F) */
struct TelIpcCheckImsiReq {
	int operatorCode;
	int matched;
};

struct TelEventMapHead {
	TelEventMapHead *parent;
	TelEventMapHead *left;
	TelEventMapHead *right;
	IPMI::Session *key;
	void *vecPtr;
	int vecCount;
	int vecLimit;
	unsigned char color;
	unsigned char isNil;
	unsigned short pad;
};

class TelEventQueueMapBase {
public:
	__attribute__((noinline)) TelEventQueueMapBase()
	{
		m_size = 0;
		TelEventMapHead *node = static_cast<TelEventMapHead *>(telMalloc(sizeof(TelEventMapHead)));
		m_head = node;
		if (node != NULL) {
			node->parent = node;
			node->left = node;
			node->right = node;
			node->color = 0;
			m_head->isNil = 1;
		}
	}

	__attribute__((noinline)) ~TelEventQueueMapBase()
	{
		if (m_head != NULL)
			telFree(m_head);
		m_head = reinterpret_cast<TelEventMapHead *>(-1);
		m_size = static_cast<SceSize>(-1);
	}

	TelEventMapHead *m_head;
	SceSize m_size;
};

static paf::thread::Mutex s_generalEventMutex("SceTelIntGenLogicEventData", 0);
static paf::map<IPMI::Session *, paf::vector<TelGeneralLegacyEventRecord> > s_generalEventQueues;

static paf::thread::Mutex s_smsEventMutex("SceTelIntSmsLogicEventData", 0);
static paf::map<IPMI::Session *, paf::vector<TelSmsLegacyEventRecord> > s_smsEventQueues;
static TelEventQueueMapBase s_smsEventQueueAlloc;

static inline __attribute__((always_inline)) const TelephonyPluginFullInterface *telGetPluginInterface()
{
	paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
	if (plugin == NULL)
		return NULL;
	return static_cast<const TelephonyPluginFullInterface *>(plugin->GetInterface(1));
}

static inline __attribute__((always_inline)) TelGeneralLogicServiceInterface *telGetGeneralService()
{
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return NULL;
	return reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
}

static inline __attribute__((always_inline)) TelSmsLogicApiInterface *telGetSmsApi()
{
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return NULL;
	return iface->getSmsApi();
}

/* 0x81269C00: fan out general telephony legacy events to all subscribed IPMI sessions */
static __attribute__((noinline)) void telOnGeneralLegacyEvent(const TelGeneralLegacyEventRecord *record, void *userData)
{
	(void)userData;
	if (record == NULL)
		return;

	s_generalEventMutex.Lock();
	for (paf::map<IPMI::Session *, paf::vector<TelGeneralLegacyEventRecord> >::iterator it =
		     s_generalEventQueues.begin();
	     it != s_generalEventQueues.end(); ++it) {
		if (it->second.size() < kMaxSessionEventQueue)
			it->second.push_back(*record);
		shellSvcNotifyEvent(it->first, kGeneralEventNotifyBit);
	}
	s_generalEventMutex.Unlock();
}

/* 0x81269CF2: fan out SMS legacy events to all subscribed IPMI sessions */
static __attribute__((noinline)) void telOnSmsLegacyEvent(const TelSmsLegacyEventRecord *record, void *userData)
{
	(void)userData;
	if (record == NULL)
		return;

	s_smsEventMutex.Lock();
	for (paf::map<IPMI::Session *, paf::vector<TelSmsLegacyEventRecord> >::iterator it =
		     s_smsEventQueues.begin();
	     it != s_smsEventQueues.end(); ++it) {
		if (it->second.size() < kMaxSessionEventQueue)
			it->second.push_back(*record);
		shellSvcNotifyEvent(it->first, kSmsEventNotifyBit);
	}
	s_smsEventMutex.Unlock();
}

/* 0x81269DF0: unregister session from both general & SMS event fan-out maps */
static __attribute__((noinline)) int telUnregisterSession(IPMI::Session *session)
{
	s_generalEventMutex.Lock();
	paf::map<IPMI::Session *, paf::vector<TelGeneralLegacyEventRecord> >::iterator genIt =
		s_generalEventQueues.find(session);
	if (genIt != s_generalEventQueues.end())
		s_generalEventQueues.erase(genIt);
	if (s_generalEventQueues.size() == 0) {
		TelGeneralLogicServiceInterface *svc = telGetGeneralService();
		if (svc != NULL)
			svc->SetLegacyCallback(NULL, NULL);
	}
	s_generalEventMutex.Unlock();

	s_smsEventMutex.Lock();
	paf::map<IPMI::Session *, paf::vector<TelSmsLegacyEventRecord> >::iterator smsIt =
		s_smsEventQueues.find(session);
	if (smsIt != s_smsEventQueues.end())
		s_smsEventQueues.erase(smsIt);
	if (s_smsEventQueues.size() == 0) {
		TelSmsLogicApiInterface *sms = telGetSmsApi();
		if (sms != NULL)
			sms->SetLegacyCallback(NULL, NULL);
	}
	s_smsEventMutex.Unlock();
	return 0;
}

/* 0x81269F66: register session (max 4 concurrent subscribers) */
static __attribute__((noinline)) int telRegisterSession(IPMI::Session *session)
{
	if (telGetPluginInterface() == NULL)
		return TEL_ERR_NOT_FOUND;

	int err = 0;

	s_generalEventMutex.Lock();
	if (s_generalEventQueues.size() == 0) {
		TelGeneralLogicServiceInterface *svc = telGetGeneralService();
		if (svc == NULL) {
			s_generalEventMutex.Unlock();
			telUnregisterSession(session);
			return TEL_ERR_NOT_FOUND;
		}
		err = svc->SetLegacyCallback(telOnGeneralLegacyEvent, NULL).GetCode();
		if (err != 0) {
			s_generalEventMutex.Unlock();
			telUnregisterSession(session);
			return err;
		}
	} else {
		if (s_generalEventQueues.find(session) != s_generalEventQueues.end()) {
			s_generalEventMutex.Unlock();
			return 0;
		}
		if (s_generalEventQueues.size() >= kMaxSubscribedSessions) {
			s_generalEventMutex.Unlock();
			telUnregisterSession(session);
			return kErrTooManyClients;
		}
	}
	paf::vector<TelGeneralLegacyEventRecord> genQueue;
	genQueue.reserve(kMaxSessionEventQueue);
	s_generalEventQueues.insert(
		paf::pair<IPMI::Session *, paf::vector<TelGeneralLegacyEventRecord> >(
			session, genQueue));
	s_generalEventMutex.Unlock();

	s_smsEventMutex.Lock();
	if (s_smsEventQueues.size() == 0) {
		TelSmsLogicApiInterface *sms = telGetSmsApi();
		if (sms == NULL) {
			s_smsEventMutex.Unlock();
			telUnregisterSession(session);
			return TEL_ERR_NOT_FOUND;
		}
		err = sms->SetLegacyCallback(telOnSmsLegacyEvent, NULL);
		if (err != 0) {
			s_smsEventMutex.Unlock();
			telUnregisterSession(session);
			return err;
		}
	} else {
		if (s_smsEventQueues.find(session) != s_smsEventQueues.end()) {
			s_smsEventMutex.Unlock();
			return 0;
		}
		if (s_smsEventQueues.size() >= kMaxSubscribedSessions) {
			s_smsEventMutex.Unlock();
			telUnregisterSession(session);
			return kErrTooManyClients;
		}
	}
	paf::vector<TelSmsLegacyEventRecord> smsQueue;
	smsQueue.reserve(kMaxSessionEventQueue);
	s_smsEventQueues.insert(
		paf::pair<IPMI::Session *, paf::vector<TelSmsLegacyEventRecord> >(
			session, smsQueue));
	s_smsEventMutex.Unlock();
	return 0;
}

/* 0x8126A206: pop next general legacy event for session */
static __attribute__((noinline)) int telPopGeneralEvent(IPMI::Session *session, void *outRecord, int *outRemaining)
{
	int err = TEL_ERR_NOT_FOUND;
	if (outRemaining != NULL)
		*outRemaining = 0;

	s_generalEventMutex.Lock();
	paf::map<IPMI::Session *, paf::vector<TelGeneralLegacyEventRecord> >::iterator it =
		s_generalEventQueues.find(session);
	if (it != s_generalEventQueues.end() && !it->second.empty()) {
		if (outRecord != NULL) {
			sce_paf_memcpy(outRecord, &it->second[0],
				       sizeof(TelGeneralLegacyEventRecord));
		}
		it->second.erase(it->second.begin());
		if (outRemaining != NULL)
			*outRemaining = (int)it->second.size();
		err = 0;
	}
	s_generalEventMutex.Unlock();
	return err;
}

/* 0x8126A2EC: pop next SMS legacy event for session */
static __attribute__((noinline)) int telPopSmsEvent(IPMI::Session *session, void *outRecord, int *outRemaining)
{
	int err = TEL_ERR_NOT_FOUND;
	if (outRemaining != NULL)
		*outRemaining = 0;

	s_smsEventMutex.Lock();
	paf::map<IPMI::Session *, paf::vector<TelSmsLegacyEventRecord> >::iterator it =
		s_smsEventQueues.find(session);
	if (it != s_smsEventQueues.end() && !it->second.empty()) {
		if (outRecord != NULL) {
			sce_paf_memcpy(outRecord, &it->second[0],
				       sizeof(TelSmsLegacyEventRecord));
		}
		it->second.erase(it->second.begin());
		if (outRemaining != NULL)
			*outRemaining = (int)it->second.size();
		err = 0;
	}
	s_smsEventMutex.Unlock();
	return err;
}

static inline __attribute__((always_inline)) void telCopyStringField(void *dst, SceSize dstSize, const paf::string &src)
{
	if (dst == NULL || dstSize == 0)
		return;
	sce_paf_memset(dst, 0, dstSize);
	sce_paf_strncpy(static_cast<char *>(dst), src.c_str(), dstSize - 1);
}

static inline __attribute__((always_inline)) void telPackNetRegistration(const TelNetworkInfo &netInfo, void *outBuf)
{
	if (outBuf == NULL)
		return;
	TelIpcNetRegistrationInfo packed;
	sce_paf_memset(&packed, 0, sizeof(packed));
	TelephonyPlmn plmn;
	netInfo.GetPlmn(&plmn);
	packed.mcc = plmn.GetMcc();
	packed.mnc = plmn.GetMnc();
	netInfo.GetMappedNetworkType(&packed.networkType);
	netInfo.GetMappedRoamingState(&packed.roamingState);
	sce_paf_memcpy(outBuf, &packed, sizeof(packed));
}

/* ------------------------------------------------------------------
 * Per-method Telephony IPMI handlers (0x8126A1FE, 0x8126A3DA..0x8126D1E0)
 * ------------------------------------------------------------------ */

/* 0x8126A1FE */
static __attribute__((noinline)) int telIpcUnregisterSession(IPMI::Session *session)
{
	return telUnregisterSession(session);
}

/* 0x8126A3DA */
static __attribute__((noinline)) int telIpcGetGeneralLogicState(void *server, IPMI::Session *session, int *outState)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	int state;
	int ret = svc->GetGeneralLogicState(&state).GetCode();
	if (ret == 0)
		*outState = state;
	return ret;
}

/* 0x8126A45A */
static __attribute__((noinline)) int telIpcSmsGetServiceState(void *server, IPMI::Session *session, int *outState)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	if (iface->getSmsApi() == NULL)
		return TEL_ERR_NOT_FOUND;
	*outState = 0;
	return 0;
}

/* 0x8126A49A */
static __attribute__((noinline)) int telIpcSetFlightMode(void *server, IPMI::Session *session, int flightMode)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetFlightMode(flightMode).GetCode();
}

/* 0x8126A516 */
static __attribute__((noinline)) int telIpcGetFlightMode(int *outEnabled)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outEnabled == NULL)
		return TEL_ERR_NOT_FOUND;
	bool enabled = false;
	int result = svc->GetFlightMode(&enabled).GetCode();
	*outEnabled = enabled ? 1 : 0;
	return result;
}

/* 0x8126A59C */
static __attribute__((noinline)) int telIpcSetEnableWwan(void *server, IPMI::Session *session, int enableWwan)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetEnableWwan(enableWwan != 0).GetCode();
}

/* 0x8126A618 */
static __attribute__((noinline)) int telIpcGetEnableWwan(int *outEnabled)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outEnabled == NULL)
		return TEL_ERR_NOT_FOUND;
	bool enabled = false;
	int result = svc->GetEnableWwan(&enabled).GetCode();
	*outEnabled = enabled ? 1 : 0;
	return result;
}

/* 0x8126A696 */
static __attribute__((noinline)) int telIpcGetPhoneNumber(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	TelPhoneNumber number;
	int result = svc->GetPhoneNumber(&number).GetCode();
	telCopyStringField(outBuf, 33, paf::string(number.GetDigits()));
	return result;
}

/* 0x8126A742 */
static __attribute__((noinline)) int telIpcGetImei(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string imei;
	int result = svc->GetImei(&imei).GetCode();
	telCopyStringField(outBuf, 33, imei);
	return result;
}

/* 0x8126A7F2 */
static __attribute__((noinline)) int telIpcGetIccid(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string iccid;
	int result = svc->GetIccid(&iccid).GetCode();
	telCopyStringField(outBuf, 21, iccid);
	return result;
}

/* 0x8126A8A2 */
static __attribute__((noinline)) int telIpcVerifyPin(const char *pinText)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string pinStr(pinText);
	TelPinCode pin(pinStr);
	return svc->VerifyPin(pin).GetCode();
}

/* 0x8126A968 */
static __attribute__((noinline)) int telIpcUnblockPin(const char *pukText, const char *newPinText)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string pukStr(pukText);
	paf::string newPinStr(newPinText);
	TelUnblockPinInfo unblock(pukStr, newPinStr);
	return svc->UnblockPin(unblock).GetCode();
}

/* 0x8126AA8A */
static __attribute__((noinline)) int telIpcSetPinProtection(int enableProtection, const char *pinText)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string pinStr(pinText);
	TelPinCode pin(pinStr);
	return svc->SetPinProtection(enableProtection != 0, pin).GetCode();
}

/* 0x8126AB66 */
static __attribute__((noinline)) int telIpcGetPinProtection(int *outEnabled)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outEnabled == NULL)
		return TEL_ERR_NOT_FOUND;
	bool enabled = false;
	int result = svc->GetPinProtection(&enabled).GetCode();
	*outEnabled = enabled ? 1 : 0;
	return result;
}

/* 0x8126ABE4 */
static __attribute__((noinline)) int telIpcGetPinStatus(void *server, IPMI::Session *session, int *outStatus)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	int status;
	int ret = svc->GetPinStatus(&status).GetCode();
	*outStatus = status;
	return ret;
}

/* 0x8126AC60 */
static __attribute__((noinline)) int telIpcGetPinRemain(int *outRemain)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRemain == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetPinRemain(outRemain).GetCode();
}

/* 0x8126ACDE */
static __attribute__((noinline)) int telIpcChangePinCode(const char *oldPinText, const char *newPinText)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string oldPinStr(oldPinText);
	paf::string newPinStr(newPinText);
	TelPinCode oldPin(oldPinStr);
	TelPinCode newPin(newPinStr);
	return svc->ChangePinCode(oldPin, newPin).GetCode();
}

/* 0x8126AE00 */
static __attribute__((noinline)) int telIpcSmsGetDbPath(void *outBuf)
{
	TelSmsLogicApiInterface *sms = telGetSmsApi();
	if (sms == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string dbPath;
	int result = sms->GetDbPath(&dbPath).GetCode();
	telCopyStringField(outBuf, 128, dbPath);
	return result;
}

/* 0x8126AEAE */
static __attribute__((noinline)) int telIpcSmsSendSms(SceUInt64 rawMessageId)
{
	TelSmsLogicApiInterface *sms = telGetSmsApi();
	if (sms == NULL)
		return TEL_ERR_NOT_FOUND;
	TelSmsMessageId msgId(rawMessageId);
	return sms->SendSms(msgId);
}

/* 0x8126AF32 */
static __attribute__((noinline)) int telIpcSmsResendSms(SceUInt64 rawMessageId)
{
	TelSmsLogicApiInterface *sms = telGetSmsApi();
	if (sms == NULL)
		return TEL_ERR_NOT_FOUND;
	TelSmsMessageId msgId(rawMessageId);
	return sms->ResendSms(msgId);
}

/* 0x8126AFB6 */
static __attribute__((noinline)) int telIpcSmsUpdateSmsStatus(const TelIpcSmsUpdateStatusReq *req)
{
	TelSmsLogicApiInterface *sms = telGetSmsApi();
	if (sms == NULL || req == NULL)
		return TEL_ERR_NOT_FOUND;
	TelSmsMessageId msgId(req->messageId);
	return sms->UpdateSmsStatus(msgId, req->status);
}

/* 0x8126B040 */
static __attribute__((noinline)) int telIpcSmsDeleteSmsList(const SceUInt64 *rawIds, SceSize count)
{
	TelSmsLogicApiInterface *sms = telGetSmsApi();
	if (sms == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::vector<TelSmsMessageId> ids;
	for (SceSize idx = 0; idx < count; ++idx)
		ids.push_back(TelSmsMessageId(rawIds[idx]));
	return sms->DeleteSmsList(ids);
}

/* 0x8126B144 */
static __attribute__((noinline)) int telIpcSmsDeleteAllSms(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelSmsLogicApiInterface *sms = iface->getSmsApi();
	if (sms == NULL)
		return TEL_ERR_NOT_FOUND;
	return sms->DeleteAllSms();
}

/* 0x8126B184 */
static __attribute__((noinline)) int telIpcSetApnInfoTemp(const char *rawRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	TelephonyOperator apnOp;
	apnOp.SetFromRawRecord(rawRecord);
	return svc->SetApnInfo(apnOp, false).GetCode();
}

/* 0x8126B21C */
static __attribute__((noinline)) int telIpcSetApnInfoSave(const char *rawRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	TelephonyOperator apnOp;
	apnOp.SetFromRawRecord(rawRecord);
	return svc->SetApnInfo(apnOp, true).GetCode();
}

/* 0x8126B2B4 */
static __attribute__((noinline)) int telIpcSetApnInfoWithBillingPlan(const TelOperatorApnRawRecord *rawRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	TelOperatorApnInfo apnInfo;
	apnInfo.UnpackFromRaw(rawRecord);
	return svc->SetApnInfoWithBillingPlan(apnInfo, true).GetCode();
}

/* 0x8126B34C */
static __attribute__((noinline)) int telIpcGetUnsupportedProfile(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetUnsupportedProfile().GetCode();
}

/* 0x8126B3C0 */
static __attribute__((noinline)) int telIpcRestoreApnInfo(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->RestoreApnInfo().GetCode();
}

/* 0x8126B434 */
static __attribute__((noinline)) int telIpcGetMccMncOfImsi(int *outPair)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outPair == NULL)
		return TEL_ERR_NOT_FOUND;
	TelephonyPlmn plmn;
	int result = svc->GetMccMncOfImsi(&plmn).GetCode();
	outPair[0] = plmn.GetMcc();
	outPair[1] = plmn.GetMnc();
	return result;
}

/* 0x8126B4F4 */
static __attribute__((noinline)) int telIpcGetProductTargetOperator(void *server, IPMI::Session *session, int *outOperator)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	int op;
	int ret = svc->GetProductTargetOperator(&op).GetCode();
	if (ret == 0)
		*outOperator = op;
	return ret;
}

/* 0x8126B574 */
static __attribute__((noinline)) int telIpcGetOperatorProfileCount(int *outCount)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outCount == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetOperatorProfileCount(outCount).GetCode();
}

/* 0x8126B604 */
static __attribute__((noinline)) int telIpcGetOperatorProfile(int index, TelOperatorProfileRawRecord *outRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRecord == NULL)
		return TEL_ERR_NOT_FOUND;
	TelOperatorProfile profile;
	int result = svc->GetOperatorProfile(index, &profile).GetCode();
	profile.PackToRaw(outRecord);
	return result;
}

/* 0x8126B6A6 */
static __attribute__((noinline)) int telIpcGetApnInfoListCount(void *server, IPMI::Session *session, int *outCount)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	int count = 0;
	int ret = svc->GetApnInfoListCount(&count).GetCode();
	if (ret == 0)
		*outCount = count;
	return ret;
}

/* 0x8126B72A */
static __attribute__((noinline)) int telIpcGetApnInfoListItem(int index, TelOperatorApnRawRecord *outRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRecord == NULL)
		return TEL_ERR_NOT_FOUND;
	TelOperatorApnInfo apnItem;
	int result = svc->GetApnInfoListItem(index, &apnItem).GetCode();
	apnItem.PackToRaw(outRecord);
	return result;
}

/* 0x8126B7CC */
static __attribute__((noinline)) int telIpcGetCurrentApnInfo(TelOperatorApnRawRecord *outRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRecord == NULL)
		return TEL_ERR_NOT_FOUND;
	TelephonyOperator apnOp;
	int result = svc->GetCurrentApnInfo(&apnOp).GetCode();
	TelOperatorApnInfo apnInfo(apnOp);
	apnInfo.PackToRaw(outRecord);
	return result;
}

/* 0x8126B868 */
static __attribute__((noinline)) int telIpcRemoveCurrentApnInfo(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->RemoveCurrentApnInfo().GetCode();
}

/* 0x8126B8DE */
static __attribute__((noinline)) int telIpcStartNetworkScan(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->StartNetworkScan().GetCode();
}

/* 0x8126B954 */
static __attribute__((noinline)) int telIpcAbortNetworkScan(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->AbortNetworkScan().GetCode();
}

/* 0x8126B9CA */
static __attribute__((noinline)) int telIpcGetNetworkScanInfoCount(void *server, IPMI::Session *session, int *outCount)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	int count = 0;
	int ret = svc->GetNetworkScanInfoCount(&count).GetCode();
	if (ret == 0)
		*outCount = count;
	return ret;
}

/* 0x8126BA50 */
static __attribute__((noinline)) int telIpcGetNetworkScanInfo(int index, TelNetScanRawRecord *outRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRecord == NULL)
		return TEL_ERR_NOT_FOUND;
	TelNetScanInfo scanItem;
	int result = svc->GetNetworkScanInfo(index, &scanItem).GetCode();
	scanItem.PackToRaw(outRecord);
	return result;
}

/* 0x8126BAF2 */
static __attribute__((noinline)) int telIpcSetNetRegisterAuto(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetNetRegisterAuto().GetCode();
}

/* 0x8126BB68 */
static __attribute__((noinline)) int telIpcSetNetRegisterInfo(const TelNetScanRawRecord *rawRecord)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	TelNetScanInfo scanTarget;
	scanTarget.UnpackFromRaw(rawRecord);
	return svc->SetNetRegisterInfo(scanTarget).GetCode();
}

/* 0x8126BBF8 */
static __attribute__((noinline)) int telIpcGetNetRegistrationInfo(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	TelNetworkInfo netInfo;
	int result = svc->GetNetRegistrationInfo(&netInfo).GetCode();
	telPackNetRegistration(netInfo, outBuf);
	return result;
}

/* 0x8126BCDC */
static __attribute__((noinline)) int telIpcGetSavedNetworkSelection(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	TelNetworkInfo netInfo;
	int result = svc->GetSavedNetworkSelection(&netInfo).GetCode();
	telPackNetRegistration(netInfo, outBuf);
	return result;
}

/* 0x8126BDC0 */
static __attribute__((noinline)) int telIpcSetRegistrationAppNetMode(void *server, IPMI::Session *session, int netMode)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetRegistrationAppNetMode(netMode).GetCode();
}

/* 0x8126BE3A */
static __attribute__((noinline)) int telIpcSetDataRoamingPermission(void *server, IPMI::Session *session, int allowRoaming)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetDataRoamingPermission(allowRoaming != 0).GetCode();
}

/* 0x8126BEB8 */
static __attribute__((noinline)) int telIpcGetDataRoamingPermission(int *outAllowed)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outAllowed == NULL)
		return TEL_ERR_NOT_FOUND;
	bool allowed = false;
	int result = svc->GetDataRoamingPermission(&allowed).GetCode();
	*outAllowed = allowed ? 1 : 0;
	return result;
}

/* 0x8126BF40 */
static __attribute__((noinline)) int telIpcSetDataRoamingDefinition(void *server, IPMI::Session *session, int definition)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetDataRoamingDefinition(definition).GetCode();
}

/* 0x8126BFBE */
static __attribute__((noinline)) int telIpcCheckSimCondition(int *outCondition)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outCondition == NULL)
		return TEL_ERR_NOT_FOUND;
	*outCondition = svc->CheckSimCondition().GetCode();
	return 0;
}

/* 0x8126C036 */
static __attribute__((noinline)) int telIpcGetControlKeyState(void *server, IPMI::Session *session, int *outState)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetControlKeyState(outState).GetCode();
}

/* 0x8126C0B0 */
static __attribute__((noinline)) int telIpcGetControlKeyBlockType(void *server, IPMI::Session *session, int *outBlockType)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetControlKeyBlockType(outBlockType).GetCode();
}

/* 0x8126C12A */
static __attribute__((noinline)) int telIpcGetNetworkStatusReport(void)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string report;
	return svc->GetNetworkStatusReport(&report).GetCode();
}

/* 0x8126C1A6 */
static __attribute__((noinline)) int telIpcGetDeviceInfoReport(void)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string report;
	return svc->GetDeviceInfoReport(&report).GetCode();
}

/* 0x8126C21C */
static __attribute__((noinline)) int telIpcGetIsComExist(int *outExists)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outExists == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetIsComExist(outExists).GetCode();
}

/* 0x8126C296 */
static __attribute__((noinline)) int telIpcGetIsApnInit(int *outInitialized)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outInitialized == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetIsApnInit(outInitialized).GetCode();
}

/* 0x8126C310 */
static __attribute__((noinline)) int telIpcIsOpenSimModel(int *outOpenModel)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outOpenModel == NULL)
		return TEL_ERR_NOT_FOUND;
	bool openModel = false;
	int result = svc->IsOpenSimModel(&openModel).GetCode();
	*outOpenModel = openModel ? 1 : 0;
	return result;
}

/* 0x8126C38A */
static __attribute__((noinline)) int telIpcGetNetworkSelectionMode(int *outMode)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outMode == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetNetworkSelectionMode(outMode).GetCode();
}

/* 0x8126C404 */
static __attribute__((noinline)) int telIpcGetConditionError(int *outErrorCode)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outErrorCode == NULL)
		return TEL_ERR_NOT_FOUND;
	TelephonyResult condErr(TEL_OK);
	int result = svc->GetConditionError(&condErr).GetCode();
	*outErrorCode = condErr.GetCode();
	return result;
}

/* 0x8126C49C */
static __attribute__((noinline)) int telIpcDeactivateSimLock(const char *keyText)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string keyStr(keyText);
	TelCarrierLockKey key(keyStr);
	return svc->DeactivateSimLock(key).GetCode();
}

/* 0x8126C570 */
static __attribute__((noinline)) int telIpcUnblockSimLock(const char *keyText)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string keyStr(keyText);
	TelControlKey key(keyStr);
	return svc->UnblockSimLock(key).GetCode();
}

/* 0x8126C644 */
static __attribute__((noinline)) int telIpcGetSimLockDeactivateRemain(int *outRemain)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRemain == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetSimLockDeactivateRemain(outRemain).GetCode();
}

/* 0x8126C6BE */
static __attribute__((noinline)) int telIpcGetSimLockUnblockRemain(int *outRemain)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outRemain == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetSimLockUnblockRemain(outRemain).GetCode();
}

/* 0x8126C738 */
static __attribute__((noinline)) int telIpcGetCurrentSignalLevel(int *outLevel)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outLevel == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetCurrentSignalLevel(outLevel).GetCode();
}

/* 0x8126C7B6 */
static __attribute__((noinline)) int telIpcSetBillingPlan(void *server, IPMI::Session *session, int billingPlan)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetBillingPlan(&billingPlan).GetCode();
}

/* 0x8126C832 */
static __attribute__((noinline)) int telIpcGetBillingPlan(int *outPlan)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outPlan == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetBillingPlan(outPlan).GetCode();
}

/* 0x8126C8B0 */
static __attribute__((noinline)) int telIpcSetDebugLogEnabled(void *server, IPMI::Session *session, int enabled)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetDebugLogEnabled(enabled != 0).GetCode();
}

/* 0x8126C934 */
static __attribute__((noinline)) int telIpcReadDebugLogLine(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string line;
	int result = svc->ReadDebugLogLine(&line).GetCode();
	telCopyStringField(outBuf, 257, line);
	return result;
}

/* 0x8126C9EA */
static __attribute__((noinline)) int telIpcSetDebugDiagFlag(void *server, IPMI::Session *session, int diagFlag)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetDebugDiagFlag(&diagFlag).GetCode();
}

/* 0x8126CA64 */
static __attribute__((noinline)) int telIpcGetDebugDiagFlag(int *outDiagFlag)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outDiagFlag == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetDebugDiagFlag(outDiagFlag).GetCode();
}

/* 0x8126CADE */
static __attribute__((noinline)) int telIpcSetDebugForceFlag(void *server, IPMI::Session *session, int forceFlag)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->SetDebugForceFlag(&forceFlag).GetCode();
}

/* 0x8126CB84 */
static __attribute__((noinline)) int telIpcGetDebugForceFlag(int *outForceFlag)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outForceFlag == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetDebugForceFlag(outForceFlag).GetCode();
}

/* 0x8126CC30 */
static __attribute__((noinline)) int telIpcIsSimActivated(int *outActivated)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outActivated == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->IsSimActivated(outActivated).GetCode();
}

/* 0x8126CCAA */
static __attribute__((noinline)) int telIpcGetLatestArchiveVersion(SceUInt32 *outVersion)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outVersion == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetLatestArchiveVersion(outVersion).GetCode();
}

/* 0x8126CD24 */
static __attribute__((noinline)) int telIpcGetArchiveVersion(SceUInt32 *outVersion)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outVersion == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetArchiveVersion(outVersion).GetCode();
}

/* 0x8126CD9E */
static __attribute__((noinline)) int telIpcCheckComVersion(int *outMatches)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outMatches == NULL)
		return TEL_ERR_NOT_FOUND;
	bool matches = false;
	int result = svc->CheckComVersion(&matches).GetCode();
	*outMatches = matches ? 1 : 0;
	return result;
}

/* 0x8126CE34 */
static __attribute__((noinline)) int telIpcReleasePdpContext(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->ReleasePdpContext().GetCode();
}

/* 0x8126CEB0 */
static __attribute__((noinline)) int telIpcCheckImsiForOperatorCode(const TelIpcCheckImsiReq *req)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || req == NULL)
		return TEL_ERR_NOT_FOUND;
	int opCode = req->operatorCode;
	bool matched = false;
	return svc->CheckImsiForOperatorCode(&opCode, &matched).GetCode();
}

/* 0x8126CF28 */
static __attribute__((noinline)) int telIpcStartApnListDownload(void *server, IPMI::Session *session)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->StartApnListDownload().GetCode();
}

/* 0x8126CFA4 */
static __attribute__((noinline)) int telIpcCheckContentDownloadAllowed(void *server, IPMI::Session *session, int serviceType)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->CheckContentDownloadAllowed(serviceType).GetCode();
}

/* 0x8126D01E */
static __attribute__((noinline)) int telIpcGetDownloadSizeLimit(unsigned int serviceType, SceInt64 *outLimitBytes)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outLimitBytes == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->GetDownloadSizeLimit(serviceType, outLimitBytes).GetCode();
}

/* 0x8126D0B4 */
static __attribute__((noinline)) int telIpcCheckRoamingDownloadAllowed(void *server, IPMI::Session *session, unsigned int serviceType)
{
	(void)server;
	(void)session;
	const TelephonyPluginFullInterface *iface = telGetPluginInterface();
	if (iface == NULL)
		return TEL_ERR_NOT_FOUND;
	TelGeneralLogicServiceInterface *svc =
		reinterpret_cast<TelGeneralLogicServiceInterface *>(iface->getGeneralService());
	if (svc == NULL)
		return TEL_ERR_NOT_FOUND;
	return svc->CheckRoamingDownloadAllowed(serviceType).GetCode();
}

/* 0x8126D12E */
static __attribute__((noinline)) int telIpcGetModemFirmwareVersion(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string fwVer;
	int result = svc->GetModemFirmwareVersion(&fwVer).GetCode();
	telCopyStringField(outBuf, 33, fwVer);
	return result;
}

/* 0x8126D1E0 */
static __attribute__((noinline)) int telIpcGetUpdateListUrl(void *outBuf)
{
	TelGeneralLogicServiceInterface *svc = telGetGeneralService();
	if (svc == NULL || outBuf == NULL)
		return TEL_ERR_NOT_FOUND;
	paf::string url;
	int result = svc->GetUpdateListUrl(&url).GetCode();
	telCopyStringField(outBuf, 128, url);
	return result;
}

/* 0x8126D372: sync dispatcher implementation for methods 0x050000..0x050055 */
static __attribute__((noinline)) int telIpcDispatchSyncImpl(IPMI::Session *session, SceUInt32 methodId,
				  const IPMI::DataInfo *inList, SceUInt32 inCount,
				  IPMI::BufferInfo *outList, SceUInt32 outCount)
{
	int result = TEL_ERR_NOT_FOUND;
	switch (methodId) {
	case 0x050000:
		result = telRegisterSession(session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050001:
		result = telIpcUnregisterSession(session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050002:
		result = telPopGeneralEvent(session,
					    (outCount > 0) ? outList[0].pBuffer : NULL,
					    (outCount > 1) ? static_cast<int *>(outList[1].pBuffer) : NULL);
		if (outCount > 1)
			outList[1].outSize = sizeof(int);
		outList[0].outSize = sizeof(TelGeneralLegacyEventRecord);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050003:
		result = telPopSmsEvent(session,
					(outCount > 0) ? outList[0].pBuffer : NULL,
					(outCount > 1) ? static_cast<int *>(outList[1].pBuffer) : NULL);
		if (outCount > 1)
			outList[1].outSize = sizeof(int);
		outList[0].outSize = sizeof(TelSmsLegacyEventRecord);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050004:
		result = telIpcGetGeneralLogicState(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050005:
		result = telIpcSmsGetServiceState(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050006:
		if (inCount > 1)
			result = telIpcSetFlightMode(NULL, session, *static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050007:
		result = telIpcGetFlightMode(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050008:
		if (inCount > 1)
			result = telIpcSetEnableWwan(NULL, session, *static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050009:
		result = telIpcGetEnableWwan(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05000A:
		result = telIpcGetPhoneNumber((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 33;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05000B:
		result = telIpcGetImei((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 33;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05000C:
		result = telIpcGetIccid((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 21;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05000D:
		if (inCount > 1)
			result = telIpcVerifyPin(static_cast<const char *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05000E:
		if (inCount > 2)
			result = telIpcUnblockPin(static_cast<const char *>(inList[1].pData),
						  static_cast<const char *>(inList[2].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05000F:
		if (inCount > 2)
			result = telIpcSetPinProtection(*static_cast<const int *>(inList[0].pData),
							static_cast<const char *>(inList[2].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050010:
		result = telIpcGetPinProtection(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050011:
		result = telIpcGetPinStatus(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050012:
		result = telIpcGetPinRemain(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050013:
		if (inCount > 2)
			result = telIpcChangePinCode(static_cast<const char *>(inList[1].pData),
						     static_cast<const char *>(inList[2].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050014:
		result = telIpcSmsGetDbPath((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 128;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050015:
		if (inCount > 0)
			result = telIpcSmsSendSms(*static_cast<const SceUInt64 *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050016:
		if (inCount > 0)
			result = telIpcSmsResendSms(*static_cast<const SceUInt64 *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050017:
		if (inCount > 0)
			result = telIpcSmsUpdateSmsStatus(
				static_cast<const TelIpcSmsUpdateStatusReq *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050018:
		if (inCount > 0)
			result = telIpcSmsDeleteSmsList(
				static_cast<const SceUInt64 *>(inList[0].pData),
				inList[0].dataSize / sizeof(SceUInt64));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050019:
		result = telIpcSmsDeleteAllSms(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05001A:
		if (inCount > 1)
			result = telIpcSetApnInfoTemp(static_cast<const char *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05001B:
		if (inCount > 1)
			result = telIpcSetApnInfoSave(static_cast<const char *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05001C:
		if (inCount > 1)
			result = telIpcSetApnInfoWithBillingPlan(
				static_cast<const TelOperatorApnRawRecord *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05001D:
		result = telIpcGetUnsupportedProfile(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05001E:
		result = telIpcRestoreApnInfo(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05001F:
		if (outCount > 0) {
			result = telIpcGetMccMncOfImsi(static_cast<int *>(outList[0].pBuffer));
			outList[0].outSize = 8;
		}
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050020:
		result = telIpcGetProductTargetOperator(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050021:
		result = telIpcGetOperatorProfileCount(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050022:
		if (inCount > 0 && outCount > 0)
			result = telIpcGetOperatorProfile(
				*static_cast<const int *>(inList[0].pData),
				static_cast<TelOperatorProfileRawRecord *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(TelOperatorProfileRawRecord);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050023:
		result = telIpcGetApnInfoListCount(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050024:
		if (inCount > 0 && outCount > 0)
			result = telIpcGetApnInfoListItem(
				*static_cast<const int *>(inList[0].pData),
				static_cast<TelOperatorApnRawRecord *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(TelOperatorApnRawRecord);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050025:
		result = telIpcGetCurrentApnInfo(
			(outCount > 0) ? static_cast<TelOperatorApnRawRecord *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = sizeof(TelOperatorApnRawRecord);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050026:
		result = telIpcRemoveCurrentApnInfo(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050027:
		result = telIpcStartNetworkScan(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050028:
		result = telIpcAbortNetworkScan(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050029:
		result = telIpcGetNetworkScanInfoCount(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05002A:
		if (inCount > 0 && outCount > 0)
			result = telIpcGetNetworkScanInfo(
				*static_cast<const int *>(inList[0].pData),
				static_cast<TelNetScanRawRecord *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(TelNetScanRawRecord);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05002B:
		result = telIpcSetNetRegisterAuto(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05002C:
		if (inCount > 1)
			result = telIpcSetNetRegisterInfo(
				static_cast<const TelNetScanRawRecord *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05002D:
		result = telIpcGetNetRegistrationInfo((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = sizeof(TelIpcNetRegistrationInfo);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05002E:
		if (inCount > 0)
			result = telIpcSetRegistrationAppNetMode(NULL, session,
				*static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05002F:
		if (inCount > 0)
			result = telIpcSetDataRoamingPermission(NULL, session,
				*static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050030:
		result = telIpcGetDataRoamingPermission(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050031:
		if (inCount > 0)
			result = telIpcSetDataRoamingDefinition(NULL, session,
				*static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050032:
		result = telIpcCheckSimCondition(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050033:
		result = telIpcGetControlKeyState(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050034:
		result = telIpcGetControlKeyBlockType(NULL, session,
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050035:
		result = telIpcGetNetworkStatusReport();
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050036:
		result = telIpcGetDeviceInfoReport();
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050037:
		result = telIpcGetIsComExist(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050038:
		result = telIpcGetIsApnInit(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050039:
		result = telIpcIsOpenSimModel(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05003A:
		result = telIpcGetNetworkSelectionMode(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05003B:
		result = telIpcGetConditionError(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05003C:
		if (inCount > 1)
			result = telIpcDeactivateSimLock(static_cast<const char *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05003D:
		if (inCount > 1)
			result = telIpcUnblockSimLock(static_cast<const char *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05003E:
		result = telIpcGetSimLockDeactivateRemain(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05003F:
		result = telIpcGetSimLockUnblockRemain(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050040:
		result = telIpcGetCurrentSignalLevel(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050041:
		if (inCount > 0)
			result = telIpcSetBillingPlan(NULL, session, *static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050042:
		result = telIpcGetBillingPlan(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050043:
		result = telIpcGetSavedNetworkSelection((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = sizeof(TelIpcNetRegistrationInfo);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050044:
		if (inCount > 0)
			result = telIpcSetDebugLogEnabled(NULL, session, *static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050045:
		result = telIpcReadDebugLogLine((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 257;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050046:
		if (inCount > 0)
			result = telIpcSetDebugDiagFlag(NULL, session, *static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050047:
		result = telIpcGetDebugDiagFlag(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050048:
		if (inCount > 0)
			result = telIpcSetDebugForceFlag(NULL, session, *static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050049:
		result = telIpcGetDebugForceFlag(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05004A:
		result = telIpcIsSimActivated(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05004B:
		result = telIpcGetLatestArchiveVersion(
			(outCount > 0) ? static_cast<SceUInt32 *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05004C:
		result = telIpcGetArchiveVersion(
			(outCount > 0) ? static_cast<SceUInt32 *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05004D:
		result = telIpcCheckComVersion(
			(outCount > 0) ? static_cast<int *>(outList[0].pBuffer) : NULL);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05004E:
		result = telIpcReleasePdpContext(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x05004F:
		if (inCount > 1)
			result = telIpcCheckImsiForOperatorCode(
				static_cast<const TelIpcCheckImsiReq *>(inList[1].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050050:
		result = telIpcStartApnListDownload(NULL, session);
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050051:
		if (inCount > 0)
			result = telIpcCheckContentDownloadAllowed(NULL, session,
				*static_cast<const int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050052:
		if (inCount > 0 && outCount > 0)
			result = telIpcGetDownloadSizeLimit(
				*static_cast<const unsigned int *>(inList[0].pData),
				static_cast<SceInt64 *>(outList[0].pBuffer));
		outList[0].outSize = 8;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050053:
		if (inCount > 0)
			result = telIpcCheckRoamingDownloadAllowed(NULL, session,
				*static_cast<const unsigned int *>(inList[0].pData));
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050054:
		result = telIpcGetModemFirmwareVersion((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 33;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	case 0x050055:
		result = telIpcGetUpdateListUrl((outCount > 0) ? outList[0].pBuffer : NULL);
		outList[0].outSize = 128;
		return session->respondToSyncMethodRequest(result, outList, outCount);
	default:
		return kErrUnsupportedMethod;
	}
}

} /* anonymous namespace */

/* ------------------------------------------------------------------
 * SceShellSvc Channel 0x00050000 Dispatchers
 * ------------------------------------------------------------------ */

/* 0x8126D292: outer sync dispatcher forwarding to 0x8126D372 */
int shellSvcDisp_05_Sync(IPMI::Session *session, SceUInt32 methodId,
			 const IPMI::DataInfo *inList, SceUInt32 inCount,
			 IPMI::BufferInfo *outList, SceUInt32 outCount)
{
	return telIpcDispatchSyncImpl(session, methodId, inList, inCount, outList, outCount);
}

/* 0x81260D4E (TOOL): Async dispatcher (forwards to common async handler) */
int shellSvcDisp_05_Async(IPMI::Session *session, SceUInt32 reqId, SceUInt32 methodId,
			  const IPMI::DataInfo *inList, SceUInt32 inCount)
{
	return shellIncomingDialogServerAsyncDispatch(session, reqId, methodId, inList, inCount);
}

/* Disconnect handler cleaning up per-session event queues */
void shellSvcDisp_05_Disconn(IPMI::Session *session)
{
	telUnregisterSession(session);
}
