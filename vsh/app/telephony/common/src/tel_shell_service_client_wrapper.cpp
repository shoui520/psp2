/*
 * tel_shell_service_client_wrapper.cpp: TelShellServiceClientWrapper
 * (SceTelReg 3.650.011-CEX: 0x81038CF0..0x81038D41, 0x81038E72..0x8103A453).
 */
#include <stddef.h>
#include "tel_shell_service_client_wrapper.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* how a logic event of the shell service reaches the observers */
struct TelLogicEventMapping {
	int m_logicEventId;
	/* 2: an SMS event, which carries the message's id */
	int m_category;
	int m_eventId;
};

/* the logic events the wrapper passes on, and the events they become */
TelLogicEventMapping s_logicEventMappings[] = {
	{ 0x420, 0, 0x20009 }, { 0x421, 0, 0x2000A }, { 0x40F, 0, 0x20003 },
	{ 0x411, 0, 0x20004 }, { 0x409, 0, 0x20005 }, { 0x40E, 0, 0x20006 },
	{ 0x40A, 0, 0x20004 }, { 0x410, 0, 0x20006 }, { 0x41E, 0, 0x20001 },
	{ 0x41F, 0, 0x20002 }, { 0x422, 0, 0x20007 }, { 0x423, 0, 0x20008 },
	{ 0x501, 0, 0x20010 }, { 0x502, 0, 0x20011 }, { 0x425, 0, 0x20012 },
	{ 0x426, 0, 0x20013 }, { 0x427, 0, 0x20014 }, { 0x428, 0, 0x20015 },
	{ 0x42B, 0, 0x2001C }, { 0x42C, 0, 0x2001D }, { 0x42E, 0, 0x20019 },
	{ 0x42F, 0, 0x20016 }, { 0x430, 0, 0x20017 }, { 0x431, 0, 0x20018 },
	{ 0x405, 0, 0x2001E }, { 0x437, 0, 0x20020 }, { 0x438, 0, 0x20021 },
	{ 0x439, 0, 0x20022 }, { 0x43A, 0, 0x20023 }, { 0x43B, 0, 0x20025 },
	{ 0x432, 0, 0x2001F }, { 0x434, 0, 0x2002B }, { 0x43F, 0, 0x2002C },
	{ 0x440, 0, 0x2002D }, { 0x501, 0, 0x20010 }, { 0x502, 0, 0x20011 },
	{ 0x503, 0, 0x20026 }, { 0x504, 0, 0x20027 }, { 0x509, 2, 0x20028 },
	{ 0x50A, 0, 0x20029 }, { 0x50B, 2, 0x20030 }
};

/* the product codes the GUI tells apart; the rest are shown as this one */
const int kProductCodeCount = 7;
const int kProductCodeOther = 3;

/* how long a call that changes the service's state waits for its answer (ms) */
const int kChangeTimeout = 30000;
const int kReleasePdpContextTimeout = 120000;

/* the answers of a call whose result is the service's reply itself */
#define TEL_NO_ANSWERS(answers) static const TelSyncObjectAnswer answers[] = {}

/* the answers of a call that the service finishes with a pair of events */
#define TEL_CALL_ANSWERS(answers, finished, failed) \
	static const TelSyncObjectAnswer answers[] = { \
		{ TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR, TelSyncObjectAnswer::RESULT_EVENT_ARG }, \
		{ (finished), 0 }, \
		{ (failed), TelSyncObjectAnswer::RESULT_EVENT_ARG } \
	}

#define TEL_ANSWER_COUNT(answers) (sizeof(answers) / sizeof((answers)[0]))

/* the answers of the network registration, APN and SIM lock calls; the calls of each group
   that read their result straight from the service pass them without a count */
TEL_CALL_ANSWERS(s_netRegisterAnswers, TEL_SHELL_SERVICE_EVENT_NET_REGISTER_FINISHED,
		 TEL_SHELL_SERVICE_EVENT_NET_REGISTER_FAILED);
