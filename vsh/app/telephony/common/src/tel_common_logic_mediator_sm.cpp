/*
 * tel_common_logic_mediator_sm.cpp: TelCommonLogicStateMachineSm, the SMC state
 * machine of the common-logic mediator: 22 states (ids in name order) that run the
 * mobile-environment, billing-plan and network-registration checks through
 * TelCommonLogicAction (3.650.011-CEX: 0x81033B8C..0x81034ECF).
 */
#include <stddef.h>
#include <scetypes.h>
#include "tel_common_logic_mediator_sm.h"

/* test switches the billing-plan check reads before it starts: bit 1 fails it as out of
   service, bit 2 as having no usable profile */
int g_telBillingPlanCheckDebugFlags;

namespace telephony {
namespace gui {
namespace common {

namespace {

/* the telephony condition errors the general status recheck reports */
enum {
	TEL_COND_ERR_SIM_DISABLED = -2146424654,	/* 0x801028B2 */
	TEL_COND_ERR_SIM_BLOCKED = -2146424653,		/* 0x801028B3 */
	TEL_COND_ERR_SIM_UNUSABLE = -2146424651		/* 0x801028B5 */
};

/* why a check ended: the argument of the event Idle sends when it finishes */
enum {
	TEL_COMMON_LOGIC_RESULT_ERROR = -1,
	TEL_COMMON_LOGIC_RESULT_ABORTED = 1,
	TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE = 2,
	TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN = 4,
	TEL_COMMON_LOGIC_RESULT_FLIGHT_MODE = 5,
	TEL_COMMON_LOGIC_RESULT_WWAN_DISABLED = 6,
	TEL_COMMON_LOGIC_RESULT_SIM_DISABLED = 7,
	TEL_COMMON_LOGIC_RESULT_PIN_REQUIRED = 8,
	TEL_COMMON_LOGIC_RESULT_PUK_REQUIRED = 9,
	TEL_COMMON_LOGIC_RESULT_PERMANENTLY_BLOCKED = 10,
	TEL_COMMON_LOGIC_RESULT_SIM_BLOCKED = 11,
	TEL_COMMON_LOGIC_RESULT_UNSUPPORTED_SIM = 12,
	TEL_COMMON_LOGIC_RESULT_SIM_CONDITION_DISABLED = 13,
	TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT = 14
};

/* the billing-plan check's debug switches */
enum {
	BILLING_PLAN_CHECK_DEBUG_OUT_OF_SERVICE = 1,
	BILLING_PLAN_CHECK_DEBUG_NO_BILLING_PLAN = 2
};

} /* namespace */

/* a transition a state does not take does nothing */
void TelCommonLogicStateMachineState::Abort(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::AntennaLevelInService(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::AntennaLevelOutOfService(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::CheckBillingPlanFinished(TelCommonLogicStateMachineContext &context, const int &plan)
{
	(void)plan;
	Default(context);
}
void TelCommonLogicStateMachineState::ErrorOccurred(TelCommonLogicStateMachineContext &context, const int err)
{
	(void)err;
	Default(context);
}
void TelCommonLogicStateMachineState::Finish(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::FlightModeDisabled(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::FlightModeEnabled(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::GeneralStatusError(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::GeneralStatusError(TelCommonLogicStateMachineContext &context, const int err)
{
	(void)err;
	Default(context);
}
void TelCommonLogicStateMachineState::GeneralStatusNG(TelCommonLogicStateMachineContext &context, const int &reason)
{
	(void)reason;
	Default(context);
}
void TelCommonLogicStateMachineState::GeneralStatusOK(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::GetApnInfoListFinished(TelCommonLogicStateMachineContext &context,
							     const TelApnInfoListItems &items, const TelephonyOperator current)
{
	(void)items;
	(void)current;
	Default(context);
}
void TelCommonLogicStateMachineState::GetProfilesFinished(TelCommonLogicStateMachineContext &context,
							  const TelOperatorProfiles &profiles)
{
	(void)profiles;
	Default(context);
}
void TelCommonLogicStateMachineState::INetConnectFailed(TelCommonLogicStateMachineContext &context, const int errorId)
{
	(void)errorId;
	Default(context);
}
void TelCommonLogicStateMachineState::INetConnectSucceeded(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::InetDidDisconnect(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::NetRegistrationTimeout(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::NetworkRegisterd(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::PinStatusAuthorized(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::PinStatusNotRequired(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::PinStatusPermanentryBlocked(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::PinStatusPinRequired(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::PinStatusPukRequired(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::PowerTickTimerTimeout(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::RegistratoinInfoUpdated(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::RunBillingPlanCheck(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::RunMobileEnvCheck(TelCommonLogicStateMachineContext &context, const int arg)
{
	(void)arg;
	Default(context);
}
void TelCommonLogicStateMachineState::RunNetworkRegistrationCheck(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::SetBillingPlanFinished(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::SimBlockedNormalOperation(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::SimDisabled(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::SimEnabled(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::SimPermintNormalOperation(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::StateThrough(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::SupportedSim(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::UnsupportedSim(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::WwanDisabled(TelCommonLogicStateMachineContext &context) { Default(context); }
void TelCommonLogicStateMachineState::WwanEnabled(TelCommonLogicStateMachineContext &context) { Default(context); }

void TelCommonLogicStateMachineState::Default(TelCommonLogicStateMachineContext &context)
{
	(void)context;
}

namespace TelCommonLogicStateMachineSm {

/* the billing-plan states keep the inet connection's power tick alive */
class BillingPlanCheckDefaultState : public DefaultState {
public:
	BillingPlanCheckDefaultState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void PowerTickTimerTimeout(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckAntennaLvCheckState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckAntennaLvCheckState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void AntennaLevelInService(TelCommonLogicStateMachineContext &context);
	virtual void AntennaLevelOutOfService(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckBillingState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckBillingState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void CheckBillingPlanFinished(TelCommonLogicStateMachineContext &context, const int &plan);
	virtual void GetProfilesFinished(TelCommonLogicStateMachineContext &context,
					 const TelOperatorProfiles &profiles);
};

class BillingPlanCheckEntryState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckEntryState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void StateThrough(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckFinalIFDOwnState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckFinalIFDOwnState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void InetDidDisconnect(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckIFDown2State : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckIFDown2State(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void InetDidDisconnect(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckIFDownState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckIFDownState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void InetDidDisconnect(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckIFUpState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckIFUpState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void INetConnectFailed(TelCommonLogicStateMachineContext &context, const int errorId);
	virtual void INetConnectSucceeded(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckOKState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckOKState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context);
	virtual void GetApnInfoListFinished(TelCommonLogicStateMachineContext &context,
					    const TelApnInfoListItems &items, const TelephonyOperator current);
	virtual void InetDidDisconnect(TelCommonLogicStateMachineContext &context);
	virtual void SetBillingPlanFinished(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckRestoreState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckRestoreState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckRetryCheckState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckRetryCheckState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void StateThrough(TelCommonLogicStateMachineContext &context);
};

class BillingPlanCheckSetSpecialApnState : public BillingPlanCheckDefaultState {
public:
	__attribute__((noinline)) BillingPlanCheckSetSpecialApnState(const char *name, int stateId)
		: BillingPlanCheckDefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context);
};

class MobileEnvCheckEntryState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnvCheckEntryState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void StateThrough(TelCommonLogicStateMachineContext &context);
};

class MobileEnvCheckFlightModeState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnvCheckFlightModeState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void FlightModeDisabled(TelCommonLogicStateMachineContext &context);
	virtual void FlightModeEnabled(TelCommonLogicStateMachineContext &context);
};

class MobileEnvCheckPinStatusState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnvCheckPinStatusState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusAuthorized(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusNotRequired(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusPermanentryBlocked(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusPinRequired(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusPukRequired(TelCommonLogicStateMachineContext &context);
};

class MobileEnvCheckSimConditionState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnvCheckSimConditionState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void SimDisabled(TelCommonLogicStateMachineContext &context);
	virtual void SimEnabled(TelCommonLogicStateMachineContext &context);
};

class MobileEnvCheckSimIsValidState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnvCheckSimIsValidState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void SimBlockedNormalOperation(TelCommonLogicStateMachineContext &context);
	virtual void SimPermintNormalOperation(TelCommonLogicStateMachineContext &context);
};

class MobileEnvCheckWWANState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnvCheckWWANState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void WwanDisabled(TelCommonLogicStateMachineContext &context);
	virtual void WwanEnabled(TelCommonLogicStateMachineContext &context);
};

class MobileEnveCheckGeneralStatusState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnveCheckGeneralStatusState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void GeneralStatusNG(TelCommonLogicStateMachineContext &context, const int &reason);
	virtual void GeneralStatusOK(TelCommonLogicStateMachineContext &context);
};

class MobileEnveCheckSupportedSimState : public DefaultState {
public:
	__attribute__((noinline)) MobileEnveCheckSupportedSimState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void SupportedSim(TelCommonLogicStateMachineContext &context);
	virtual void UnsupportedSim(TelCommonLogicStateMachineContext &context);
};

class NetworkRegistrationEntryState : public DefaultState {
public:
	__attribute__((noinline)) NetworkRegistrationEntryState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context);
	virtual void Exit(TelCommonLogicStateMachineContext &context);
	virtual void NetRegistrationTimeout(TelCommonLogicStateMachineContext &context);
	virtual void NetworkRegisterd(TelCommonLogicStateMachineContext &context);
	virtual void RegistratoinInfoUpdated(TelCommonLogicStateMachineContext &context);
};

extern BillingPlanCheckAntennaLvCheckState BillingPlanCheck_AntennaLvCheck;
extern BillingPlanCheckBillingState BillingPlanCheck_Billing;
extern BillingPlanCheckDefaultState BillingPlanCheck_Default;
extern BillingPlanCheckEntryState BillingPlanCheck_Entry;
extern BillingPlanCheckFinalIFDOwnState BillingPlanCheck_FinalIFDOwn;
extern BillingPlanCheckIFDown2State BillingPlanCheck_IFDown2;
extern BillingPlanCheckIFDownState BillingPlanCheck_IFDown;
extern BillingPlanCheckIFUpState BillingPlanCheck_IFUp;
extern BillingPlanCheckOKState BillingPlanCheck_OK;
extern BillingPlanCheckRestoreState BillingPlanCheck_Restore;
extern BillingPlanCheckRetryCheckState BillingPlanCheck_RetryCheck;
extern BillingPlanCheckSetSpecialApnState BillingPlanCheck_SetSpecialApn;
extern MobileEnvCheckEntryState MobileEnvCheck_Entry;
extern MobileEnvCheckFlightModeState MobileEnvCheck_FlightMode;
extern MobileEnvCheckPinStatusState MobileEnvCheck_PinStatus;
extern MobileEnvCheckSimConditionState MobileEnvCheck_SimCondition;
extern MobileEnvCheckSimIsValidState MobileEnvCheck_SimIsValid;
extern MobileEnvCheckWWANState MobileEnvCheck_WWAN;
extern MobileEnveCheckGeneralStatusState MobileEnveCheck_GeneralStatus;
extern MobileEnveCheckSupportedSimState MobileEnveCheck_SupportedSim;
extern NetworkRegistrationEntryState NetworkRegistration_Entry;

/* 0x81033D3E */
void DefaultState::GeneralStatusError(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetGeneralStatus();
}

/* 0x81033D48 */
void DefaultState::ErrorOccurred(TelCommonLogicStateMachineContext &context, const int err)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_ERROR);
	owner.SetPendingResult(err);
	context.popState();
	context.Finish();
}

/* 0x81033DA6 */
void DefaultState::GeneralStatusError(TelCommonLogicStateMachineContext &context, const int err)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_ERROR);
	owner.SetPendingResult(err);
	context.popState();
	context.Finish();
}

/* 0x81033E04 */
void DefaultState::Abort(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_ABORTED);
	context.popState();
	context.Finish();
}

/* 0x81033E5C */
void BillingPlanCheckDefaultState::PowerTickTimerTimeout(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().StartNetConnectionTimer();
}

/* 0x81033E66 */
void BillingPlanCheckEntryState::Entry(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.StartNetConnectionTimer();
	owner.NotifyStateThrough();
}

/* 0x81033E78 */
void BillingPlanCheckEntryState::StateThrough(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	if (g_telBillingPlanCheckDebugFlags & BILLING_PLAN_CHECK_DEBUG_NO_BILLING_PLAN) {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN);
		context.popState();
		context.Finish();
	} else if (g_telBillingPlanCheckDebugFlags & BILLING_PLAN_CHECK_DEBUG_OUT_OF_SERVICE) {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE);
		context.popState();
		context.Finish();
	} else {
		context.getState().Exit(context);
		context.setState(BillingPlanCheck_AntennaLvCheck);
		context.getState().Entry(context);
	}
}

/* 0x81033F52 */
void BillingPlanCheckFinalIFDOwnState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().InetDisconnect();
}

/* 0x81033F5C */
void BillingPlanCheckFinalIFDOwnState::InetDidDisconnect(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.Finish();
}

/* 0x81033FAA */
void BillingPlanCheckIFDown2State::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().InetDisconnect();
}

/* 0x81033FB4 */
void BillingPlanCheckIFDown2State::InetDidDisconnect(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_RetryCheck);
	context.getState().Entry(context);
}

/* 0x81033FD4 */
void BillingPlanCheckIFDownState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().InetDisconnect();
}

/* 0x81033FDE */
void BillingPlanCheckIFDownState::InetDidDisconnect(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_SetSpecialApn);
	context.getState().Entry(context);
}

/* 0x81033FFE */
void BillingPlanCheckIFUpState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().InetConnect();
}

/* 0x81034008 */
void BillingPlanCheckIFUpState::INetConnectFailed(TelCommonLogicStateMachineContext &context, const int errorId)
{
	(void)errorId;
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_Restore);
	context.getState().Entry(context);
}

/* 0x81034028 */
void BillingPlanCheckIFUpState::INetConnectSucceeded(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_OK);
	context.getState().Entry(context);
}

/* 0x81034048 */
void BillingPlanCheckOKState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().InetDisconnect();
}

/* 0x81034052 */
void BillingPlanCheckOKState::ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_FinalIFDOwn);
	context.getState().Entry(context);
}

/* 0x81034072 */
void BillingPlanCheckOKState::GetApnInfoListFinished(TelCommonLogicStateMachineContext &context,
						     const TelApnInfoListItems &items, const TelephonyOperator current)
{
	TelCommonLogicAction &owner = context.getOwner();

	(void)current;
	const paf::vector<TelOperatorApnInfo> *apnInfos = &items;

	if (apnInfos->size() != 0) {
		const paf::vector<TelOperatorApnInfo> *candidates = &items;

		owner.SetApnInfoWithBillingPlan(candidates->at(0));
	} else {
		context.getState().Exit(context);
		context.popState();
		context.Finish();
	}
}

/* 0x810340E0 */
void BillingPlanCheckOKState::InetDidDisconnect(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.SetBillingPlan(owner.GetCurrentProfile().GetNetworkSetting().GetBillingPlan());
}

/* 0x8103410A */
void BillingPlanCheckOKState::SetBillingPlanFinished(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.GetApnInfoList(owner.GetCurrentProfile().GetNetworkSetting().GetBillingPlan());
}

/* 0x81034134 */
void BillingPlanCheckRestoreState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().RestoreApnInfo();
}

/* 0x8103413E */
void BillingPlanCheckRestoreState::ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_IFDown2);
	context.getState().Entry(context);
}

/* 0x8103415E */
void BillingPlanCheckRetryCheckState::Entry(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.NextProfile();
	owner.NotifyStateThrough();
}

/* 0x8103416E */
void BillingPlanCheckRetryCheckState::StateThrough(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	if (owner.HasProfile()) {
		context.getState().Exit(context);
		context.setState(BillingPlanCheck_SetSpecialApn);
		context.getState().Entry(context);
	} else {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN);
		context.popState();
		context.Finish();
	}
}

/* 0x810341F0 */
void BillingPlanCheckSetSpecialApnState::Entry(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.SetApnInfoSave(TelOperatorApnInfo(owner.GetCurrentProfile().GetNetworkSetting().GetApn()));
}

/* 0x81034248 */
void BillingPlanCheckSetSpecialApnState::ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_IFUp);
	context.getState().Entry(context);
}

/* 0x81034268 */
void IdleState::Abort(TelCommonLogicStateMachineContext &context)
{
	(void)context;
}

/* 0x8103426A */
void IdleState::ErrorOccurred(TelCommonLogicStateMachineContext &context, const int err)
{
	(void)context;
	(void)err;
}

/* 0x8103426C */
void IdleState::Finish(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.NotifyPendingEvent();
	owner.ResetPendingEvent();
}

/* 0x8103427E */
void IdleState::GeneralStatusError(TelCommonLogicStateMachineContext &context, const int err)
{
	(void)context;
	(void)err;
}

/* 0x81034280 */
void IdleState::RunBillingPlanCheck(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();
	TelCommonLogicStateMachineState &endState = context.getState();

	context.clearState();
	owner.ResetProfileIndex();
	owner.SetPendingEventId(TEL_COMMON_LOGIC_EVENT_RUN_BILLING_PLAN_CHECK_FINISHED);
	context.setState(endState);
	context.pushState(BillingPlanCheck_Entry);
	context.getState().Entry(context);
}

/* 0x810342B6 */
void IdleState::RunMobileEnvCheck(TelCommonLogicStateMachineContext &context, const int arg)
{
	TelCommonLogicAction &owner = context.getOwner();
	TelCommonLogicStateMachineState &endState = context.getState();

	context.clearState();
	owner.SetPendingEventId(TEL_COMMON_LOGIC_EVENT_RUN_MOBILE_ENV_CHECK_FINISHED);
	owner.SetPendingCategory(arg);
	context.setState(endState);
	context.pushState(MobileEnvCheck_Entry);
	context.getState().Entry(context);
}

/* 0x810342EA */
void IdleState::RunNetworkRegistrationCheck(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();
	TelCommonLogicStateMachineState &endState = context.getState();

	context.clearState();
	owner.SetPendingEventId(TEL_COMMON_LOGIC_EVENT_RUN_NETWORK_REGISTRATION_CHECK_FINISHED);
	context.setState(endState);
	context.pushState(NetworkRegistration_Entry);
	context.getState().Entry(context);
}

/* 0x8103431C */
void MobileEnvCheckEntryState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().NotifyStateThrough();
}

/* 0x81034326 */
void MobileEnvCheckEntryState::StateThrough(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnveCheck_GeneralStatus);
	context.getState().Entry(context);
}

/* 0x81034346 */
void MobileEnvCheckFlightModeState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetFlightMode();
}

/* 0x81034350 */
void MobileEnvCheckFlightModeState::FlightModeDisabled(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnvCheck_WWAN);
	context.getState().Entry(context);
}

/* 0x81034370 */
void MobileEnvCheckFlightModeState::FlightModeEnabled(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_FLIGHT_MODE);
	context.popState();
	context.Finish();
}

/* 0x810343C8 */
void MobileEnvCheckPinStatusState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetPinStatus();
}

/* 0x810343D2 */
void MobileEnvCheckPinStatusState::PinStatusAuthorized(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnveCheck_SupportedSim);
	context.getState().Entry(context);
}

/* 0x810343F2 */
void MobileEnvCheckPinStatusState::PinStatusNotRequired(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnveCheck_SupportedSim);
	context.getState().Entry(context);
}

/* 0x81034412 */
void MobileEnvCheckPinStatusState::PinStatusPermanentryBlocked(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_PERMANENTLY_BLOCKED);
	context.popState();
	context.Finish();
}

/* 0x8103446A */
void MobileEnvCheckPinStatusState::PinStatusPinRequired(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_PIN_REQUIRED);
	context.popState();
	context.Finish();
}

/* 0x810344C2 */
void MobileEnvCheckPinStatusState::PinStatusPukRequired(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_PUK_REQUIRED);
	context.popState();
	context.Finish();
}

