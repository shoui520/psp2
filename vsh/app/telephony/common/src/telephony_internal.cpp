/*
 * telephony_internal.cpp: sceTelephonyInternal, the telephony client over the
 * shell service (SceTelReg 3.650.011-CEX: 0x8103F67C..0x81041123).
 */
/* operator[] is inlined into the callback registration */
#define PAF_MAP_INLINE_INDEX

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/map>
#include <thread/thread.h>
#include <common/main_thread_call_list.h>
#include <ipmi/client.h>
#include <shell_svc/shell_svc_client.h>
#include "telephony_internal.h"

using telephony::TelOperatorApnRawRecord;
using telephony::TelOperatorProfileRawRecord;

namespace {

/* the ShellSvc events that tell the client a logic event is queued for it */
enum TelephonyShellSvcEvent {
	TELEPHONY_SHELL_SVC_EVENT_GENERAL_LOGIC = 22,
	TELEPHONY_SHELL_SVC_EVENT_SMS_LOGIC = 23
};

/* the shell service's telephony methods */
enum TelephonyMethod {
	TELEPHONY_METHOD_REGISTER_SESSION = 0x050000,
	TELEPHONY_METHOD_UNREGISTER_SESSION = 0x050001,
	TELEPHONY_METHOD_POP_GENERAL_EVENT = 0x050002,
	TELEPHONY_METHOD_POP_SMS_EVENT = 0x050003,
	TELEPHONY_METHOD_GET_GENERAL_LOGIC_STATE = 0x050004,
	TELEPHONY_METHOD_GET_FLIGHT_MODE = 0x050007,
	TELEPHONY_METHOD_SET_ENABLE_WWAN = 0x050008,
	TELEPHONY_METHOD_GET_ENABLE_WWAN = 0x050009,
	TELEPHONY_METHOD_GET_PHONE_NUMBER = 0x05000A,
	TELEPHONY_METHOD_GET_IMEI = 0x05000B,
	TELEPHONY_METHOD_GET_ICCID = 0x05000C,
	TELEPHONY_METHOD_VERIFY_PIN = 0x05000D,
	TELEPHONY_METHOD_UNBLOCK_PIN = 0x05000E,
	TELEPHONY_METHOD_SET_PIN_PROTECTION = 0x05000F,
	TELEPHONY_METHOD_IS_PIN_PROTECTED = 0x050010,
	TELEPHONY_METHOD_GET_PIN_STATUS = 0x050011,
	TELEPHONY_METHOD_GET_PIN_REMAIN = 0x050012,
	TELEPHONY_METHOD_CHANGE_PIN_CODE = 0x050013,
	TELEPHONY_METHOD_GET_SMS_DB_PATH = 0x050014,
	TELEPHONY_METHOD_DELETE_SMS_MESSAGE = 0x050018,
	TELEPHONY_METHOD_DELETE_ALL_SMS_MESSAGE = 0x050019,
	TELEPHONY_METHOD_SET_APN_INFO_TEMP = 0x05001A,
	TELEPHONY_METHOD_SET_APN_INFO_SAVE = 0x05001B,
	TELEPHONY_METHOD_SET_APN_INFO_WITH_BILLING_PLAN = 0x05001C,
	TELEPHONY_METHOD_RESTORE_APN_INFO = 0x05001E,
	TELEPHONY_METHOD_GET_PRODUCT_TARGET_OPERATOR = 0x050020,
	TELEPHONY_METHOD_GET_OPERATOR_PROFILE_COUNT = 0x050021,
	TELEPHONY_METHOD_GET_OPERATOR_PROFILE = 0x050022,
	TELEPHONY_METHOD_GET_APN_INFO_LIST_COUNT = 0x050023,
	TELEPHONY_METHOD_GET_APN_INFO_LIST_ITEM = 0x050024,
	TELEPHONY_METHOD_GET_CURRENT_APN_INFO = 0x050025,
	TELEPHONY_METHOD_INIT_APN_INFO = 0x050026,
	TELEPHONY_METHOD_START_NET_SCAN = 0x050027,
	TELEPHONY_METHOD_CANCEL_NET_SCAN = 0x050028,
	TELEPHONY_METHOD_GET_NET_SCAN_INFO_COUNT = 0x050029,
	TELEPHONY_METHOD_GET_NET_SCAN_INFO_ITEM = 0x05002A,
	TELEPHONY_METHOD_SET_AUTO_NET_REGISTER = 0x05002B,
	TELEPHONY_METHOD_SELECT_OPERATOR = 0x05002C,
	TELEPHONY_METHOD_GET_NET_REGISTRATION_INFO = 0x05002D,
	TELEPHONY_METHOD_SET_REGISTRATION_APP_NET_MODE = 0x05002E,
	TELEPHONY_METHOD_SET_DATA_ROAMING = 0x05002F,
	TELEPHONY_METHOD_GET_DATA_ROAMING = 0x050030,
	TELEPHONY_METHOD_CHECK_SIM_CONDITION = 0x050032,
	TELEPHONY_METHOD_GET_CONTROL_KEY_STATE = 0x050033,
	TELEPHONY_METHOD_GET_SIM_LOCK_STATUS = 0x050034,
	TELEPHONY_METHOD_ENABLE_USB_SETTING = 0x050035,
	TELEPHONY_METHOD_DISABLE_USB_SETTING = 0x050036,
	TELEPHONY_METHOD_IS_3G_MODEL = 0x050037,
	TELEPHONY_METHOD_GET_IS_APN_INIT = 0x050038,
	TELEPHONY_METHOD_IS_MANUAL_NETWORK_SELECTION = 0x05003A,
	TELEPHONY_METHOD_GET_CONDITION_ERROR = 0x05003B,
	TELEPHONY_METHOD_UNLOCK_SIM = 0x05003C,
	TELEPHONY_METHOD_UNBLOCK_SIM = 0x05003D,
	TELEPHONY_METHOD_GET_SIM_UNLOCK_REMAIN = 0x05003E,
	TELEPHONY_METHOD_GET_SIM_UNBLOCK_REMAIN = 0x05003F,
	TELEPHONY_METHOD_GET_CURRENT_SIGNAL_LEVEL = 0x050040,
	TELEPHONY_METHOD_SET_BILLING_PLAN = 0x050041,
	TELEPHONY_METHOD_GET_BILLING_PLAN = 0x050042,
	TELEPHONY_METHOD_GET_CURRENT_NETWORK_INFO = 0x050043,
	TELEPHONY_METHOD_SET_CARRIER_TEST_INFO_DETAIL = 0x050044,
	TELEPHONY_METHOD_GET_CARRIER_TEST_INFO = 0x050045,
	TELEPHONY_METHOD_SET_DEBUG_FORCE_FLAG = 0x050048,
	TELEPHONY_METHOD_GET_DEBUG_FORCE_FLAG = 0x050049,
	TELEPHONY_METHOD_GET_PLMN_MODE_BIT = 0x05004A,
	TELEPHONY_METHOD_IS_FIRMWARE_UPDATE_AVAILABLE = 0x05004B,
	TELEPHONY_METHOD_GET_OPERATOR_CODE = 0x05004D,
	TELEPHONY_METHOD_RELEASE_PDP_CONTEXT = 0x05004E,
	TELEPHONY_METHOD_CHECK_IMSI_FOR_OPERATOR_CODE = 0x05004F
};

/* the header every request starts with */
const SceSize kRequestHeaderSize = 8;

typedef paf::map<SceTelephonyInternalGeneralLogicCallback, void *> GeneralLogicCallbackMap;
typedef paf::map<SceTelephonyInternalSmsLogicCallback, void *> SmsLogicCallbackMap;

int s_initializeCount = 0;
paf::thread::Mutex s_clientMutex("SceTelephonyClientMutex", 0);
GeneralLogicCallbackMap s_generalLogicCallbacks;
SmsLogicCallbackMap s_smsLogicCallbacks;

/*
 * One request function per method, as the service's stubs are: the method and
 * the sizes of its buffers are part of the function.
 */

/* the request carrying only the header */
template <SceUInt32 Method>
__attribute__((noinline)) int invokeHeaderOnly(IPMI::Client *client, const void *header)
{
	int result = 0;
	IPMI::DataInfo in;
	in.pData = header;
	in.dataSize = kRequestHeaderSize;

	int err = client->invokeSyncMethod(Method, &in, 1, &result, NULL, 0);
	return (err == 0) ? result : err;
}

/* the request that fills one buffer */
template <SceUInt32 Method, SceSize Size>
__attribute__((noinline)) int invokeGet(IPMI::Client *client, const void *header, void *buffer)
{
	int result = 0;
	IPMI::DataInfo in;
	in.pData = header;
	in.dataSize = kRequestHeaderSize;

	IPMI::BufferInfo out;
	out.pBuffer = buffer;
	out.bufferSize = Size;

	int err = client->invokeSyncMethod(Method, &in, 1, &result, &out, 1);
	return (err == 0) ? result : err;
}

/* the request whose argument is one int, sent ahead of the header */
template <SceUInt32 Method>
__attribute__((noinline)) int invokeSetValue(IPMI::Client *client, const void *header, int value)
{
	int result = 0;
	IPMI::DataInfo in[2];
	in[0].pData = &value;
	in[0].dataSize = sizeof(value);
	in[1].pData = header;
	in[1].dataSize = kRequestHeaderSize;

	int err = client->invokeSyncMethod(Method, in, 2, &result, NULL, 0);
	return (err == 0) ? result : err;
}

/* the request whose argument is a buffer, sent after the header */
template <SceUInt32 Method, SceSize Size>
__attribute__((noinline)) int invokeSetData(IPMI::Client *client, const void *header,
	const void *data)
{
	int result = 0;
	IPMI::DataInfo in[2];
	in[0].pData = header;
	in[0].dataSize = kRequestHeaderSize;
	in[1].pData = data;
	in[1].dataSize = Size;

	int err = client->invokeSyncMethod(Method, in, 2, &result, NULL, 0);
	return (err == 0) ? result : err;
}

/* the request that sends an int ahead of the header and fills one buffer */
template <SceUInt32 Method, SceSize Size>
__attribute__((noinline)) int invokeGetIndexed(IPMI::Client *client, const void *header,
	int index, void *buffer)
{
	int result = 0;
	IPMI::DataInfo in[2];
	in[0].pData = &index;
	in[0].dataSize = sizeof(index);
	in[1].pData = header;
	in[1].dataSize = kRequestHeaderSize;

	IPMI::BufferInfo out;
	out.pBuffer = buffer;
	out.bufferSize = Size;

	int err = client->invokeSyncMethod(Method, in, 2, &result, &out, 1);
	return (err == 0) ? result : err;
}

/* UnblockPin / ChangePinCode: two PIN buffers after the header */
template <SceUInt32 Method>
__attribute__((noinline)) int invokeTwoPins(IPMI::Client *client, const void *header,
	const char *pin1, const char *pin2)
{
	int result = 0;
	IPMI::DataInfo in[3];
	in[0].pData = header;
	in[0].dataSize = kRequestHeaderSize;
	in[1].pData = pin1;
	in[1].dataSize = SCE_TELEPHONY_INTERNAL_PIN_SIZE;
	in[2].pData = pin2;
	in[2].dataSize = SCE_TELEPHONY_INTERNAL_PIN_SIZE;

	int err = client->invokeSyncMethod(Method, in, 3, &result, NULL, 0);
	return (err == 0) ? result : err;
}

__attribute__((noinline)) int invokeUnblockPin(IPMI::Client *client, const void *header,
	const char *puk, const char *newPin)
{
	return invokeTwoPins<TELEPHONY_METHOD_UNBLOCK_PIN>(client, header, puk, newPin);
}

/* SetPinProtection: int flag ahead of header, then PIN buffer */
__attribute__((noinline)) int invokeSetPinProtection(IPMI::Client *client, const void *header,
	int enable, const char *pin)
{
	int result = 0;
	IPMI::DataInfo in[3];
	in[0].pData = &enable;
	in[0].dataSize = sizeof(enable);
	in[1].pData = header;
	in[1].dataSize = kRequestHeaderSize;
	in[2].pData = pin;
	in[2].dataSize = SCE_TELEPHONY_INTERNAL_PIN_SIZE;

	int err = client->invokeSyncMethod(TELEPHONY_METHOD_SET_PIN_PROTECTION, in, 3, &result,
		NULL, 0);
	return (err == 0) ? result : err;
}

/* the request whose argument is a buffer sent ahead of the header */
template <SceUInt32 Method, SceSize Size>
__attribute__((noinline)) int invokeSetDataFirst(IPMI::Client *client, const void *header,
	const void *data)
{
	int result = 0;
	IPMI::DataInfo in[2];
	in[0].pData = data;
	in[0].dataSize = Size;
	in[1].pData = header;
	in[1].dataSize = kRequestHeaderSize;

	int err = client->invokeSyncMethod(Method, in, 2, &result, NULL, 0);
	return (err == 0) ? result : err;
}

/* the request that takes the oldest queued event and how many remain */
template <SceUInt32 Method, class Record>
__attribute__((noinline)) int invokePopEvent(IPMI::Client *client, const void *header,
	Record *record, int *remain)
{
	int result = 0;
	IPMI::DataInfo in;
	in.pData = header;
	in.dataSize = kRequestHeaderSize;

	IPMI::BufferInfo out[2];
	out[0].pBuffer = record;
	out[0].bufferSize = sizeof(*record);
	out[1].pBuffer = remain;
	out[1].bufferSize = sizeof(*remain);

	int err = client->invokeSyncMethod(Method, &in, 1, &result, out, 2);
	return (err == 0) ? result : err;
}

/* event 22: hands every queued general logic event to every callback */
int onGeneralLogicEvent(int event, void *arg)
{
	if (event != TELEPHONY_SHELL_SVC_EVENT_GENERAL_LOGIC || s_generalLogicCallbacks.size() == 0)
		return 0;

	for (;;) {
		uint8_t header[8];
		SceTelephonyInternalGeneralLogicEvent record;
		int remain = 0;

		sce_paf_memset(header, 0, sizeof(header));
		int ret = invokePopEvent<TELEPHONY_METHOD_POP_GENERAL_EVENT>(SceShellSvc_B31E7F1C(),
			header, &record, &remain);
		if (ret != 0)
			return ret;

		for (GeneralLogicCallbackMap::iterator it = s_generalLogicCallbacks.begin();
		     it != s_generalLogicCallbacks.end(); ++it)
			it->first(&record, it->second);

		if (remain <= 0)
			return 0;
	}
}

/* event 23: hands every queued SMS logic event to every callback */
int onSmsLogicEvent(int event, void *arg)
{
	if (event != TELEPHONY_SHELL_SVC_EVENT_SMS_LOGIC || s_smsLogicCallbacks.size() == 0)
		return 0;

	for (;;) {
		uint8_t header[8];
		SceTelephonyInternalSmsLogicEvent record;
		int remain = 0;

		sce_paf_memset(header, 0, sizeof(header));
		int ret = invokePopEvent<TELEPHONY_METHOD_POP_SMS_EVENT>(SceShellSvc_B31E7F1C(),
			header, &record, &remain);
		if (ret != 0)
			return ret;

		for (SmsLogicCallbackMap::iterator it = s_smsLogicCallbacks.begin();
		     it != s_smsLogicCallbacks.end(); ++it)
			it->first(&record, it->second);

		if (remain <= 0)
			return 0;
	}
}

/* on the main thread: runs the callbacks of the events that arrived */
void checkLogicEvents(void *arg)
{
	SceShellSvc_FB03FBC9(TELEPHONY_SHELL_SVC_EVENT_GENERAL_LOGIC);
	SceShellSvc_FB03FBC9(TELEPHONY_SHELL_SVC_EVENT_SMS_LOGIC);
}

} /* namespace */