TEL_CALL_ANSWERS(s_apnInfoAnswers, TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED,
		 TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED);
TEL_CALL_ANSWERS(s_simLockAnswers, TEL_SHELL_SERVICE_EVENT_DEACTIVATE_SIM_LOCK_FINISHED,
		 TEL_SHELL_SERVICE_EVENT_DEACTIVATE_SIM_LOCK_FAILED);

} /* namespace */

/* an SMS event: the id of the message it is about */
class TelSmsMessageIdEvent : public TelEventInfo {
public:
	TelSmsMessageIdEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(2);
	}
	TelSmsMessageIdEvent(const TelSmsMessageIdEvent &src)
		: TelEventInfo(src), m_messageId(src.m_messageId)
	{
		SetCategory(2);
	}
	virtual ~TelSmsMessageIdEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			new (telGetAllocator()) TelSmsMessageIdEvent(*this));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_messageId.IsValid(); }
	virtual void SetEventData(const TelSmsMessageId &messageId) { m_messageId = messageId; }
	virtual void GetEventData(TelSmsMessageId *outId) const { *outId = m_messageId; }
	virtual const TelSmsMessageId &GetEventData() const { return m_messageId; }

private:
	TelSmsMessageId m_messageId;
};

/* 0x81038CF0 */
TelShellServiceClientWrapper::TelShellServiceClientWrapper(TelSyncObjectInterface *syncObject)
	: TelObservableImpl<TelObservableInterface>("SceTelShellServiceClientWrapper"),
	  m_syncObject(syncObject)
{
}

/* 0x81038E72 */
TelephonyResult TelShellServiceClientWrapper::EnableWwan(bool enable)
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_ENABLE_WWAN_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_ENABLE_WWAN_FAILED);
	TelephonyResult ret;

	int err = sceTelephonyInternalEnableWwan(enable);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("EnableWwan 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x81038EDE */
TelephonyResult TelShellServiceClientWrapper::IsEnableWwan(bool *enabled)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalIsEnableWwan(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK)
			*enabled = value != 0;
	}
	return ret;
}

/* 0x81038F62 */
TelephonyResult TelShellServiceClientWrapper::VerifyPin(const TelPinCode &pin)
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_VERIFY_PIN_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_VERIFY_PIN_FAILED);
	TelephonyResult ret;

	if (!pin.IsValid()) {
		ret.SetCode(SCE_TELEPHONY_INTERNAL_ERROR_INVALID_PIN);
		return ret;
	}

	char code[SCE_TELEPHONY_INTERNAL_PIN_SIZE];
	sce_paf_memset(code, 0, sizeof(code));
	sce_paf_strncpy(code, pin.GetCode().c_str(), sizeof(code));
	int err = sceTelephonyInternalVerifyPin(code);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("VerifyPin 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x8103900E */
TelephonyResult TelShellServiceClientWrapper::UnblockPin(const TelPukCode &puk,
							 const TelPinCode &newPin)
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_UNBLOCK_PIN_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_UNBLOCK_PIN_FAILED);
	TelephonyResult ret;

	if (!puk.IsValid()) {
		ret.SetCode(SCE_TELEPHONY_INTERNAL_ERROR_INVALID_PUK);
		return ret;
	}
	if (!newPin.IsValid()) {
		ret.SetCode(SCE_TELEPHONY_INTERNAL_ERROR_INVALID_PIN);
		return ret;
	}

	char pukCode[SCE_TELEPHONY_INTERNAL_PIN_SIZE];
	char pinCode[SCE_TELEPHONY_INTERNAL_PIN_SIZE];
	sce_paf_memset(pukCode, 0, sizeof(pukCode));
	sce_paf_memset(pinCode, 0, sizeof(pinCode));
	sce_paf_strncpy(pukCode, puk.GetCode().c_str(), sizeof(pukCode));
	sce_paf_strncpy(pinCode, newPin.GetCode().c_str(), sizeof(pinCode));
	int err = sceTelephonyInternalUnblockPin(pukCode, pinCode);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("UnblockPin 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x810390FA */
TelephonyResult TelShellServiceClientWrapper::GetPinStatus(int *status)
{
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetPinStatus(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_netRegisterAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			*status = value;
	}
	return ret;
}

/* 0x81039178 */
TelephonyResult TelShellServiceClientWrapper::GetPinRemain(int *remain)
{
	TelephonyResult ret;

	int err = sceTelephonyInternalGetPinRemain(remain);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, s_netRegisterAnswers, 0);
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("GetPinRemain 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x810391E6 */
TelephonyResult TelShellServiceClientWrapper::GetNetRegistrationInfo(TelNetworkInfo *info)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;
	SceTelephonyInternalNetRegistrationInfo registration;

	int err = sceTelephonyInternalGetNetRegistrationInfo(&registration);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK) {
			int state = registration.registrationState;
			info->SetRegistrationState(state);
			info->SetPlmnCodes((SceUInt16)registration.mcc, (SceUInt16)registration.mnc);
			int rssi = registration.signalRssi;
			info->SetSignalRssi(rssi);
		}
	}
	return ret;
}