/* 0x8103451A */
void MobileEnvCheckSimConditionState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().CheckSimCondition();
}

/* 0x81034524 */
void MobileEnvCheckSimConditionState::SimDisabled(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_SIM_DISABLED);
	context.popState();
	context.Finish();
}

/* 0x8103457C */
void MobileEnvCheckSimConditionState::SimEnabled(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnvCheck_PinStatus);
	context.getState().Entry(context);
}

/* 0x8103459C */
void MobileEnvCheckSimIsValidState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetControlKeyState();
}

/* 0x810345A6 */
void MobileEnvCheckSimIsValidState::SimBlockedNormalOperation(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_SIM_BLOCKED);
	context.popState();
	context.Finish();
}

/* 0x810345FE */
void MobileEnvCheckSimIsValidState::SimPermintNormalOperation(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.Finish();
}

/* 0x8103464C */
void MobileEnvCheckWWANState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetWwan();
}

/* 0x81034656 */
void MobileEnvCheckWWANState::WwanDisabled(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_WWAN_DISABLED);
	context.popState();
	context.Finish();
}

/* 0x810346AE */
void MobileEnvCheckWWANState::WwanEnabled(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnvCheck_SimCondition);
	context.getState().Entry(context);
}

/* 0x810346CE */
void MobileEnveCheckGeneralStatusState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().RecheckGeneralStatus();
}