int sceTelephonyInternalInitialize(void)
{
	uint8_t header[8];

	s_clientMutex.Lock();
	if (++s_initializeCount <= 1) {
		if (SceShellSvc_D943CE15(TELEPHONY_SHELL_SVC_EVENT_GENERAL_LOGIC, onGeneralLogicEvent,
					 NULL) == SHELL_SVC_ERROR_ALREADY_EXISTS ||
		    SceShellSvc_D943CE15(TELEPHONY_SHELL_SVC_EVENT_SMS_LOGIC, onSmsLogicEvent,
					 NULL) == SHELL_SVC_ERROR_ALREADY_EXISTS) {
			s_clientMutex.Unlock();
			return SHELL_SVC_ERROR_ALREADY_EXISTS;
		}

		sce_paf_memset(header, 0, sizeof(header));
		int ret = invokeHeaderOnly<TELEPHONY_METHOD_REGISTER_SESSION>(SceShellSvc_B31E7F1C(),
			header);
		if (ret != 0) {
			s_clientMutex.Unlock();
			return ret;
		}
		paf::common::MainThreadCallList::Register(checkLogicEvents, NULL);
	}
	s_clientMutex.Unlock();
	return 0;
}

int sceTelephonyInternalTerminate(void)
{
	uint8_t header[8];

	s_clientMutex.Lock();
	if (s_initializeCount <= 0) {
		s_clientMutex.Unlock();
		return telephony::TEL_ERR_NOT_INITIALIZED;
	}
	if (--s_initializeCount > 0) {
		s_clientMutex.Unlock();
		return 0;
	}

	paf::common::MainThreadCallList::Unregister(checkLogicEvents, NULL);
	SceShellSvc_7CBF442B(TELEPHONY_SHELL_SVC_EVENT_GENERAL_LOGIC);
	SceShellSvc_7CBF442B(TELEPHONY_SHELL_SVC_EVENT_SMS_LOGIC);
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeHeaderOnly<TELEPHONY_METHOD_UNREGISTER_SESSION>(SceShellSvc_B31E7F1C(),
		header);
	s_clientMutex.Unlock();
	return ret;
}