/* 0x8103929C */
TelephonyResult TelShellServiceClientWrapper::SetApnInfoTemp(const TelOperatorApnInfo &apnInfo)
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED);
	TelephonyResult ret;
	TelOperatorApnRawRecord raw;

	sce_paf_memset(&raw, 0, sizeof(raw));
	apnInfo.PackToRaw(&raw);
	int err = sceTelephonyInternalSetApnInfoTemp(&raw);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("SetApnInfoTemp 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x8103932A */
TelephonyResult TelShellServiceClientWrapper::SetApnInfoWithBillingPlan(
	const TelOperatorApnInfo &apnInfo)
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED);
	TelephonyResult ret;
	TelOperatorApnRawRecord raw;

	sce_paf_memset(&raw, 0, sizeof(raw));
	apnInfo.PackToRaw(&raw);
	int err = sceTelephonyInternalSetApnInfoWithBillingPlan(&raw);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("SetApnInfoWithBillingPlan 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x810393B8 */
TelephonyResult TelShellServiceClientWrapper::SetApnInfoSave(const TelOperatorApnInfo &apnInfo)
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED);
	TelephonyResult ret;
	TelOperatorApnRawRecord raw;

	sce_paf_memset(&raw, 0, sizeof(raw));
	apnInfo.PackToRaw(&raw);
	int err = sceTelephonyInternalSetApnInfoSave(&raw);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("SetApnInfoSave 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x81039446 */
TelephonyResult TelShellServiceClientWrapper::RestoreApnInfo()
{
	TEL_CALL_ANSWERS(answers, TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED,
			 TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED);
	TelephonyResult ret;

	int err = sceTelephonyInternalRestoreApnInfo();
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("RestoreApnInfo 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x810394AE */
TelephonyResult TelShellServiceClientWrapper::GetApnInfoList(TelObjectList<TelOperatorApnInfo> *list)
{
	TelephonyResult ret;
	paf::vector<TelOperatorApnInfo> *entries = list;

	entries->clear();

	int count = 0;
	int err = sceTelephonyInternalGetApnInfoListCount(&count);
	if (err != SCE_OK) {
		ret.SetCode(err);
		return ret;
	}
	ret = m_syncObject->Wait(0, s_apnInfoAnswers, 0);
	if (ret.GetCode() != TEL_OK)
		return ret;

	for (int i = 0; i < count; ++i) {
		TelOperatorApnRawRecord raw;

		err = sceTelephonyInternalGetApnInfoListItem(i, &raw);
		if (err != SCE_OK) {
			ret.SetCode(err);
			break;
		}
		ret = m_syncObject->Wait(0, s_apnInfoAnswers, 0);
		if (ret.GetCode() != TEL_OK)
			break;

		TelOperatorApnInfo apnInfo;
		apnInfo.UnpackFromRaw(&raw);
		static_cast<paf::vector<TelOperatorApnInfo> *>(list)->push_back(apnInfo);
	}
	return ret;
}

/* 0x810395EC */
TelephonyResult TelShellServiceClientWrapper::GetCurrentApnInfo(TelOperatorApnInfo *apnInfo)
{
	TelephonyResult ret;
	TelOperatorApnRawRecord raw;

	int err = sceTelephonyInternalGetCurrentApnInfo(&raw);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_apnInfoAnswers, 0);
		if (ret.GetCode() == TEL_OK) {
			apnInfo->UnpackFromRaw(&raw);

			TelObjectList<TelOperatorApnInfo> list;
			GetApnInfoList(&list);
			paf::vector<TelOperatorApnInfo> &entries = list.GetItems();
			for (SceSize i = 0; i < entries.size(); ++i) {
				if (entries[i] == *apnInfo) {
					*apnInfo = entries[i];
					break;
				}
			}
		}
	}
	return ret;
}

/* 0x81039744 */
TelephonyResult TelShellServiceClientWrapper::IsApnInfoInitialized(bool *initialized)
{
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalIsApnInfoInitialized(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_apnInfoAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			*initialized = value != 0;
	}
	return ret;
}

/* 0x810397C8 */
TelephonyResult TelShellServiceClientWrapper::GetProductCode(int *productCode)
{
	TelephonyResult ret;

	int err = sceTelephonyInternalGetProductCode(productCode);
	if (err != SCE_OK)
		ret.SetCode(err);
	ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
	if (ret.GetCode() == TEL_OK) {
		int code = *productCode;
		if (code < 0)
			code = 0;
		*productCode = code % 100;
		if (*productCode >= kProductCodeCount)
			*productCode = kProductCodeOther;
	}
	return ret;
}

/* 0x81039868 */
TelephonyResult TelShellServiceClientWrapper::GetOperatorProfileList(
	int productCode, TelObjectList<TelOperatorProfile> *list)
{
	TelephonyResult ret;
	paf::vector<TelOperatorProfile> *entries = list;
	int count = 0;

	entries->clear();

	int err = sceTelephonyInternalGetOperatorProfileCount(productCode, &count);
	if (err != SCE_OK) {
		ret.SetCode(err);
		return ret;
	}
	ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
	if (ret.GetCode() != TEL_OK)
		return ret;

	for (int i = 0; i < count; ++i) {
		TelOperatorProfileRawRecord raw;
		sce_paf_memset(&raw, 0, sizeof(raw));
		TelOperatorProfile profile;

		err = sceTelephonyInternalGetOperatorProfile(i, &raw);
		if (err != SCE_OK) {
			ret.SetCode(err);
			break;
		}
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() != TEL_OK)
			break;

		profile.UnpackFromRaw(&raw);
		static_cast<paf::vector<TelOperatorProfile> *>(list)->push_back(profile);
	}
	return ret;
}