/* 0x810346D8 */
void MobileEnveCheckGeneralStatusState::GeneralStatusNG(TelCommonLogicStateMachineContext &context,
							 const int &reason)
{
	TelCommonLogicAction &owner = context.getOwner();

	if (reason == TEL_COND_ERR_SIM_UNUSABLE) {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_SIM_BLOCKED);
		context.popState();
		context.Finish();
	} else if (reason == TEL_COND_ERR_SIM_DISABLED) {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_SIM_CONDITION_DISABLED);
		context.popState();
		context.Finish();
	} else if (reason == TEL_COND_ERR_SIM_BLOCKED) {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_SIM_BLOCKED);
		context.popState();
		context.Finish();
	} else {
		context.getState().Exit(context);
		context.clearState();
		owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_ERROR);
		owner.SetPendingResult(reason);
		context.popState();
		context.Finish();
	}
}

/* 0x81034852 */
void MobileEnveCheckGeneralStatusState::GeneralStatusOK(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnvCheck_FlightMode);
	context.getState().Entry(context);
}

/* 0x81034872 */
void MobileEnveCheckSupportedSimState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().CheckSupportedSim();
}

/* 0x8103487C */
void MobileEnveCheckSupportedSimState::SupportedSim(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(MobileEnvCheck_SimIsValid);
	context.getState().Entry(context);
}

