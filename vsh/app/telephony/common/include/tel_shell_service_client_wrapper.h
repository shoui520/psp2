/*
 * tel_shell_service_client_wrapper.h: the telephony service as SceTelReg and
 * tel_initial_check_plugin call it, through the shell service's telephony client.
 * Calls that complete asynchronously wait on the sync object; the service's logic
 * events reach the observers and the sync object as telephony events.
 */
#ifndef TEL_SHELL_SERVICE_CLIENT_WRAPPER_H
#define TEL_SHELL_SERVICE_CLIENT_WRAPPER_H

#include "tel_common.h"
#include "tel_observable_impl.h"
#include "tel_sync_object.h"
#include "telephony_internal.h"

namespace telephony {
namespace gui {
namespace common {

/* the events that answer the wrapper's calls */
enum TelShellServiceEvent {
	TEL_SHELL_SERVICE_EVENT_ENABLE_WWAN_FINISHED = 0x20001,
	TEL_SHELL_SERVICE_EVENT_ENABLE_WWAN_FAILED = 0x20002,
	TEL_SHELL_SERVICE_EVENT_VERIFY_PIN_FINISHED = 0x20003,
	TEL_SHELL_SERVICE_EVENT_VERIFY_PIN_FAILED = 0x20004,
	TEL_SHELL_SERVICE_EVENT_UNBLOCK_PIN_FINISHED = 0x20005,
	TEL_SHELL_SERVICE_EVENT_UNBLOCK_PIN_FAILED = 0x20006,
	TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED = 0x20012,
	TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED = 0x20013,
	TEL_SHELL_SERVICE_EVENT_NET_REGISTER_FINISHED = 0x2001C,
	TEL_SHELL_SERVICE_EVENT_NET_REGISTER_FAILED = 0x2001D,
	/* the general logic's condition error (its event 1070): a call that waits ends with
	   the event's argument */
	TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR = 0x20019,
	TEL_SHELL_SERVICE_EVENT_DEACTIVATE_SIM_LOCK_FINISHED = 0x20020,
	TEL_SHELL_SERVICE_EVENT_DEACTIVATE_SIM_LOCK_FAILED = 0x20021,
	TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_FINISHED = 0x2002B,
	TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_FAILED = 0x2002C,
	/* the release ends without an error of its own */
	TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_ENDED = 0x2002D,
	/* an SMS arrived (the logic's event 0x50B) */
	TEL_SHELL_SERVICE_EVENT_SMS_RECEIVED = 0x20030
};

class TelShellServiceClientWrapper : public TelObservableImpl<TelObservableInterface> {
public:
	/* the wrapper owns the sync object */
	explicit TelShellServiceClientWrapper(TelSyncObjectInterface *syncObject);
	virtual ~TelShellServiceClientWrapper();

	TelephonyResult EnableWwan(bool enable);
	TelephonyResult IsEnableWwan(bool *enabled);
	TelephonyResult VerifyPin(const TelPinCode &pin);
	TelephonyResult UnblockPin(const TelPukCode &puk, const TelPinCode &newPin);
	TelephonyResult GetPinStatus(int *status);
	TelephonyResult GetPinRemain(int *remain);
	TelephonyResult GetNetRegistrationInfo(TelNetworkInfo *info);
	TelephonyResult SetApnInfoTemp(const TelOperatorApnInfo &apnInfo);
	TelephonyResult SetApnInfoSave(const TelOperatorApnInfo &apnInfo);
	TelephonyResult SetApnInfoWithBillingPlan(const TelOperatorApnInfo &apnInfo);
	TelephonyResult RestoreApnInfo();
	TelephonyResult GetApnInfoList(TelObjectList<TelOperatorApnInfo> *list);
	/* the current APN, with the rest of its entry in the APN list */
	TelephonyResult GetCurrentApnInfo(TelOperatorApnInfo *apnInfo);
	TelephonyResult IsApnInfoInitialized(bool *initialized);
	TelephonyResult GetProductCode(int *productCode);
	TelephonyResult GetOperatorProfileList(int productCode,
					       TelObjectList<TelOperatorProfile> *list);
	TelephonyResult GetFlightMode(int *flightMode);
	TelephonyResult GetGeneralLogicStatus(int *status);
	TelephonyResult CheckSimCondition(int *condition);
	TelephonyResult GetImei(paf::string *imei);
	TelephonyResult GetIccid(paf::string *iccid);
	TelephonyResult GetPhoneNumber(TelPhoneNumber *phoneNumber);
	TelephonyResult GetConditionError(TelephonyResult *error);
	TelephonyResult SetRegistrationAppNetMode(bool enable);
	TelephonyResult GetControlKeyState(int *state);
	TelephonyResult GetBillingPlan(int *billingPlan);
	TelephonyResult SetBillingPlan(const int &billingPlan);
	TelephonyResult GetCurrentSignalLevel(int *level);
	TelephonyResult SetDebugForceFlag(int flag);
	TelephonyResult GetDebugForceFlag(int *flag);
	TelephonyResult ReleasePdpContext();
	TelephonyResult CheckImsiForOperatorCode(int operatorCode, bool *matched);

	/* wakes a caller waiting for the shell service's answer */
	TelephonyResult Abort();

	/* the sceTelephonyInternal callbacks; arg is the wrapper */
	static void OnGeneralLogicEvent(const SceTelephonyInternalGeneralLogicEvent *logicEvent,
					void *arg);
	static void OnSmsLogicEvent(const SceTelephonyInternalSmsLogicEvent *logicEvent, void *arg);

private:
	void NotifyLogicEvent(const TelEventInfo &logicEvent, const SceUInt64 *messageId);

	TelSyncObjectInterface *m_syncObject;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_SHELL_SERVICE_CLIENT_WRAPPER_H */