/* 0x810399C8 */
TelephonyResult TelShellServiceClientWrapper::GetFlightMode(int *flightMode)
{
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetFlightMode(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			*flightMode = value;
	}
	return ret;
}

/* 0x81039A46 */
TelephonyResult TelShellServiceClientWrapper::GetGeneralLogicStatus(int *status)
{
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetGeneralLogicStatus(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			*status = value;
	}
	return ret;
}

/* 0x81039AC4: an error of the call itself leaves the result alone */
TelephonyResult TelShellServiceClientWrapper::CheckSimCondition(int *condition)
{
	TelephonyResult ret;
	int value = 0;

	if (sceTelephonyInternalCheckSimCondition(&value) == SCE_OK) {
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			*condition = value;
	}
	return ret;
}

/* 0x81039B38 */
TelephonyResult TelShellServiceClientWrapper::GetImei(paf::string *imei)
{
	TelephonyResult ret;
	char value[SCE_TELEPHONY_INTERNAL_IMEI_SIZE];

	sce_paf_memset(value, 0, sizeof(value));
	int err = sceTelephonyInternalGetImei(value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			imei->append(value, sizeof(value) - 1);
	}
	return ret;
}

/* 0x81039C06 */
TelephonyResult TelShellServiceClientWrapper::GetIccid(paf::string *iccid)
{
	TelephonyResult ret;
	char value[SCE_TELEPHONY_INTERNAL_ICCID_SIZE];

	sce_paf_memset(value, 0, sizeof(value));
	int err = sceTelephonyInternalGetIccid(value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			iccid->append(value, sizeof(value) - 1);
	}
	return ret;
}