/* 0x8103489C */
void MobileEnveCheckSupportedSimState::UnsupportedSim(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_UNSUPPORTED_SIM);
	context.popState();
	context.Finish();
}

/* 0x810348F4 */
void NetworkRegistrationEntryState::Entry(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	owner.GetRegistrationInfo();
	owner.StartNetRegistrationTimer();
}

/* 0x81034906 */
void NetworkRegistrationEntryState::Exit(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().CancelTimer();
}

/* 0x81034910 */
void NetworkRegistrationEntryState::NetRegistrationTimeout(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT);
	context.popState();
	context.Finish();
}

/* 0x81034968 */
void NetworkRegistrationEntryState::NetworkRegisterd(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.Finish();
}

/* 0x810349B6 */
void NetworkRegistrationEntryState::RegistratoinInfoUpdated(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetRegistrationInfo();
}

/* 0x810349C0 */
void BillingPlanCheckAntennaLvCheckState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().GetAntennaLevel();
}

/* 0x810349CA */
void BillingPlanCheckAntennaLvCheckState::AntennaLevelInService(TelCommonLogicStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(BillingPlanCheck_Billing);
	context.getState().Entry(context);
}

/* 0x810349EA */
void BillingPlanCheckAntennaLvCheckState::AntennaLevelOutOfService(TelCommonLogicStateMachineContext &context)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetPendingEventArg(TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE);
	context.popState();
	context.Finish();
}

