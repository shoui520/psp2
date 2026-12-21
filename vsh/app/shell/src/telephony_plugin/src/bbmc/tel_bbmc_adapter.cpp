/*
 * tel_bbmc_adapter.cpp: Hardware BBMC modem adapter and adapter factory
 * for telephony_plugin (3.650.011-CEX: 0x813CB470..0x813CFC19).
 */
#include <scetypes.h>

namespace telephony {
void *telMalloc(SceSize size);
void telFree(void *ptr);
}
#define PAF_NODE_ALLOC(size)		telephony::telMalloc(size)
#define PAF_NODE_FREE(ptr)		telephony::telFree(ptr)
#define PAF_NODE_REPORT_FAILURE()

#include "tel_bbmc_adapter.h"

#include <stdlib.h>
#include <string.h>
#include <libdbg.h>

extern "C" {
void sce_paf_free(void *ptr);
}

namespace telephony {

static const char *s_unknownStr = "UNKNOWN";
static bool s_debugOutEnabled = false;

static inline __attribute__((always_inline)) void appendCString(paf::string *dst, const char *src)
{
	*dst += src;
}

static inline __attribute__((always_inline)) void appendString(paf::string *dst, const paf::string &src)
{
	dst->append(src);
}

/* 0x813CB470 */
TelBbmcAdapter::TelBbmcAdapter()
	: TelBbmcAdapterInterface(),
	  m_sharedData(NULL),
	  m_generalHandler(NULL),
	  m_simHandler(NULL),
	  m_smsHandler(NULL),
	  m_packetHandler(NULL),
	  m_subscribers()
{
}

/* 0x813CB4D0 / 0x813CB52A */
TelBbmcAdapter::~TelBbmcAdapter()
{
}

/* 0x813CBAD4 */
TelephonyResult TelBbmcAdapter::Initialize()
{
	TelephonyResult res;
	res = TelBbmcSharedData::Initialize();
	if (res.GetCode() != 0)
		return res;

	m_sharedData = TelBbmcSharedData::GetInstance();
	m_generalHandler = new (telGetAllocator()) TelBbmcGeneralHandler(m_sharedData);
	m_simHandler = new (telGetAllocator()) TelBbmcSimHandler(m_sharedData);
	m_smsHandler = new (telGetAllocator()) TelBbmcSmsHandler(m_sharedData);
	m_packetHandler = new (telGetAllocator()) TelBbmcPacketHandler(m_sharedData);

	if (m_generalHandler == NULL || m_simHandler == NULL ||
	    m_smsHandler == NULL || m_packetHandler == NULL) {
		res.SetCode((int)0x80102801u);
		Terminate();
		return res;
	}

	TelBbmcSubscriberThread *thread = new (telGetAllocator())
		TelBbmcSubscriberThread("SceTelBbmcGenSubscriber", 0x1000010E, 0x4000);
	thread->AddHandler(m_generalHandler);
	thread->AddHandler(m_simHandler);
	thread->AddHandler(m_smsHandler);
	thread->AddHandler(m_packetHandler);
	m_subscribers.push_back(thread);

	for (paf::vector<TelBbmcSubscriberThread *>::iterator it = m_subscribers.begin();
	     it != m_subscribers.end(); ++it) {
		res = (*it)->StartSubscriber(this);
		if (res.GetCode() != 0)
			break;
	}

	return res;
}

/* 0x813CBC98 */
TelephonyResult TelBbmcAdapter::Terminate()
{
	TelephonyResult res;
	for (paf::vector<TelBbmcSubscriberThread *>::iterator it = m_subscribers.begin();
	     it != m_subscribers.end(); ++it) {
		if (*it != NULL) {
			(*it)->StopThread();
			delete *it;
			*it = NULL;
		}
	}

	if (m_packetHandler != NULL) {
		delete m_packetHandler;
		m_packetHandler = NULL;
	}
	if (m_smsHandler != NULL) {
		delete m_smsHandler;
		m_smsHandler = NULL;
	}
	if (m_simHandler != NULL) {
		delete m_simHandler;
		m_simHandler = NULL;
	}
	if (m_generalHandler != NULL) {
		delete m_generalHandler;
		m_generalHandler = NULL;
	}

	res = TelBbmcSharedData::Terminate();
	m_sharedData = NULL;
	return res;
}

/* 0x813CBDEA */
TelephonyResult TelBbmcAdapter::TurnOnDefault()
{
	return TurnOn(false);
}

/* 0x813CBD60 */
TelephonyResult TelBbmcAdapter::TurnOn(bool lpmEnabled)
{
	TelephonyResult res;
	res = m_generalHandler->ReserveOperationMode(1);
	if (res.GetCode() != 0)
		return res;

	res = m_generalHandler->SetLowPowerMode(lpmEnabled, false);
	if (res.GetCode() != 0)
		return res;

	return m_generalHandler->TurnOn();
}

/* 0x813CBDF6 */
TelephonyResult TelBbmcAdapter::TurnOff(bool forceStop)
{
	return m_generalHandler->TurnOff(forceStop);
}

/* 0x813CBE02 */
TelephonyResult TelBbmcAdapter::VerifyPin(const TelPinCode &pin)
{
	return m_simHandler->VerifyPin(pin);
}

/* 0x813CBE0C */
TelephonyResult TelBbmcAdapter::UnblockPin(const TelPukCode &puk, const TelPinCode &newPin)
{
	return m_simHandler->UnblockPin(puk, newPin);
}

/* 0x813CBE16 */
TelephonyResult TelBbmcAdapter::GetPinStatus(int *outStatus)
{
	return m_simHandler->GetPinStatus(outStatus);
}

/* 0x813CBE20 */
TelephonyResult TelBbmcAdapter::GetPhoneNumber(TelPhoneNumber *outNumber)
{
	paf::string msisdn = m_sharedData->GetString(TEL_ATTR_BBMC_MSISDN);
	if (sce_paf_strcmp(msisdn.c_str(), "") == 0) {
		TelephonyResult res = m_generalHandler->FetchDeviceInformation();
		if (res.GetCode() != 0)
			return res;
	}
	return m_generalHandler->GetPhoneNumber(outNumber);
}

/* 0x813CBEBE */
TelephonyResult TelBbmcAdapter::SetLowPowerModeSync(bool enableLpm)
{
	return m_generalHandler->SetLowPowerMode(enableLpm, true);
}

/* 0x813CBECC */
TelephonyResult TelBbmcAdapter::SetLowPowerModeAsync(bool enableLpm)
{
	return m_generalHandler->SetLowPowerMode(enableLpm, false);
}

/* 0x813CBEDA */
TelephonyResult TelBbmcAdapter::ChangePin(const TelPinCode &oldPin, const TelPinCode &newPin)
{
	return m_simHandler->ChangePin(oldPin, newPin);
}

/* 0x813CBEE4 */
TelephonyResult TelBbmcAdapter::SetPinEnabled(const bool *enable, const TelPinCode &pin)
{
	return m_simHandler->SetPinEnabled(enable, pin);
}

/* 0x813CBEEE */
TelephonyResult TelBbmcAdapter::GetPinEnabled(bool *outEnabled)
{
	return m_simHandler->GetPinEnabled(outEnabled);
}

/* 0x813CBEF8 */
TelephonyResult TelBbmcAdapter::SendSms(const TelSmsProtocolDataUnit &pdu)
{
	return m_smsHandler->SendSms(pdu);
}

/* 0x813CBF02 */
TelephonyResult TelBbmcAdapter::ReadSms(TelSmsProtocolDataUnit *outPdu, SceUInt32 *outIndex)
{
	return m_smsHandler->ReadNextSms(outPdu, outIndex);
}

/* 0x813CBF50 */
TelephonyResult TelBbmcAdapter::DeleteSms(const SceUInt32 *memoryIndex)
{
	return m_smsHandler->DeleteSms(memoryIndex);
}

/* 0x813CBF64 */
TelephonyResult TelBbmcAdapter::GetPinRetryCount(SceUInt16 *outRetries)
{
	int retries = 0;
	TelephonyResult res = m_simHandler->GetPinRetryCount(&retries);
	if (res.GetCode() == 0)
		*outRetries = static_cast<SceUInt16>(retries);
	return res;
}

/* 0x813CBF5A */
TelephonyResult TelBbmcAdapter::GetSignalLevel(TelAntennaLevelThreshold *outLevel)
{
	return m_generalHandler->GetSignalLevel(outLevel);
}

/* 0x813CB71E */
TelephonyResult TelBbmcAdapter::GetNetworkInfo(TelNetworkInfo *outInfo)
{
	return m_generalHandler->GetNetworkInfo(outInfo);
}

/* 0x813CBF98 */
TelephonyResult TelBbmcAdapter::GetRoamingInfo(TelRoamingInfo *outRoaming)
{
	return m_generalHandler->GetRoamingInfo(outRoaming);
}

/* 0x813CBFA2 */
TelephonyResult TelBbmcAdapter::GetServingPlmn(TelephonyPlmn *outPlmn)
{
	return m_generalHandler->GetServingPlmn(outPlmn);
}

/* 0x813CBFAC */
TelephonyResult TelBbmcAdapter::SetApnCredentials(const TelephonyOperator &credentials)
{
	if (!credentials.IsValid())
		return TelephonyResult((int)0x80102806u);

	SceBbmcProfileSettings profile;
	sce_paf_memset(&profile, 0, sizeof(profile));

	paf::string apn;
	paf::string user;
	paf::string pass;
	credentials.GetCredentials(&apn, &user, &pass);

	sce_paf_memcpy(profile.apn, apn.c_str(), apn.size());
	profile.apnLength = apn.size();
	sce_paf_memcpy(profile.username, user.c_str(), user.size());
	profile.usernameLength = user.size();
	sce_paf_memcpy(profile.password, pass.c_str(), pass.size());
	profile.passwordLength = pass.size();

	SceUInt32 auth = (user.size() | pass.size()) != 0 ? 1u : 0u;
	profile.papAuthentication = auth;
	profile.chapAuthentication = auth;
	profile.validFields = 0xE04u;

	TelephonyResult res = m_generalHandler->SetProfileSettings(&profile);
	if (res.GetCode() != 0)
		return res;

	sce_paf_memset(&profile, 0, sizeof(profile));
	res = m_generalHandler->GetProfileSettings(&profile);
	if (res.GetCode() != 0)
		return res;

	if (profile.apnLength != apn.size() ||
	    sce_paf_strncmp(profile.apn, apn.c_str(), apn.size()) != 0 ||
	    profile.usernameLength != user.size() ||
	    sce_paf_strncmp(profile.username, user.c_str(), user.size()) != 0 ||
	    profile.passwordLength != pass.size() ||
	    sce_paf_strncmp(profile.password, pass.c_str(), pass.size()) != 0) {
		res.SetCode((int)0x80102835u);
	}

	return res;
}

/* 0x813CC212 */
TelephonyResult TelBbmcAdapter::GetImsi(TelImeiInfo *outImsi)
{
	return m_generalHandler->GetImsi(outImsi);
}

/* 0x813CC21C */
TelephonyResult TelBbmcAdapter::StartNetworkScan()
{
	return m_generalHandler->StartNetworkScan();
}

/* 0x813CC226 */
TelephonyResult TelBbmcAdapter::GetNetworkScanResult(TelNetScanInfoList *outList)
{
	SceBbmcNetworkScanInfo *scan = static_cast<SceBbmcNetworkScanInfo *>(
		telMalloc(sizeof(SceBbmcNetworkScanInfo)));
	if (scan == NULL)
		return TelephonyResult((int)0x80102801u);

	TelephonyResult res = m_generalHandler->GetNetworkScanInfo(scan);
	if (res.GetCode() == 0 && scan->count <= 10) {
		TelNetScanInfo *item = new (telGetAllocator()) TelNetScanInfo();
		for (int i = 0; i < scan->count; ++i) {
			const SceBbmcScannedNetwork &entry = scan->networks[i];
			item->SetPlmnCodes(entry.mcc, entry.mnc);
			item->SetOperatorNameUtf8(paf::string(entry.description));

			int forbidden;
			if (entry.forbiddenStatus == 1)
				forbidden = 1;
			else if (entry.forbiddenStatus == 2)
				forbidden = 2;
			else
				forbidden = 0;
			item->SetStatus(forbidden);

			int preferred;
			if (entry.preferredStatus == 1)
				preferred = 1;
			else if (entry.preferredStatus == 2)
				preferred = 2;
			else
				preferred = 0;
			item->SetAccessTech(preferred);

			int availability;
			if (entry.availabilityStatus == 1)
				availability = 1;
			else if (entry.availabilityStatus == 2)
				availability = 2;
			else
				availability = 0;
			item->SetRoamingState(availability);

			int current;
			if (entry.currentStatus == 1)
				current = 1;
			else if (entry.currentStatus == 2)
				current = 2;
			else
				current = 0;
			item->SetSignalQuality(current);

			int radioType;
			if (entry.radioInterface == 4)
				radioType = 1;
			else if (entry.radioInterface == 5)
				radioType = 2;
			else if (entry.radioInterface == 8)
				radioType = 3;
			else
				radioType = 0;
			item->SetRadioCapability(radioType);

			if (outList != NULL)
				outList->GetEntries().push_back(*item);
		}
		delete item;
	}

	telFree(scan);
	return res;
}

/* 0x813CC540 */
TelephonyResult TelBbmcAdapter::AbortNetworkScan()
{
	return m_generalHandler->AbortNetworkScan();
}

/* 0x813CC54A */
TelephonyResult TelBbmcAdapter::RegisterNetworkManual(const TelephonyPlmn &plmn,
						      int radioCapability)
{
	SceBbmcNetworkRegistration reg;
	sce_paf_memset(&reg, 0, sizeof(reg));
	reg.action = 2;
	reg.mcc = plmn.GetMcc();
	reg.mnc = plmn.GetMnc();

	if (radioCapability == 1)
		reg.radioInterface = 4;
	else if (radioCapability == 2)
		reg.radioInterface = 5;
	else if (radioCapability == 3)
		reg.radioInterface = 8;
	else
		return TelephonyResult((int)0x80102808u);

	TelephonyResult res = m_generalHandler->SetNetworkRegistration(&reg);
	m_generalHandler->RefreshNetworkInfo();
	return res;
}

/* 0x813CC5FC */
TelephonyResult TelBbmcAdapter::RegisterNetworkAuto()
{
	SceBbmcNetworkRegistration reg;
	sce_paf_memset(&reg, 0, sizeof(reg));
	reg.action = 1;

	TelephonyResult res = m_generalHandler->SetNetworkRegistration(&reg);
	m_generalHandler->RefreshNetworkInfo();
	return res;
}

/* 0x813CC662 */
TelephonyResult TelBbmcAdapter::SetRssiThresholds(const paf::vector<int> &thresholds)
{
	TelephonyResult res;
	SceBbmcRssiThresholdList list;
	sce_paf_memset(&list, 0, sizeof(list));

	int count = static_cast<int>(thresholds.size());
	if (count > 10)
		res.SetCode((int)0x80102806u);

	list.count = static_cast<SceUInt8>(count);
	for (int i = 0; i < count; ++i) {
		int v = thresholds[i];
		if (v > 110)
			v = 110;
		if (v < 48)
			v = 48;
		list.thresholds[i] = static_cast<SceInt8>(v);
	}

	return m_generalHandler->SetRssiThresholds(&list);
}

/* 0x813CC71A */
TelephonyResult TelBbmcAdapter::GetImei(paf::string *outImei)
{
	return m_generalHandler->GetImei(outImei);
}

/* 0x813CC724 */
TelephonyResult TelBbmcAdapter::GetIccid(paf::string *outIccid)
{
	return m_generalHandler->GetIccid(outIccid);
}

/* 0x813CC72E */
TelephonyResult TelBbmcAdapter::GetHomePlmn(TelephonyPlmn *outPlmn)
{
	return m_generalHandler->GetHomePlmn(outPlmn);
}

/* 0x813CC738 */
TelephonyResult TelBbmcAdapter::CheckSimCondition()
{
	return m_sharedData->CheckSimCondition();
}

/* 0x813CC742 */
TelephonyResult TelBbmcAdapter::GetControlKeyState(int *outState)
{
	if (m_sharedData->GetBool(TEL_ATTR_BBMC_CK_PERMANENT_BLOCKED)) {
		*outState = 3;
		return TelephonyResult();
	}

	int state = m_sharedData->GetInt(TEL_ATTR_BBMC_CK_STATE);
	if (state == 1)
		*outState = 0;
	else if (state == 2)
		*outState = 1;
	else if (state == 3)
		*outState = 2;
	else
		return TelephonyResult((int)0x80102822u);

	return TelephonyResult();
}

/* 0x813CC7A6 */
TelephonyResult TelBbmcAdapter::GetControlKeyBlockType(int *outBlockType)
{
	if (m_sharedData->GetBool(TEL_ATTR_BBMC_CK_PERMANENT_BLOCKED)) {
		*outBlockType = 1;
		return TelephonyResult();
	}

	TelephonyResult res = m_sharedData->CheckSimCondition();
	if (res.GetCode() != 0)
		return res;

	int blockType = m_sharedData->GetInt(TEL_ATTR_BBMC_CK_BLOCK_TYPE);
	if (blockType == 1)
		*outBlockType = 0;
	else if (blockType == 2)
		*outBlockType = 1;
	else
		return TelephonyResult((int)0x80102822u);

	return TelephonyResult();
}

/* 0x813CC844 */
TelephonyResult TelBbmcAdapter::GetControlKeyVerifyRetries(int *outRetries)
{
	SceBbmcControlKeyStatus status;
	TelephonyResult res = m_simHandler->GetControlKeyStatus(&status);
	if (res.GetCode() == 0)
		*outRetries = status.verifyRetries;
	return res;
}

/* 0x813CC896 */
TelephonyResult TelBbmcAdapter::GetControlKeyUnblockRetries(int *outRetries)
{
	SceBbmcControlKeyStatus status;
	TelephonyResult res = m_simHandler->GetControlKeyStatus(&status);
	if (res.GetCode() == 0)
		*outRetries = status.unblockRetries;
	return res;
}

/* 0x813CC8E8 */
TelephonyResult TelBbmcAdapter::DepersonalizeControlKey(const TelControlKey &key)
{
	if (!key.IsValid())
		return TelephonyResult((int)0x80102808u);
	return m_simHandler->DepersonalizeControlKey(key.GetKey());
}

/* 0x813CC956 */
TelephonyResult TelBbmcAdapter::UnblockControlKey(const TelControlKey &key)
{
	if (!key.IsValid())
		return TelephonyResult((int)0x80102808u);
	return m_simHandler->UnblockControlKey(key.GetKey());
}

/* 0x813CCA12 */
TelephonyResult TelBbmcAdapter::FetchDeviceInformation()
{
	return m_generalHandler->FetchDeviceInformation();
}

/* 0x813CCA50 */
TelephonyResult TelBbmcAdapter::FetchDefaultProfileSettings()
{
	return m_generalHandler->GetProfileSettings(NULL);
}

/* 0x813CC9C4 */
TelephonyResult TelBbmcAdapter::SetRoamingControlBit(bool enable)
{
	return m_packetHandler->SetRoamingControlBit(enable);
}

/* 0x813CC9D0 */
TelephonyResult TelBbmcAdapter::SetPacketControlBit(bool enable)
{
	return m_packetHandler->SetPacketControlBit(enable);
}

/* 0x813CC9DC */
TelephonyResult TelBbmcAdapter::ClearSuspendControlBit()
{
	return m_packetHandler->SetSuspendControlBit(false);
}

/* 0x813CC9E8 */
TelephonyResult TelBbmcAdapter::SetSuspendControlBit()
{
	return m_packetHandler->SetSuspendControlBit(true);
}

/* 0x813CB53A */
TelephonyResult TelBbmcAdapter::GetPacketBearerInfo(TelPacketBearerInfo *outBearer)
{
	if (!m_packetHandler->IsPacketCallActive()) {
		outBearer->SetBearerType(1);
		return TelephonyResult();
	}

	outBearer->SetBearerType(0);

	SceBbmcBearerTech bearer;
	m_packetHandler->GetCurrentBearerTech(&bearer);

	if (bearer.networkType == 1) {
		if (bearer.techMask & 4)
			outBearer->SetBearerType(4);
		else if (bearer.techMask & 2)
			outBearer->SetBearerType(3);
		else if (bearer.techMask & 1)
			outBearer->SetBearerType(2);
	} else if (bearer.networkType == 2) {
		if (bearer.techMask & 8)
			outBearer->SetBearerType(8);
		else if (bearer.techMask & 4)
			outBearer->SetBearerType(7);
		else if (bearer.techMask & 1)
			outBearer->SetBearerType(5);
		else if (bearer.techMask & 0x10)
			outBearer->SetBearerType(9);
		else if (bearer.techMask & 2)
			outBearer->SetBearerType(6);
	}

	return TelephonyResult();
}

/* 0x813CB6B6 */
TelephonyResult TelBbmcAdapter::GetCallEndReasonInfo(TelCallEndReasonInfo *outReason)
{
	SceBbmcCallEndReason reason;
	TelephonyResult res = m_packetHandler->GetLastCallEndReason(&reason);
	if (res.GetCode() == 0)
		outReason->SetSingleReason(reason.type, reason.reason);
	return res;
}

/* 0x813CC9F4 */
TelephonyResult TelBbmcAdapter::ReleasePdpContext()
{
	return m_packetHandler->ReleasePdpContext();
}

/* 0x813CCA5C */
TelephonyResult TelBbmcAdapter::GetLatestArchiveVersion(SceUInt32 *outVersion)
{
	return m_generalHandler->GetLatestArchiveVersion(outVersion);
}

/* 0x813CCA66 */
TelephonyResult TelBbmcAdapter::GetArchiveVersion(SceUInt32 *outVersion)
{
	return m_generalHandler->GetArchiveVersion(outVersion);
}

/* 0x813CCA70 */
TelephonyResult TelBbmcAdapter::CheckComVersion(bool *outMatches)
{
	return m_generalHandler->CheckComVersion(outMatches);
}

/* 0x813CC9FE */
TelephonyResult TelBbmcAdapter::SyncGeneralHandler()
{
	return m_generalHandler->SyncBarrier();
}

/* 0x813CCA08 */
TelephonyResult TelBbmcAdapter::GetPlmnModeBit(int *outModeBit)
{
	return m_simHandler->GetPlmnModeBit(outModeBit);
}

/* 0x813CCB38 */
TelephonyResult TelBbmcAdapter::GetNetworkStatusReport(paf::string *outReport)
{
	*outReport = "";

	SceBbmcNetworkInfo *info = new (telGetAllocator()) SceBbmcNetworkInfo();
	if (info != NULL) {
		sce_paf_memset(info, 0, sizeof(SceBbmcNetworkInfo));
		TelephonyResult res = m_generalHandler->GetRawNetworkInfo(info);
		if (res.GetCode() == 0) {
			if (info->serving.validFlags & 4) {
				appendString(outReport, paf::string("MCC: ") + telFormatString("%03d\n", info->serving.mcc));
				*outReport += "MNC: ";
				if (info->serving.mnc < 10)
					appendString(outReport, telFormatString("%02d\n", info->serving.mnc));
				else
					appendString(outReport, telFormatString("%d\n", info->serving.mnc));

				*outReport += "Registration Network: ";
				if (info->serving.selectedNetwork == 1)
					*outReport += "3GPP2\n";
				else if (info->serving.selectedNetwork == 2)
					*outReport += "3GPP\n";
				else {
					*outReport += s_unknownStr;
					*outReport += "\n";
				}

				if (info->serving.descriptionLength > 0) {
					paf::string desc(info->serving.description);
					appendString(outReport, paf::string("Description: ") + desc + "\n");
				}
			}

			*outReport += "CS: ";
			if (info->serving.csAttachState == 1)
				*outReport += "ATTACHED\n";
			else if (info->serving.csAttachState == 2)
				*outReport += "DETACHED\n";
			else
				*outReport += "N/A\n";

			*outReport += "PS: ";
			if (info->serving.psAttachState == 1)
				*outReport += "ATTACHED\n";
			else if (info->serving.psAttachState == 2)
				*outReport += "DETACHED\n";
			else
				*outReport += "N/A\n";

			*outReport += "Registration Status: ";
			if (info->serving.registrationState == 0)
				*outReport += "NOT REGISTERED\n";
			else if (info->serving.registrationState == 1)
				*outReport += "REGISTERED\n";
			else if (info->serving.registrationState == 2)
				*outReport += "SEARCHING\n";
			else if (info->serving.registrationState == 3)
				*outReport += "DENIED\n";
			else
				*outReport += "N/A\n";

			SceBbmcRejectCause cause;
			if (m_generalHandler->GetLastRejectCause(&cause).GetCode() == 0) {
				*outReport += "Reject Cause: ";
				if (cause.domain == 1)
					*outReport += "CS ";
				else if (cause.domain == 2)
					*outReport += "PS ";
				else if (cause.domain == 3)
					*outReport += "CS+PS ";
				else
					*outReport += "N/A ";
			}
			appendString(outReport, telFormatString("%d\n", cause.cause));

			if (info->serving.validFlags & 1) {
				*outReport += "Roaming: ";
				if (info->serving.roamingIndicator == 0)
					appendCString(outReport, "ROAMING\n");
				else if (info->serving.roamingIndicator == 1)
					appendCString(outReport, "HOME\n");
				else if (info->serving.roamingIndicator == 2)
					appendCString(outReport, "FLASHING\n");
				else {
					appendCString(outReport, s_unknownStr);
					appendCString(outReport, "\n");
				}
			}

			if (info->signal.validMask & 1) {
				if (info->signal.strengthCount != 0)
					appendCString(outReport, "Signal:\n");
				for (int i = 0; i < info->signal.strengthCount; ++i) {
					const SceBbmcSignalStrength &s = info->signal.strengths[i];
					appendString(outReport, paf::string(" RSSI: ") +
						telFormatString("%d ", static_cast<unsigned char>(s.strength)));
					switch (s.radioInterface) {
					case 0:
						appendCString(outReport, "NO SERVICE");
						break;
					case 1:
						appendCString(outReport, "CDMA 1x");
						break;
					case 2:
						appendCString(outReport, "CDMA2000 1xEVDO");
						break;
					case 3:
						appendCString(outReport, "AMPS");
						break;
					case 4:
						appendCString(outReport, "GSM");
						break;
					case 5:
						appendCString(outReport, "UMTS");
						break;
					case 8:
						appendCString(outReport, "LTE");
						break;
					default:
						appendCString(outReport, "UNKNOWN");
						break;
					}
					appendCString(outReport, "\n");
				}
			}
		}

		delete info;
	}

	appendCString(outReport, "Packet Call: ");
	if (m_packetHandler->IsPacketCallActive()) {
		appendCString(outReport, "Started\n");
		SceBbmcBearerTech bearer;
		if (m_packetHandler->GetCurrentBearerTech(&bearer).GetCode() == 0) {
			appendCString(outReport, "Packet Bearer Technology: ");
			if (bearer.networkType == 1) {
				appendCString(outReport, "CDMA ");
				if (bearer.techMask & 1)
					appendCString(outReport, "CDMA_1X ");
				if (bearer.techMask & 2)
					appendCString(outReport, "EV-DO_Rev.0 ");
				if (bearer.techMask & 4)
					appendCString(outReport, "EV-DO_Rev.A ");
				appendCString(outReport, "\n");
			} else if (bearer.networkType == 2) {
				appendCString(outReport, "UMTS ");
				if (bearer.techMask & 1)
					appendCString(outReport, "WCDMA ");
				if (bearer.techMask & 2)
					appendCString(outReport, "GPRS ");
				if (bearer.techMask & 4)
					appendCString(outReport, "HSDPA ");
				if (bearer.techMask & 8)
					appendCString(outReport, "HSUPA ");
				if (bearer.techMask & 0x10)
					appendCString(outReport, "EDGE ");
				appendCString(outReport, "\n");
			} else {
				appendCString(outReport, s_unknownStr);
				appendCString(outReport, "\n");
			}
		}
	} else {
		appendCString(outReport, "Ended\n");
		SceBbmcCallEndReason reason;
		if (m_packetHandler->GetLastCallEndReason(&reason).GetCode() == 0 && reason.type != 0) {
			appendCString(outReport, "Call End Reason: ");
			appendString(outReport, paf::string("type=") + telFormatString("%d ", reason.type));
			appendString(outReport, paf::string("reason=") + telFormatString("%d\n", reason.reason));
		}
	}

	return TelephonyResult();
}

/* 0x813CE12C */
TelephonyResult TelBbmcAdapter::GetDeviceInfoReport(paf::string *outReport)
{
	*outReport = "";

	if (m_sharedData->GetInt(TEL_ATTR_BBMC_SIM_DISABLE_COUNT) != 0 &&
	    !m_sharedData->GetBool(TEL_ATTR_BBMC_DEVINFO_VALID)) {
		m_generalHandler->FetchDeviceInformation();
	}

	if (m_sharedData->GetBool(TEL_ATTR_BBMC_DEVINFO_VALID)) {
		paf::string devInfo;
		appendString(&devInfo, paf::string("Manufacture: ") + m_sharedData->GetString(TEL_ATTR_BBMC_MANUFACTURER) + "\n");
		appendString(&devInfo, paf::string("Model ID: ") + m_sharedData->GetString(TEL_ATTR_BBMC_MODEL) + "\n");
		appendString(&devInfo, paf::string("Revision ID: ") + m_sharedData->GetString(TEL_ATTR_BBMC_REVISION) + "\n");
		appendString(&devInfo, paf::string("Voice Number: ") + m_sharedData->GetString(TEL_ATTR_BBMC_MSISDN) + "\n");
		appendString(&devInfo, paf::string("ESN: ") + m_sharedData->GetString(TEL_ATTR_BBMC_ESN) + "\n");
		appendString(&devInfo, paf::string("IMEI: ") + m_sharedData->GetString(TEL_ATTR_BBMC_IMEI) + "\n");
		appendString(&devInfo, paf::string("MEID: ") + m_sharedData->GetString(TEL_ATTR_BBMC_MEID) + "\n");
		appendString(&devInfo, paf::string("ICC ID: ") + m_sharedData->GetString(TEL_ATTR_BBMC_ICCID) + "\n");
		appendString(&devInfo, paf::string("Protocol: ") + telFormatString("%d\n", m_sharedData->GetInt(TEL_ATTR_BBMC_PROTOCOL)));
		appendString(&devInfo, paf::string("Software Version: ") + telFormatString("%d\n", m_sharedData->GetInt(TEL_ATTR_BBMC_SW_VERSION)));
		appendString(&devInfo, paf::string("Home Network: ") +
			telFormatString("%d/%d\n",
					m_sharedData->GetInt(TEL_ATTR_BBMC_HOME_MCC),
					m_sharedData->GetInt(TEL_ATTR_BBMC_HOME_MNC)));
		appendString(outReport, devInfo);
	}

	int ckState = m_sharedData->GetInt(TEL_ATTR_BBMC_CK_STATE);
	if (ckState >= 1 && ckState <= 3) {
		appendCString(outReport, "SIM Lock: ");
		if (ckState == 1)
			appendCString(outReport, "DEACTIVATE\n");
		else if (ckState == 2)
			appendCString(outReport, "ACTIVATE\n");
		else if (ckState == 3)
			appendCString(outReport, "BLOCKED\n");
	}

	int blockType = m_sharedData->GetInt(TEL_ATTR_BBMC_CK_BLOCK_TYPE);
	if (blockType >= 1 && blockType <= 2) {
		appendCString(outReport, "Normal Operation: ");
		if (blockType == 1)
			appendCString(outReport, "PERMIT\n");
		else
			appendCString(outReport, "BLOCKED\n");
	}

	paf::string diag;
	appendString(&diag, telFormatString("ST: %s\n", m_sharedData->FormatStateHistory().c_str()));
	appendString(&diag, telFormatString("EV: %08x %08x %08x %08x\n",
				m_generalHandler->GetClearedEvents(),
				m_simHandler->GetClearedEvents(),
				m_packetHandler->GetClearedEvents(),
				m_smsHandler->GetClearedEvents()));
	appendString(&diag, telFormatString("IATRUCT: %x\n", m_generalHandler->CheckTemperatureStatus()));
	appendString(&diag, telFormatString("PCF: %x C%d E%d\n",
				m_packetHandler->GetControlFlagValue(),
				m_packetHandler->GetControlSetCount(),
				m_packetHandler->GetControlEventCount()));
	appendString(&diag, telFormatString("SC: E%d D%d\n",
				m_sharedData->GetInt(TEL_ATTR_BBMC_SIM_ENABLE_COUNT),
				m_sharedData->GetInt(TEL_ATTR_BBMC_SIM_DISABLE_COUNT)));
	appendString(&diag, telFormatString("CBF: B%d F%d\n",
				m_sharedData->GetInt(TEL_ATTR_BBMC_BOOT_COUNT),
				m_sharedData->GetInt(TEL_ATTR_BBMC_FAILURE_COUNT)));
	appendString(outReport, diag);

	paf::string fw;
	SceUInt32 ver = 0;
	if (GetLatestArchiveVersion(&ver).GetCode() == 0)
		appendString(&fw, telFormatString("LARVER: %x\n", ver));
	if (GetArchiveVersion(&ver).GetCode() == 0)
		appendString(&fw, telFormatString("ARVER: %x\n", ver));
	bool matches = false;
	if (CheckComVersion(&matches).GetCode() == 0)
		appendString(&fw, telFormatString("CHKCOM: %x\n", static_cast<unsigned char>(matches)));
	appendString(outReport, fw);

	return TelephonyResult();
}

/* 0x813CF9DC */
TelephonyResult TelBbmcAdapter::StartUsbExtIf()
{
	TelephonyResult res;
	if (sceBbmcUsbExtIfStart(1) < 0)
		res.SetCode((int)0x80102823u);
	return res;
}

/* 0x813CF9FE */
TelephonyResult TelBbmcAdapter::StopUsbExtIf()
{
	TelephonyResult res;
	if (sceBbmcUsbExtIfStop() < 0)
		res.SetCode((int)0x80102823u);
	return res;
}

/* 0x813CFA1E */
TelephonyResult TelBbmcAdapter::SetShellDebugMedia(int media)
{
	TelephonyResult res = SelectDebugOutMedia(2, media);
	if (res.GetCode() == 0)
		s_debugOutEnabled = true;
	return res;
}

/* 0x813CFA46 */
TelephonyResult TelBbmcAdapter::SetModemDebugMedia(int media)
{
	return SelectDebugOutMedia(0, media);
}

/* 0x813CFA56 */
TelephonyResult TelBbmcAdapter::SetDriverDebugMedia(int media)
{
	return SelectDebugOutMedia(1, media);
}

/* 0x813CCA7A */
TelephonyResult TelBbmcAdapter::GetFirmwareRevision(paf::string *outRevision)
{
	paf::string rev = m_sharedData->GetString(TEL_ATTR_BBMC_REVISION);
	if (sce_paf_strcmp(rev.c_str(), "") == 0) {
		TelephonyResult res = m_generalHandler->FetchComFirmVersion();
		if (res.GetCode() != 0)
			return res;
		rev = m_sharedData->GetString(TEL_ATTR_BBMC_REVISION);
	}
	*outRevision = rev;
	return TelephonyResult();
}

/* 0x813CFADC */
TelephonyResult TelBbmcAdapter::RequestFileRefresh()
{
	return m_simHandler->RequestFileRefresh();
}

/* 0x813CFAE6 */
void TelBbmcAdapter::ClearVoiceNumber()
{
	m_sharedData->SetString(TEL_ATTR_BBMC_MSISDN, paf::string(""));
}

/* 0x813CFB60 */
void TelBbmcAdapter::SetGeneralDebugFlags(int flags)
{
	m_generalHandler->SetDebugFlags(flags);
}

/* 0x813CFB6A */
TelephonyResult TelBbmcAdapter::SelectDebugOutMedia(int channel, int media)
{
	if (media != 1 && media != 2)
		return TelephonyResult((int)0x80102806u);

	if (sceBbmcDebugSelectOutMedia(channel, media) < 0)
		return TelephonyResult((int)0x80102823u);

	return TelephonyResult();
}

/* 0x813CB728 */
TelephonyResult TelBbmcAdapter::HandleHandlerEvent(int eventId, int eventArg)
{
	switch (eventId) {
	case TEL_BBMC_EVENT_NETWORK_INFO: {
		TelNetworkInfo info;
		m_generalHandler->GetNetworkInfo(&info);
		TelBbmcNetworkEvent ev;
		ev.SetEventData(info);
		NotifyObservers(ev);
		break;
	}
	case TEL_BBMC_EVENT_BEARER_TECH: {
		TelPacketBearerInfo bearer;
		GetPacketBearerInfo(&bearer);
		TelBbmcBearerEvent ev;
		ev.SetEventData(bearer);
		NotifyObservers(ev);
		break;
	}
	case TEL_BBMC_EVENT_CALL_END_REASON: {
		TelCallEndReasonInfo reason;
		GetCallEndReasonInfo(&reason);
		TelBbmcCallEndEvent ev;
		ev.SetEventData(reason);
		NotifyObservers(ev);
		break;
	}
	case TEL_BBMC_EVENT_NET_REJECT: {
		TelEventInfo ev(TEL_BBMC_EVENT_NET_REJECT, -1, -1);
		SceBbmcRejectCause cause;
		m_generalHandler->GetLastRejectCause(&cause);
		ev.SetEventArg(static_cast<int>(cause.domain));
		ev.SetEventResult(static_cast<int>(cause.cause));
		NotifyObservers(ev);
		break;
	}
	default:
		if (eventId == TEL_BBMC_EVENT_SIM_INSERTED || eventId == TEL_BBMC_EVENT_SIM_REMOVED)
			FetchDeviceInformation();

		TelEventInfo ev(eventId, -1, -1);
		ev.SetEventArg(eventArg);
		NotifyObservers(ev);
		break;
	}

	return TelephonyResult();
}

/* 0x813CFA68 */
int TelBbmcAdapter::WriteDebugString(const char *text)
{
	TelephonyResult res;
	if (s_debugOutEnabled) {
		int err = sceBbmcDebugOutString(2, text, sce_paf_strlen(text) + 1);
		if (err < 0 && err != SCE_BBMC_ERROR_BUSY)
			res.SetCode((int)0x80102823u);
	}
	return res.GetCode();
}

/* TelBbmcNetworkEvent */
inline __attribute__((always_inline)) TelBbmcNetworkEvent::TelBbmcNetworkEvent(const TelBbmcNetworkEvent &src)
	: TelEventInfo(src), m_networkInfo(src.m_networkInfo)
{
	SetCategory(11);
}

TelBbmcNetworkEvent::~TelBbmcNetworkEvent()
{
}

paf::common::SharedPtr<TelObject> TelBbmcNetworkEvent::Clone() const
{
	return paf::common::SharedPtr<TelObject>(
		static_cast<TelObject *>(new (telGetAllocator()) TelBbmcNetworkEvent(*this)));
}

/* TelBbmcCallEndEvent */
TelBbmcCallEndEvent::TelBbmcCallEndEvent()
	: TelEventInfo(TEL_BBMC_EVENT_CALL_END_REASON, -1, -1),
	  m_reason()
{
	SetCategory(11);
}

inline __attribute__((always_inline)) TelBbmcCallEndEvent::TelBbmcCallEndEvent(const TelBbmcCallEndEvent &src)
	: TelEventInfo(src), m_reason(src.m_reason)
{
	SetCategory(11);
}

TelBbmcCallEndEvent::~TelBbmcCallEndEvent()
{
}

paf::common::SharedPtr<TelObject> TelBbmcCallEndEvent::Clone() const
{
	return paf::common::SharedPtr<TelObject>(
		static_cast<TelObject *>(new (telGetAllocator()) TelBbmcCallEndEvent(*this)));
}

/* TelBbmcBearerEvent */
TelBbmcBearerEvent::TelBbmcBearerEvent()
	: TelEventInfo(TEL_BBMC_EVENT_BEARER_TECH, -1, -1),
	  m_bearer()
{
	SetCategory(11);
}

TelBbmcBearerEvent::TelBbmcBearerEvent(const TelBbmcBearerEvent &src)
	: TelEventInfo(src), m_bearer(src.m_bearer)
{
	SetCategory(11);
}

TelBbmcBearerEvent::~TelBbmcBearerEvent()
{
}

paf::common::SharedPtr<TelObject> TelBbmcBearerEvent::Clone() const
{
	return paf::common::SharedPtr<TelObject>(
		static_cast<TelObject *>(new (telGetAllocator()) TelBbmcBearerEvent(*this)));
}

/* 0x813CFBAC */
TelephonyResult TelBbmcAdapterFactory::Create(int adapterKind, TelBbmcAdapterInterface **outAdapter)
{
	if (adapterKind == TEL_BBMC_ADAPTER_HARDWARE) {
		*outAdapter = new (telGetAllocator()) TelBbmcAdapter();
		return TelephonyResult();
	}
	if (adapterKind == TEL_BBMC_ADAPTER_NONE)
		return TelephonyResult();
	if (adapterKind == TEL_BBMC_ADAPTER_LOOPBACK) {
		*outAdapter = new (telGetAllocator()) TelBbmcAdapterLoopback();
		return TelephonyResult();
	}
	return TelephonyResult((int)0x8010280Au);
}

} /* namespace telephony */