/* 0x81039CD2 */
TelephonyResult TelShellServiceClientWrapper::GetPhoneNumber(TelPhoneNumber *phoneNumber)
{
	TelephonyResult ret;
	char value[SCE_TELEPHONY_INTERNAL_PHONE_NUMBER_SIZE];

	sce_paf_memset(value, 0, sizeof(value));
	int err = sceTelephonyInternalGetPhoneNumber(value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
		if (ret.GetCode() == TEL_OK)
			phoneNumber->SetDigits(value);
	}
	return ret;
}

/* 0x81039D5C */
TelephonyResult TelShellServiceClientWrapper::GetConditionError(TelephonyResult *error)
{
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetConditionError(&value);
	if (err != SCE_OK)
		ret.SetCode(err);
	ret = m_syncObject->Wait(0, s_simLockAnswers, 0);
	if (ret.GetCode() == TEL_OK)
		error->SetCode(value);
	return ret;
}

/* 0x81039DDC */
TelephonyResult TelShellServiceClientWrapper::SetRegistrationAppNetMode(bool enable)
{
	TelephonyResult ret;

	int err = sceTelephonyInternalSetRegistrationAppNetMode(enable);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, s_simLockAnswers, 0);
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("SetRegistrationAppNetMode 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x81039E48 */
TelephonyResult TelShellServiceClientWrapper::GetControlKeyState(int *state)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetControlKeyState(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK)
			*state = value;
	}
	return ret;
}

/* 0x81039EC8 */
TelephonyResult TelShellServiceClientWrapper::GetBillingPlan(int *billingPlan)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetBillingPlan(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK)
			*billingPlan = value;
	}
	return ret;
}

/* 0x81039F46 */
TelephonyResult TelShellServiceClientWrapper::SetBillingPlan(const int &billingPlan)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;

	int err = sceTelephonyInternalSetBillingPlan(billingPlan);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("SetBillingPlan 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x81039FB2 */
TelephonyResult TelShellServiceClientWrapper::GetCurrentSignalLevel(int *level)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetCurrentSignalLevel(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK)
			*level = value;
	}
	return ret;
}

/* 0x8103A030 */
TelephonyResult TelShellServiceClientWrapper::SetDebugForceFlag(int flag)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;

	int err = sceTelephonyInternalSetDebugForceFlag(flag);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(kChangeTimeout, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("SetDebugForceFlag 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x8103A09C */
TelephonyResult TelShellServiceClientWrapper::GetDebugForceFlag(int *flag)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;
	int value = 0;

	int err = sceTelephonyInternalGetDebugForceFlag(&value);
	if (err != SCE_OK) {
		ret.SetCode(err);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK)
			*flag = value;
	}
	return ret;
}

/* 0x8103A11A: a context already being released, or none at all, is no error; only the
   first is waited for */