/* 0x81034A42 */
void BillingPlanCheckBillingState::Entry(TelCommonLogicStateMachineContext &context)
{
	context.getOwner().CheckBillingPlan();
}

/* 0x81034A4C: a plan of 0 or 3 needs the operator profiles */
void BillingPlanCheckBillingState::CheckBillingPlanFinished(TelCommonLogicStateMachineContext &context,
							    const int &plan)
{
	TelCommonLogicAction &owner = context.getOwner();

	if (plan == 0) {
		owner.GetProfiles(false);
	} else if (plan == 3) {
		owner.GetProfiles(false);
	} else {
		context.getState().Exit(context);
		context.popState();
		context.Finish();
	}
}

/* 0x81034AB6 */
void BillingPlanCheckBillingState::GetProfilesFinished(TelCommonLogicStateMachineContext &context,
						       const TelOperatorProfiles &profiles)
{
	TelCommonLogicAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetProfiles(profiles);
	context.setState(BillingPlanCheck_IFDown);
	context.getState().Entry(context);
}

/* the states, by id (0x8106BB60 + 12 * id; constructed at 0x81034B54) */
BillingPlanCheckAntennaLvCheckState BillingPlanCheck_AntennaLvCheck(
	"TelCommonLogicStateMachineSm::BillingPlanCheck_AntennaLvCheck", 0);