int sceTelephonyInternalRegisterGeneralLogicCallback(
	SceTelephonyInternalGeneralLogicCallback callback, void *arg)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	s_generalLogicCallbacks[callback] = arg;
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

int sceTelephonyInternalUnregisterGeneralLogicCallback(
	SceTelephonyInternalGeneralLogicCallback callback, void *arg)
{
	(void)arg;
	paf::thread::RMutex::main_thread_mutex.Lock();
	GeneralLogicCallbackMap::iterator it = s_generalLogicCallbacks.find(callback);
	if (it != s_generalLogicCallbacks.end())
		s_generalLogicCallbacks._Erase(it.node);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

int sceTelephonyInternalRegisterSmsLogicCallback(
	SceTelephonyInternalSmsLogicCallback callback, void *arg)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	s_smsLogicCallbacks[callback] = arg;
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

int sceTelephonyInternalUnregisterSmsLogicCallback(
	SceTelephonyInternalSmsLogicCallback callback, void *arg)
{
	(void)arg;
	paf::thread::RMutex::main_thread_mutex.Lock();
	SmsLogicCallbackMap::iterator it = s_smsLogicCallbacks.find(callback);
	if (it != s_smsLogicCallbacks.end())
		s_smsLogicCallbacks._Erase(it.node);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}


int sceTelephonyInternalGetGeneralLogicStatus(int *status)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_GENERAL_LOGIC_STATE, sizeof(int)>(SceShellSvc_B31E7F1C(), header, status);
}