TelephonyResult TelShellServiceClientWrapper::ReleasePdpContext()
{
	static const TelSyncObjectAnswer answers[] = {
		{ TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR, TelSyncObjectAnswer::RESULT_EVENT_ARG },
		{ TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_FINISHED, 0 },
		{ TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_FAILED,
		  TelSyncObjectAnswer::RESULT_EVENT_ARG },
		{ TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_ENDED, 0 }
	};
	TelephonyResult ret;

	int err = sceTelephonyInternalReleasePdpContext();
	if (err == SCE_TELEPHONY_INTERNAL_ERROR_PDP_RELEASE_BUSY) {
		ret.SetCode(TEL_OK);
	} else if (err == SCE_TELEPHONY_INTERNAL_ERROR_PDP_RELEASE_STATE) {
		ret.SetCode(TEL_OK);
		return ret;
	} else if (err < 0) {
		ret.SetCode(err);
		return ret;
	}
	ret = m_syncObject->Wait(kReleasePdpContextTimeout, answers, TEL_ANSWER_COUNT(answers));
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("ReleasePdpContext 0x%x\n", ret.GetCode());
	return ret;
}

/* 0x8103A1B2 */
TelephonyResult TelShellServiceClientWrapper::CheckImsiForOperatorCode(int operatorCode,
								       bool *matched)
{
	TEL_NO_ANSWERS(answers);
	TelephonyResult ret;

	int result = sceTelephonyInternalCheckImsiForOperatorCode(&operatorCode);
	if (result < 0) {
		*matched = false;
		ret.SetCode(result);
	} else {
		ret = m_syncObject->Wait(0, answers, TEL_ANSWER_COUNT(answers));
		if (ret.GetCode() == TEL_OK)
			*matched = result != 0;
	}
	return ret;
}

/* 0x8103A23C */
void TelShellServiceClientWrapper::NotifyLogicEvent(const TelEventInfo &logicEvent,
						    const SceUInt64 *messageId)
{
	for (SceUInt32 i = 0;
	     i < sizeof(s_logicEventMappings) / sizeof(s_logicEventMappings[0]); ++i) {
		if (s_logicEventMappings[i].m_logicEventId != logicEvent.GetEventId())
			continue;

		if (s_logicEventMappings[i].m_category == 2) {
			TelSmsMessageId id(*messageId);
			TelSmsMessageIdEvent event(s_logicEventMappings[i].m_eventId,
						   logicEvent.GetEventArg(), logicEvent.GetEventResult());
			event.SetEventData(id);
			NotifyObservers(event);
			m_syncObject->OnEvent(event);
		} else {
			TelEventInfo event(s_logicEventMappings[i].m_eventId, logicEvent.GetEventArg(),
					   logicEvent.GetEventResult());
			NotifyObservers(event);
			m_syncObject->OnEvent(event);
		}
		return;
	}
}

/* 0x8103A35E */
void TelShellServiceClientWrapper::OnGeneralLogicEvent(
	const SceTelephonyInternalGeneralLogicEvent *logicEvent, void *arg)
{
	TelShellServiceClientWrapper *wrapper = static_cast<TelShellServiceClientWrapper *>(arg);

	if (wrapper != NULL && logicEvent != NULL) {
		TelEventInfo event(static_cast<TelCommonEventId>(logicEvent->eventId), logicEvent->eventArg,
			logicEvent->eventResult);
		wrapper->NotifyLogicEvent(event, NULL);
	}
}

/* 0x8103A3A4 */
void TelShellServiceClientWrapper::OnSmsLogicEvent(
	const SceTelephonyInternalSmsLogicEvent *logicEvent, void *arg)
{
	TelShellServiceClientWrapper *wrapper = static_cast<TelShellServiceClientWrapper *>(arg);

	if (wrapper != NULL && logicEvent != NULL) {
		TelEventInfo event(static_cast<TelCommonEventId>(logicEvent->eventId), logicEvent->eventArg,
			logicEvent->eventResult);
		wrapper->NotifyLogicEvent(event, &logicEvent->messageId);
	}
}

/* 0x8103A3EE */
TelShellServiceClientWrapper::~TelShellServiceClientWrapper()
{
	if (m_syncObject != NULL)
		delete m_syncObject;
	m_syncObject = NULL;
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