BillingPlanCheckBillingState BillingPlanCheck_Billing("TelCommonLogicStateMachineSm::BillingPlanCheck_Billing", 1);
BillingPlanCheckDefaultState BillingPlanCheck_Default("TelCommonLogicStateMachineSm::BillingPlanCheck_Default", 2);
BillingPlanCheckEntryState BillingPlanCheck_Entry("TelCommonLogicStateMachineSm::BillingPlanCheck_Entry", 3);
BillingPlanCheckFinalIFDOwnState BillingPlanCheck_FinalIFDOwn(
	"TelCommonLogicStateMachineSm::BillingPlanCheck_FinalIFDOwn", 4);
BillingPlanCheckIFDown2State BillingPlanCheck_IFDown2("TelCommonLogicStateMachineSm::BillingPlanCheck_IFDown2", 5);
BillingPlanCheckIFDownState BillingPlanCheck_IFDown("TelCommonLogicStateMachineSm::BillingPlanCheck_IFDown", 6);
BillingPlanCheckIFUpState BillingPlanCheck_IFUp("TelCommonLogicStateMachineSm::BillingPlanCheck_IFUp", 7);
BillingPlanCheckOKState BillingPlanCheck_OK("TelCommonLogicStateMachineSm::BillingPlanCheck_OK", 8);
BillingPlanCheckRestoreState BillingPlanCheck_Restore("TelCommonLogicStateMachineSm::BillingPlanCheck_Restore", 9);
BillingPlanCheckRetryCheckState BillingPlanCheck_RetryCheck(
	"TelCommonLogicStateMachineSm::BillingPlanCheck_RetryCheck", 10);