int sceTelephonyInternalGetFlightMode(int *flightMode)
{
	if (flightMode == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_FLIGHT_MODE, sizeof(int)>(SceShellSvc_B31E7F1C(), header, flightMode);
}

int sceTelephonyInternalEnableWwan(int enable)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetValue<TELEPHONY_METHOD_SET_ENABLE_WWAN>(SceShellSvc_B31E7F1C(), header, enable);
}

int sceTelephonyInternalIsEnableWwan(int *enabled)
{
	if (enabled == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_ENABLE_WWAN, sizeof(int)>(SceShellSvc_B31E7F1C(), header, enabled);
}

int sceTelephonyInternalGetPhoneNumber(char *phoneNumber)
{
	if (phoneNumber == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeGet<TELEPHONY_METHOD_GET_PHONE_NUMBER, SCE_TELEPHONY_INTERNAL_PHONE_NUMBER_SIZE>(SceShellSvc_B31E7F1C(), header,
		phoneNumber);
	if (ret != 0)
		sce_paf_memset(phoneNumber, 0, SCE_TELEPHONY_INTERNAL_PHONE_NUMBER_SIZE);
	return ret;
}

int sceTelephonyInternalGetImei(char *imei)
{
	if (imei == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeGet<TELEPHONY_METHOD_GET_IMEI, SCE_TELEPHONY_INTERNAL_IMEI_SIZE>(SceShellSvc_B31E7F1C(), header, imei);
	if (ret != 0)
		sce_paf_memset(imei, 0, SCE_TELEPHONY_INTERNAL_IMEI_SIZE);
	return ret;
}

int sceTelephonyInternalGetIccid(char *iccid)
{
	if (iccid == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeGet<TELEPHONY_METHOD_GET_ICCID, SCE_TELEPHONY_INTERNAL_ICCID_SIZE>(SceShellSvc_B31E7F1C(), header, iccid);
	if (ret != 0)
		sce_paf_memset(iccid, 0, SCE_TELEPHONY_INTERNAL_ICCID_SIZE);
	return ret;
}

int sceTelephonyInternalVerifyPin(const char *pin)
{
	if (pin == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetData<TELEPHONY_METHOD_VERIFY_PIN, SCE_TELEPHONY_INTERNAL_PIN_SIZE>(SceShellSvc_B31E7F1C(), header, pin);
}

int sceTelephonyInternalUnblockPin(const char *puk, const char *newPin)
{
	if (puk == NULL || newPin == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeUnblockPin(SceShellSvc_B31E7F1C(), header, puk, newPin);
}

int sceTelephonyInternalGetPinStatus(int *status)
{
	if (status == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_PIN_STATUS, sizeof(int)>(SceShellSvc_B31E7F1C(), header, status);
}

int sceTelephonyInternalGetPinRemain(int *remain)
{
	if (remain == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_PIN_REMAIN, sizeof(int)>(SceShellSvc_B31E7F1C(), header, remain);
}

int sceTelephonyInternalSetApnInfoTemp(const TelOperatorApnRawRecord *apnInfo)
{
	if (apnInfo == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetData<TELEPHONY_METHOD_SET_APN_INFO_TEMP, sizeof(TelOperatorApnRawRecord)>(SceShellSvc_B31E7F1C(), header,
		apnInfo);
}

int sceTelephonyInternalSetApnInfoSave(const TelOperatorApnRawRecord *apnInfo)
{
	if (apnInfo == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetData<TELEPHONY_METHOD_SET_APN_INFO_SAVE, sizeof(TelOperatorApnRawRecord)>(SceShellSvc_B31E7F1C(), header,
		apnInfo);
}

int sceTelephonyInternalSetApnInfoWithBillingPlan(const TelOperatorApnRawRecord *apnInfo)
{
	if (apnInfo == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetData<TELEPHONY_METHOD_SET_APN_INFO_WITH_BILLING_PLAN,
		sizeof(TelOperatorApnRawRecord)>(SceShellSvc_B31E7F1C(), header, apnInfo);
}

int sceTelephonyInternalRestoreApnInfo(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_RESTORE_APN_INFO>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalGetProductCode(int *productCode)
{
	if (productCode == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_PRODUCT_TARGET_OPERATOR, sizeof(int)>(SceShellSvc_B31E7F1C(), header,
		productCode);
}

int sceTelephonyInternalGetOperatorProfileCount(int productCode, int *count)
{
	if (count == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGetIndexed<TELEPHONY_METHOD_GET_OPERATOR_PROFILE_COUNT, sizeof(int)>(SceShellSvc_B31E7F1C(), header,
		productCode, count);
}

int sceTelephonyInternalGetOperatorProfile(int index, TelOperatorProfileRawRecord *profile)
{
	if (profile == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGetIndexed<TELEPHONY_METHOD_GET_OPERATOR_PROFILE,
		sizeof(TelOperatorProfileRawRecord)>(SceShellSvc_B31E7F1C(), header, index, profile);
}

int sceTelephonyInternalGetApnInfoListCount(int *count)
{
	if (count == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_APN_INFO_LIST_COUNT, sizeof(int)>(SceShellSvc_B31E7F1C(), header, count);
}

int sceTelephonyInternalGetApnInfoListItem(int index, TelOperatorApnRawRecord *apnInfo)
{
	if (apnInfo == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGetIndexed<TELEPHONY_METHOD_GET_APN_INFO_LIST_ITEM,
		sizeof(TelOperatorApnRawRecord)>(SceShellSvc_B31E7F1C(), header, index, apnInfo);
}

int sceTelephonyInternalGetCurrentApnInfo(TelOperatorApnRawRecord *apnInfo)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_CURRENT_APN_INFO, sizeof(TelOperatorApnRawRecord)>(SceShellSvc_B31E7F1C(), header,
		apnInfo);
}

int sceTelephonyInternalGetNetRegistrationInfo(SceTelephonyInternalNetRegistrationInfo *info)
{
	if (info == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_NET_REGISTRATION_INFO,
		sizeof(SceTelephonyInternalNetRegistrationInfo)>(SceShellSvc_B31E7F1C(), header, info);
}

int sceTelephonyInternalSetRegistrationAppNetMode(int mode)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetValue<TELEPHONY_METHOD_SET_REGISTRATION_APP_NET_MODE>(SceShellSvc_B31E7F1C(), header, mode);
}

int sceTelephonyInternalCheckSimCondition(int *condition)
{
	if (condition == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_CHECK_SIM_CONDITION, sizeof(int)>(SceShellSvc_B31E7F1C(), header, condition);
}

int sceTelephonyInternalGetControlKeyState(int *state)
{
	if (state == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_CONTROL_KEY_STATE, sizeof(int)>(SceShellSvc_B31E7F1C(), header, state);
}

int sceTelephonyInternalIs3GModel(int *is3G)
{
	if (is3G == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_IS_3G_MODEL, sizeof(int)>(SceShellSvc_B31E7F1C(), header, is3G);
}

int sceTelephonyInternalIsApnInfoInitialized(int *initialized)
{
	if (initialized == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_IS_APN_INIT, sizeof(int)>(SceShellSvc_B31E7F1C(), header, initialized);
}

int sceTelephonyInternalGetConditionError(int *error)
{
	if (error == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_CONDITION_ERROR, sizeof(int)>(SceShellSvc_B31E7F1C(), header, error);
}

int sceTelephonyInternalGetCurrentSignalLevel(int *level)
{
	if (level == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_CURRENT_SIGNAL_LEVEL, sizeof(int)>(SceShellSvc_B31E7F1C(), header, level);
}

int sceTelephonyInternalSetBillingPlan(int billingPlan)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetValue<TELEPHONY_METHOD_SET_BILLING_PLAN>(SceShellSvc_B31E7F1C(), header, billingPlan);
}

int sceTelephonyInternalGetBillingPlan(int *billingPlan)
{
	if (billingPlan == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_BILLING_PLAN, sizeof(int)>(SceShellSvc_B31E7F1C(), header, billingPlan);
}

int sceTelephonyInternalSetDebugForceFlag(int flag)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetValue<TELEPHONY_METHOD_SET_DEBUG_FORCE_FLAG>(SceShellSvc_B31E7F1C(), header, flag);
}

int sceTelephonyInternalGetDebugForceFlag(int *flag)
{
	if (flag == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeGet<TELEPHONY_METHOD_GET_DEBUG_FORCE_FLAG, sizeof(int)>(SceShellSvc_B31E7F1C(), header, flag);
	if (ret != 0)
		*flag = 0;
	return ret;
}

int sceTelephonyInternalReleasePdpContext(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_RELEASE_PDP_CONTEXT>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalCheckImsiForOperatorCode(const int *operatorCode)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetData<TELEPHONY_METHOD_CHECK_IMSI_FOR_OPERATOR_CODE, sizeof(int)>(SceShellSvc_B31E7F1C(), header,
		operatorCode);
}

int sceTelephonyInternalDeleteAllSmsMessage(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_DELETE_ALL_SMS_MESSAGE>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalEnableUsbSetting(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_ENABLE_USB_SETTING>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalDisableUsbSetting(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_DISABLE_USB_SETTING>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalSetCarrierTestInfoDetail(int enable)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetValue<TELEPHONY_METHOD_SET_CARRIER_TEST_INFO_DETAIL>(SceShellSvc_B31E7F1C(), header, enable);
}

int sceTelephonyInternalGetCarrierTestInfo(char *infoBuf)
{
	if (infoBuf == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_CARRIER_TEST_INFO, 257>(SceShellSvc_B31E7F1C(), header, infoBuf);
}

int sceTelephonyInternalSetPinProtection(int enable, const char *pin)
{
	if (pin == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetPinProtection(SceShellSvc_B31E7F1C(), header, enable, pin);
}

int sceTelephonyInternalIsPinProtected(int *enabled)
{
	if (enabled == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_IS_PIN_PROTECTED, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, enabled);
}

int sceTelephonyInternalChangePinCode(const char *oldPin, const char *newPin)
{
	if (oldPin == NULL || newPin == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeTwoPins<TELEPHONY_METHOD_CHANGE_PIN_CODE>(
		SceShellSvc_B31E7F1C(), header, oldPin, newPin);
}

int sceTelephonyInternalGetSmsDbPath(char *pathBuf)
{
	if (pathBuf == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_SMS_DB_PATH, 128>(
		SceShellSvc_B31E7F1C(), header, pathBuf);
}

int sceTelephonyInternalDeleteSmsMessage(SceUInt64 messageId)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetDataFirst<TELEPHONY_METHOD_DELETE_SMS_MESSAGE, sizeof(SceUInt64)>(
		SceShellSvc_B31E7F1C(), header, &messageId);
}

int sceTelephonyInternalInitApnInfo(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_INIT_APN_INFO>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalStartNetScan(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_START_NET_SCAN>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalCancelNetScan(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_CANCEL_NET_SCAN>(SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalGetNetScanInfoCount(int *count)
{
	if (count == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_NET_SCAN_INFO_COUNT, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, count);
}

int sceTelephonyInternalGetNetScanInfoItem(int index, void *rawInfo)
{
	if (rawInfo == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGetIndexed<TELEPHONY_METHOD_GET_NET_SCAN_INFO_ITEM, 92>(
		SceShellSvc_B31E7F1C(), header, index, rawInfo);
}

int sceTelephonyInternalSetAutoNetRegister(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeHeaderOnly<TELEPHONY_METHOD_SET_AUTO_NET_REGISTER>(
		SceShellSvc_B31E7F1C(), header);
}

int sceTelephonyInternalSelectOperator(const void *rawInfo)
{
	if (rawInfo == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetData<TELEPHONY_METHOD_SELECT_OPERATOR, 92>(
		SceShellSvc_B31E7F1C(), header, rawInfo);
}

int sceTelephonyInternalSetDataRoaming(int enable)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetValue<TELEPHONY_METHOD_SET_DATA_ROAMING>(
		SceShellSvc_B31E7F1C(), header, enable);
}

int sceTelephonyInternalGetDataRoaming(int *enabled)
{
	if (enabled == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_DATA_ROAMING, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, enabled);
}

int sceTelephonyInternalGetSimLockStatus(int *status)
{
	if (status == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_SIM_LOCK_STATUS, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, status);
}

int sceTelephonyInternalIsManualNetworkSelection(int *isManual)
{
	if (isManual == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_IS_MANUAL_NETWORK_SELECTION, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, isManual);
}

int sceTelephonyInternalUnlockSim(const char *key)
{
	if (key == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetDataFirst<TELEPHONY_METHOD_UNLOCK_SIM, 16>(
		SceShellSvc_B31E7F1C(), header, key);
}

int sceTelephonyInternalUnblockSim(const char *key)
{
	if (key == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetDataFirst<TELEPHONY_METHOD_UNBLOCK_SIM, 16>(
		SceShellSvc_B31E7F1C(), header, key);
}

int sceTelephonyInternalGetSimUnlockRemain(int *remain)
{
	if (remain == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_SIM_UNLOCK_REMAIN, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, remain);
}

int sceTelephonyInternalGetSimUnblockRemain(int *remain)
{
	if (remain == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_SIM_UNBLOCK_REMAIN, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, remain);
}

int sceTelephonyInternalGetOperatorCode(int *operatorCode)
{
	if (operatorCode == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_OPERATOR_CODE, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, operatorCode);
}

int sceTelephonyInternalGetCurrentNetworkInfo(SceTelephonyInternalNetRegistrationInfo *info)
{
	if (info == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_GET_CURRENT_NETWORK_INFO,
		sizeof(SceTelephonyInternalNetRegistrationInfo)>(
		SceShellSvc_B31E7F1C(), header, info);
}

int sceTelephonyInternalGetPlmnModeBit(int *enabled)
{
	if (enabled == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeGet<TELEPHONY_METHOD_GET_PLMN_MODE_BIT, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, enabled);
	if (ret != 0)
		*enabled = 1;
	return ret;
}

int sceTelephonyInternalIsFirmwareUpdateAvailable(int *available)
{
	if (available == NULL)
		return SCE_TELEPHONY_INTERNAL_ERROR_INVALID_POINTER;
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeGet<TELEPHONY_METHOD_IS_FIRMWARE_UPDATE_AVAILABLE, sizeof(int)>(
		SceShellSvc_B31E7F1C(), header, available);
}
