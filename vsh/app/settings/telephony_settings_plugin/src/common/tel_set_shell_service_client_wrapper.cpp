#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR

#include <stddef.h>
#include <std/string.h>
#include "tel_set_shell_service_client_wrapper.h"
#include "tel_settings_ipc_ext.h"

namespace telephony {
namespace settings {

namespace {

struct LogicEventMapEntry {
	int logicEventId;
	int kind;
	int wrapperEventId;
};

static const LogicEventMapEntry s_eventMap[41] = {
	{ 0x420, 0, 0x20009 }, { 0x421, 0, 0x2000A }, { 0x40F, 0, 0x20003 },
	{ 0x411, 0, 0x20004 }, { 0x409, 0, 0x20005 }, { 0x40E, 0, 0x20006 },
	{ 0x40A, 0, 0x20004 }, { 0x410, 0, 0x20006 }, { 0x41E, 0, 0x20001 },
	{ 0x41F, 0, 0x20002 }, { 0x422, 0, 0x20007 }, { 0x423, 0, 0x20008 },
	{ 0x425, 0, 0x20012 }, { 0x426, 0, 0x20013 }, { 0x427, 0, 0x20014 },
	{ 0x428, 0, 0x20015 }, { 0x42B, 0, 0x2001C }, { 0x42C, 0, 0x2001D },
	{ 0x42E, 0, 0x20019 }, { 0x42F, 0, 0x20016 }, { 0x430, 0, 0x20017 },
	{ 0x431, 0, 0x20018 }, { 0x405, 0, 0x2001E }, { 0x437, 0, 0x20020 },
	{ 0x438, 0, 0x20021 }, { 0x439, 0, 0x20022 }, { 0x43A, 0, 0x20023 },
	{ 0x432, 0, 0x2001F }, { 0x43B, 0, 0x20025 }, { 0x43E, 0, 0x2002A },
	{ 0x434, 0, 0x2002B }, { 0x43F, 0, 0x2002C }, { 0x440, 0, 0x2002D },
	{ 0x442, 0, 0x2002E }, { 0x443, 0, 0x2002F }, { 0x501, 0, 0x20010 },
	{ 0x502, 0, 0x20011 }, { 0x503, 0, 0x20026 }, { 0x504, 0, 0x20027 },
	{ 0x509, 2, 0x20028 }, { 0x50A, 0, 0x20029 }
};

class TelSmsMessageIdEvent : public TelEventInfo {
public:
	TelSmsMessageIdEvent(int eventId, int eventArg, int eventResult,
			     const TelSmsMessageId &messageId)
		: TelEventInfo(eventId, eventArg, eventResult), m_messageId(messageId)
	{
		SetCategory(2);
	}
	virtual ~TelSmsMessageIdEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(
				new (telGetAllocator()) TelSmsMessageIdEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_messageId.IsValid(); }
	virtual void SetData(const TelSmsMessageId &data) { m_messageId = data; }
	virtual void GetData(TelSmsMessageId *outData) const
	{
		if (outData != NULL)
			*outData = m_messageId;
	}
	virtual const TelSmsMessageId &GetDataRef() const { return m_messageId; }

private:
	TelSmsMessageId m_messageId;
};

} /* namespace */

/* 0x810F6140 */
int TelSetShellServiceClientWrapperFactory::Create(int type,
						   TelSetShellServiceClientInterface **outClient)
{
	if (type == 0)
		*outClient = new TelSetShellServiceClientWrapper();
	return (*outClient != NULL) ? 0 : (int)0x80100800;
}

/* 0x810F616C */
int TelSetShellServiceClientWrapperFactory::Destroy(TelSetShellServiceClientInterface **client)
{
	if (*client == NULL)
		return (int)0x80100801;
	delete *client;
	*client = NULL;
	return 0;
}

/* 0x8110B228 */
TelSetShellServiceClientWrapper::TelSetShellServiceClientWrapper()
	: telephony::gui::common::TelObservableImpl<TelSetShellServiceClientInterface>(
		"SceTelSetShellSvcClient")
{
}

/* 0x8110B248 */
int TelSetShellServiceClientWrapper::Initialize(bool dialogMode)
{
	(void)dialogMode;
	int err = sceTelephonyInternalInitialize();

	if (err == 0) {
		err = sceTelephonyInternalRegisterGeneralLogicCallback(OnGeneralLogicEvent, this);
		if (err == 0)
			return sceTelephonyInternalRegisterSmsLogicCallback(OnSmsLogicEvent, this);
	}
	return err;
}

/* 0x8110B276 */
int TelSetShellServiceClientWrapper::Terminate()
{
	sceTelephonyInternalUnregisterSmsLogicCallback(OnSmsLogicEvent, this);
	sceTelephonyInternalUnregisterGeneralLogicCallback(OnGeneralLogicEvent, this);
	return sceTelephonyInternalTerminate();
}

/* 0x8110B29C */
int TelSetShellServiceClientWrapper::EnableWwan(bool enable)
{
	return sceTelephonyInternalEnableWwan(enable ? 1 : 0);
}

/* 0x8110B2A6 */
int TelSetShellServiceClientWrapper::IsEnableWwan(bool *enabled)
{
	int val = 0;
	int err = sceTelephonyInternalIsEnableWwan(&val);

	*enabled = (val != 0);
	return err;
}

/* 0x8110B2DC */
int TelSetShellServiceClientWrapper::VerifyPin(const TelPinCode &pin)
{
	char buf[SCE_TELEPHONY_INTERNAL_PIN_SIZE];

	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_strncpy(buf, pin.GetCode().c_str(), sizeof(buf));
	return sceTelephonyInternalVerifyPin(buf);
}

/* 0x8110B31C */
int TelSetShellServiceClientWrapper::UnblockPin(const TelPukCode &puk, const TelPinCode &newPin)
{
	char pukBuf[SCE_TELEPHONY_INTERNAL_PIN_SIZE];
	char pinBuf[SCE_TELEPHONY_INTERNAL_PIN_SIZE];

	sce_paf_memset(pukBuf, 0, sizeof(pukBuf));
	sce_paf_memset(pinBuf, 0, sizeof(pinBuf));
	sce_paf_strncpy(pukBuf, puk.GetCode().c_str(), sizeof(pukBuf));
	sce_paf_strncpy(pinBuf, newPin.GetCode().c_str(), sizeof(pinBuf));
	return sceTelephonyInternalUnblockPin(pukBuf, pinBuf);
}

/* 0x8110B380 */
int TelSetShellServiceClientWrapper::SetPinProtection(bool enable, const TelPinCode &pin)
{
	char buf[SCE_TELEPHONY_INTERNAL_PIN_SIZE];

	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_strncpy(buf, pin.GetCode().c_str(), sizeof(buf));
	return sceTelephonyInternalSetPinProtection(enable ? 1 : 0, buf);
}

/* 0x8110B3C4 */
int TelSetShellServiceClientWrapper::IsPinProtected(bool *enabled)
{
	int val = 0;
	int err = sceTelephonyInternalIsPinProtected(&val);

	*enabled = (val != 0);
	return err;
}

/* 0x8110B3FA */
int TelSetShellServiceClientWrapper::ChangePinCode(const TelPinCode &oldPin,
						   const TelPinCode &newPin)
{
	char oldBuf[SCE_TELEPHONY_INTERNAL_PIN_SIZE];
	char newBuf[SCE_TELEPHONY_INTERNAL_PIN_SIZE];

	sce_paf_memset(oldBuf, 0, sizeof(oldBuf));
	sce_paf_memset(newBuf, 0, sizeof(newBuf));
	sce_paf_strncpy(oldBuf, oldPin.GetCode().c_str(), sizeof(oldBuf));
	sce_paf_strncpy(newBuf, newPin.GetCode().c_str(), sizeof(newBuf));
	return sceTelephonyInternalChangePinCode(oldBuf, newBuf);
}

/* 0x8110B45E */
int TelSetShellServiceClientWrapper::GetPinStatus(int *status)
{
	return sceTelephonyInternalGetPinStatus(status);
}

/* 0x8110B468 */
int TelSetShellServiceClientWrapper::GetPinRemain(int *remain)
{
	return sceTelephonyInternalGetPinRemain(remain);
}

/* 0x8110B472 */
int TelSetShellServiceClientWrapper::StartNetScan()
{
	return sceTelephonyInternalStartNetScan();
}

/* 0x8110B47A */
int TelSetShellServiceClientWrapper::CancelNetScan()
{
	return sceTelephonyInternalCancelNetScan();
}

/* 0x8110B482 */
int TelSetShellServiceClientWrapper::GetNetScanInfoList(TelObjectList<TelNetScanInfo> *list)
{
	int count = 0;
	int err = sceTelephonyInternalGetNetScanInfoCount(&count);

	if (err == 0 && count > 0) {
		for (int i = 0; i < count; ++i) {
			uint8_t raw[92];

			sce_paf_memset(raw, 0, sizeof(raw));
			err = sceTelephonyInternalGetNetScanInfoItem(i, raw);
			if (err != 0)
				break;
			TelNetScanInfo info;

			info.UnpackFromRaw(reinterpret_cast<const TelNetScanRawRecord *>(raw));
			list->GetItems().push_back(info);
		}
	}
	return err;
}

/* 0x8110B540 */
int TelSetShellServiceClientWrapper::SelectOperator(const TelNetScanInfo &info)
{
	TelNetScanInfo copy(info);
	uint8_t raw[92];

	sce_paf_memset(raw, 0, sizeof(raw));
	copy.PackToRaw(reinterpret_cast<TelNetScanRawRecord *>(raw));
	sceTelephonyInternalSelectOperator(raw);
	return 0;
}

/* 0x8110B58C */
int TelSetShellServiceClientWrapper::ChangeSmsMessageStatus(SceUInt64 messageId, int status)
{
	return sceTelephonyInternalChangeSmsMessageStatus(messageId, status);
}

/* 0x8110B59C */
int TelSetShellServiceClientWrapper::SetApnInfo(const TelephonyOperator &apn)
{
	TelOperatorApnRawRecord raw;

	sce_paf_memset(&raw, 0, sizeof(raw));
	sce_paf_strncpy(raw.apnName, apn.GetName().c_str(), sizeof(raw.apnName));
	sce_paf_strncpy(raw.userId, apn.GetUserId().c_str(), sizeof(raw.userId));
	sce_paf_strncpy(raw.password, apn.GetPassword().c_str(), sizeof(raw.password));
	return sceTelephonyInternalSetApnInfoTemp(&raw);
}

/* 0x8110B606 */
int TelSetShellServiceClientWrapper::RestoreApnInfo()
{
	return sceTelephonyInternalRestoreApnInfo();
}

/* 0x8110B60E */
int TelSetShellServiceClientWrapper::GetGeneralLogicStatus(int *status)
{
	return sceTelephonyInternalGetGeneralLogicStatus(status);
}

/* 0x8110B618 */
int TelSetShellServiceClientWrapper::GetConditionError(int *error)
{
	return sceTelephonyInternalGetConditionError(error);
}

/* 0x8110B622 */
int TelSetShellServiceClientWrapper::CheckSimCondition(int *condition)
{
	return sceTelephonyInternalCheckSimCondition(condition);
}

/* 0x8110B62C */
int TelSetShellServiceClientWrapper::SetDataRoaming(const bool &enable)
{
	return sceTelephonyInternalSetDataRoaming(enable ? 1 : 0);
}

/* 0x8110B636 */
int TelSetShellServiceClientWrapper::GetDataRoaming(bool *enabled)
{
	int val = 0;
	int err = sceTelephonyInternalGetDataRoaming(&val);

	*enabled = (val != 0);
	return err;
}

/* 0x8110B66C */
int TelSetShellServiceClientWrapper::SetAutoNetRegister()
{
	return sceTelephonyInternalSetAutoNetRegister();
}

/* 0x8110B674 */
int TelSetShellServiceClientWrapper::GetFlightMode(bool *flightMode)
{
	int val = 0;
	int err = sceTelephonyInternalGetFlightMode(&val);

	if (err == 0)
		*flightMode = (val != 0);
	return err;
}

/* 0x8110B6B2 */
int TelSetShellServiceClientWrapper::GetApnInfoList(TelObjectList<TelOperatorApnInfo> *list)
{
	list->GetItems().clear();
	int count = 0;
	int err = sceTelephonyInternalGetApnInfoListCount(&count);

	if (err == 0) {
		for (int i = 0; i < count; ++i) {
			TelOperatorApnRawRecord raw;

			err = sceTelephonyInternalGetApnInfoListItem(i, &raw);
			if (err != 0)
				break;
			TelOperatorApnInfo info;

			info.UnpackFromRaw(&raw);
			list->GetItems().push_back(info);
		}
	}
	return err;
}

/* 0x8110B76E */
int TelSetShellServiceClientWrapper::GetCurrentApnInfo(TelephonyOperator *apn)
{
	TelOperatorApnRawRecord raw;
	int err = sceTelephonyInternalGetCurrentApnInfo(&raw);

	if (err == 0) {
		paf::string name(raw.apnName);
		paf::string user(raw.userId);
		paf::string pass(raw.password);

		apn->SetCredentials(name, user, pass);
	}
	return err;
}

/* 0x8110B866 */
int TelSetShellServiceClientWrapper::IsManualNetworkSelection(bool *isManual)
{
	int val = 0;
	int err = sceTelephonyInternalIsManualNetworkSelection(&val);

	if (err == 0)
		*isManual = (val != 0);
	return err;
}

/* 0x8110B8A4 */
int TelSetShellServiceClientWrapper::UnlockSim(const TelControlKey &key)
{
	char buf[16];

	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_strncpy(buf, key.GetKey().c_str(), sizeof(buf));
	return sceTelephonyInternalUnlockSim(buf);
}

/* 0x8110B9AE */
int TelSetShellServiceClientWrapper::UnblockSim(const TelControlKey &key)
{
	char buf[16];

	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_strncpy(buf, key.GetKey().c_str(), sizeof(buf));
	return sceTelephonyInternalUnblockSim(buf);
}

/* 0x8110BAB8 */
int TelSetShellServiceClientWrapper::GetSimUnlockRemain(int *remain)
{
	return sceTelephonyInternalGetSimUnlockRemain(remain);
}

/* 0x8110BAC2 */
int TelSetShellServiceClientWrapper::GetSimUnblockRemain(int *remain)
{
	return sceTelephonyInternalGetSimUnblockRemain(remain);
}

/* 0x8110BACC */
int TelSetShellServiceClientWrapper::InitApnInfo()
{
	return sceTelephonyInternalInitApnInfo();
}

/* 0x8110BAD4 */
int TelSetShellServiceClientWrapper::GetNetRegistrationInfo(TelNetworkInfo *info)
{
	SceTelephonyInternalNetRegistrationInfo raw;
	int err = sceTelephonyInternalGetNetRegistrationInfo(&raw);

	if (err == 0) {
		info->SetRegistrationState(raw.registrationState);
		info->SetPlmnCodes((uint16_t)raw.mcc, (uint16_t)raw.mnc);
		info->SetSignalRssi(raw.signalRssi);
		return 0;
	}
	return err;
}

/* 0x8110BB48 */
int TelSetShellServiceClientWrapper::GetCurrentNetworkInfo(TelNetworkInfo *info)
{
	SceTelephonyInternalNetRegistrationInfo raw;
	int err = sceTelephonyInternalGetCurrentNetworkInfo(&raw);

	if (err == 0) {
		info->SetRegistrationState(raw.registrationState);
		info->SetPlmnCodes((uint16_t)raw.mcc, (uint16_t)raw.mnc);
		info->SetSignalRssi(raw.signalRssi);
		return 0;
	}
	return err;
}

/* 0x8110BBBC */
int TelSetShellServiceClientWrapper::GetControlKeyState(int *state)
{
	int val = 0;
	int err = sceTelephonyInternalGetControlKeyState(&val);

	if (err == 0)
		*state = val;
	return err;
}

/* 0x8110BBF4 */
int TelSetShellServiceClientWrapper::GetSimLockStatus(int *status)
{
	int val = 0;
	int err = sceTelephonyInternalGetSimLockStatus(&val);

	if (err == 0)
		*status = val;
	return err;
}

/* 0x8110BC2C */
int TelSetShellServiceClientWrapper::IsApnInfoInitialized(bool *initialized)
{
	int val = 0;
	int err = sceTelephonyInternalIsApnInfoInitialized(&val);

	if (err == 0)
		*initialized = (val != 0);
	return err;
}

/* 0x8110BC6A */
int TelSetShellServiceClientWrapper::GetProductCode(int *productCode)
{
	return sceTelephonyInternalGetProductCode(productCode);
}

/* 0x8110BC74 */
int TelSetShellServiceClientWrapper::GetOperatorCode(int *operatorCode)
{
	int val = 0;
	int err = sceTelephonyInternalGetBillingPlan(&val);

	if (err == 0)
		*operatorCode = val;
	return err;
}

/* 0x8110BCAC */
int TelSetShellServiceClientWrapper::DeleteAllSmsMessage()
{
	return sceTelephonyInternalDeleteAllSmsMessage();
}

/* 0x8110BCB4 */
int TelSetShellServiceClientWrapper::DeleteSmsMessage(const TelSmsMessageId &messageId)
{
	return sceTelephonyInternalDeleteSmsMessage(messageId.GetValue());
}

/* 0x8110BCC2 */
int TelSetShellServiceClientWrapper::GetPlmnModeBit(bool *enabled)
{
	int val = 0;
	int err = sceTelephonyInternalGetPlmnModeBit(&val);

	if (err == 0)
		*enabled = (val != 0);
	return err;
}

/* 0x8110BD00 */
int TelSetShellServiceClientWrapper::ReleasePdpContext()
{
	return sceTelephonyInternalReleasePdpContext();
}

/* 0x8110BD08 */
int TelSetShellServiceClientWrapper::CheckImsiForOperatorCode(int operatorCode, bool *matched)
{
	int code = operatorCode;
	int res = sceTelephonyInternalCheckImsiForOperatorCode(&code);

	if (res >= 0) {
		*matched = (res > 0);
		return 0;
	}
	*matched = false;
	return res;
}

/* 0x8110BD48 */
int TelSetShellServiceClientWrapper::GetPhoneNumber(TelPhoneNumber *phoneNumber)
{
	char buf[SCE_TELEPHONY_INTERNAL_PHONE_NUMBER_SIZE];

	sce_paf_memset(buf, 0, sizeof(buf));
	int err = sceTelephonyInternalGetPhoneNumber(buf);

	if (err >= 0)
		phoneNumber->SetDigits(buf);
	return err;
}

/* 0x8110BD92 */
int TelSetShellServiceClientWrapper::IsFirmwareUpdateAvailable(bool *available)
{
	int val = 0;
	int err = sceTelephonyInternalGetOperatorCode(&val);

	if (err == 0) {
		*available = (val > 0);
		return 0;
	}
	return err;
}

/* 0x8110BDD2 */
int TelSetShellServiceClientWrapper::GetSmsDbPath(paf::string *path)
{
	char buf[128];

	sce_paf_memset(buf, 0, sizeof(buf));
	int err = sceTelephonyInternalGetSmsDbPath(buf);

	if (err == 0)
		path->append(buf, sizeof(buf));
	return err;
}

/* 0x8110BE62 */
void TelSetShellServiceClientWrapper::DispatchLogicEvent(const TelEventInfo &event)
{
	for (unsigned int i = 0; i < 41; ++i) {
		if (s_eventMap[i].logicEventId == event.GetEventId()) {
			if (s_eventMap[i].kind == 2) {
				TelSmsMessageId msgId;
				TelSmsMessageIdEvent ev(s_eventMap[i].wrapperEventId,
							event.GetEventArg(),
							event.GetEventResult(), msgId);

				NotifyObservers(ev);
			} else {
				TelEventInfo ev(s_eventMap[i].wrapperEventId,
						event.GetEventArg(),
						event.GetEventResult());

				NotifyObservers(ev);
			}
			return;
		}
	}
}

/* 0x8110BF70 */
void TelSetShellServiceClientWrapper::OnGeneralLogicEvent(
	const SceTelephonyInternalGeneralLogicEvent *event, void *arg)
{
	if (arg != NULL && event != NULL) {
		TelSetShellServiceClientWrapper *self =
			static_cast<TelSetShellServiceClientWrapper *>(arg);
		TelEventInfo ev(event->eventId, event->eventArg, event->eventResult);

		self->DispatchLogicEvent(ev);
	}
}

/* 0x8110BFB6 */
void TelSetShellServiceClientWrapper::OnSmsLogicEvent(
	const SceTelephonyInternalSmsLogicEvent *event, void *arg)
{
	if (arg != NULL && event != NULL) {
		TelSetShellServiceClientWrapper *self =
			static_cast<TelSetShellServiceClientWrapper *>(arg);
		TelEventInfo ev(event->eventId, event->eventArg, event->eventResult);

		self->DispatchLogicEvent(ev);
	}
}

} /* namespace settings */
} /* namespace telephony */