BillingPlanCheckSetSpecialApnState BillingPlanCheck_SetSpecialApn(
	"TelCommonLogicStateMachineSm::BillingPlanCheck_SetSpecialApn", 11);
IdleState Idle("TelCommonLogicStateMachineSm::Idle", 12);
MobileEnvCheckEntryState MobileEnvCheck_Entry("TelCommonLogicStateMachineSm::MobileEnvCheck_Entry", 13);
MobileEnvCheckFlightModeState MobileEnvCheck_FlightMode("TelCommonLogicStateMachineSm::MobileEnvCheck_FlightMode", 14);
MobileEnvCheckPinStatusState MobileEnvCheck_PinStatus("TelCommonLogicStateMachineSm::MobileEnvCheck_PinStatus", 15);
MobileEnvCheckSimConditionState MobileEnvCheck_SimCondition(
	"TelCommonLogicStateMachineSm::MobileEnvCheck_SimCondition", 16);
MobileEnvCheckSimIsValidState MobileEnvCheck_SimIsValid("TelCommonLogicStateMachineSm::MobileEnvCheck_SimIsValid", 17);
MobileEnvCheckWWANState MobileEnvCheck_WWAN("TelCommonLogicStateMachineSm::MobileEnvCheck_WWAN", 18);
MobileEnveCheckGeneralStatusState MobileEnveCheck_GeneralStatus(
	"TelCommonLogicStateMachineSm::MobileEnveCheck_GeneralStatus", 19);
MobileEnveCheckSupportedSimState MobileEnveCheck_SupportedSim(
	"TelCommonLogicStateMachineSm::MobileEnveCheck_SupportedSim", 20);
NetworkRegistrationEntryState NetworkRegistration_Entry(
	"TelCommonLogicStateMachineSm::NetworkRegistration_Entry", 21);

} /* namespace TelCommonLogicStateMachineSm */

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
