/*
 * tel_common_logic_mediator_sm.h: TelCommonLogicStateMachineSm, the SMC state
 * machine the common-logic mediator runs. Its owner is TelCommonLogicAction: a
 * state's entry starts one of the action's checks, the check's answer comes back
 * as a transition, and a finished check pops back to Idle, which sends the
 * pending event (3.650.011-CEX: 0x81033B8C..0x81034ECF).
 */
#ifndef TEL_COMMON_LOGIC_MEDIATOR_SM_H
#define TEL_COMMON_LOGIC_MEDIATOR_SM_H

#include <stddef.h>
#include "statemap.h"
#include "tel_common_logic_action.h"

namespace telephony {
namespace gui {
namespace common {

class TelCommonLogicStateMachineContext;

class TelCommonLogicStateMachineState : public statemap::State {
public:
	TelCommonLogicStateMachineState(const char *name, int stateId)
		: statemap::State(name, stateId)
	{
	}

	virtual void Entry(TelCommonLogicStateMachineContext &context) { (void)context; }
	virtual void Exit(TelCommonLogicStateMachineContext &context) { (void)context; }

	/* transitions, in SMC's name order */
	virtual void Abort(TelCommonLogicStateMachineContext &context);
	virtual void AntennaLevelInService(TelCommonLogicStateMachineContext &context);
	virtual void AntennaLevelOutOfService(TelCommonLogicStateMachineContext &context);
	virtual void ApnSettingsSucceeded(TelCommonLogicStateMachineContext &context);
	virtual void CheckBillingPlanFinished(TelCommonLogicStateMachineContext &context, const int &plan);
	virtual void ErrorOccurred(TelCommonLogicStateMachineContext &context, const int err);
	virtual void Finish(TelCommonLogicStateMachineContext &context);
	virtual void FlightModeDisabled(TelCommonLogicStateMachineContext &context);
	virtual void FlightModeEnabled(TelCommonLogicStateMachineContext &context);
	virtual void GeneralStatusError(TelCommonLogicStateMachineContext &context);
	virtual void GeneralStatusError(TelCommonLogicStateMachineContext &context, const int err);
	virtual void GeneralStatusNG(TelCommonLogicStateMachineContext &context, const int &reason);
	virtual void GeneralStatusOK(TelCommonLogicStateMachineContext &context);
	virtual void GetApnInfoListFinished(TelCommonLogicStateMachineContext &context,
					    const TelApnInfoListItems &items, const TelephonyOperator current);
	virtual void GetProfilesFinished(TelCommonLogicStateMachineContext &context,
					 const TelOperatorProfiles &profiles);
	virtual void INetConnectFailed(TelCommonLogicStateMachineContext &context, const int errorId);
	virtual void INetConnectSucceeded(TelCommonLogicStateMachineContext &context);
	virtual void InetDidDisconnect(TelCommonLogicStateMachineContext &context);
	virtual void NetRegistrationTimeout(TelCommonLogicStateMachineContext &context);
	virtual void NetworkRegisterd(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusAuthorized(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusNotRequired(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusPermanentryBlocked(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusPinRequired(TelCommonLogicStateMachineContext &context);
	virtual void PinStatusPukRequired(TelCommonLogicStateMachineContext &context);
	virtual void PowerTickTimerTimeout(TelCommonLogicStateMachineContext &context);
	virtual void RegistratoinInfoUpdated(TelCommonLogicStateMachineContext &context);
	virtual void RunBillingPlanCheck(TelCommonLogicStateMachineContext &context);
	virtual void RunMobileEnvCheck(TelCommonLogicStateMachineContext &context, const int arg);
	virtual void RunNetworkRegistrationCheck(TelCommonLogicStateMachineContext &context);
	virtual void SetBillingPlanFinished(TelCommonLogicStateMachineContext &context);
	virtual void SimBlockedNormalOperation(TelCommonLogicStateMachineContext &context);
	virtual void SimDisabled(TelCommonLogicStateMachineContext &context);
	virtual void SimEnabled(TelCommonLogicStateMachineContext &context);
	virtual void SimPermintNormalOperation(TelCommonLogicStateMachineContext &context);
	virtual void StateThrough(TelCommonLogicStateMachineContext &context);
	virtual void SupportedSim(TelCommonLogicStateMachineContext &context);
	virtual void UnsupportedSim(TelCommonLogicStateMachineContext &context);
	virtual void WwanDisabled(TelCommonLogicStateMachineContext &context);
	virtual void WwanEnabled(TelCommonLogicStateMachineContext &context);

protected:
	virtual void Default(TelCommonLogicStateMachineContext &context);
};

namespace TelCommonLogicStateMachineSm {

/* the map's Default state: an error or an abort ends the running check */
class DefaultState : public TelCommonLogicStateMachineState {
public:
	DefaultState(const char *name, int stateId)
		: TelCommonLogicStateMachineState(name, stateId)
	{
	}

	virtual void Abort(TelCommonLogicStateMachineContext &context);
	virtual void ErrorOccurred(TelCommonLogicStateMachineContext &context, const int err);
	virtual void GeneralStatusError(TelCommonLogicStateMachineContext &context);
	virtual void GeneralStatusError(TelCommonLogicStateMachineContext &context, const int err);
};

class IdleState : public DefaultState {
public:
	__attribute__((noinline)) IdleState(const char *name, int stateId)
		: DefaultState(name, stateId)
	{
	}

	virtual void Abort(TelCommonLogicStateMachineContext &context);
	virtual void ErrorOccurred(TelCommonLogicStateMachineContext &context, const int err);
	virtual void Finish(TelCommonLogicStateMachineContext &context);
	virtual void GeneralStatusError(TelCommonLogicStateMachineContext &context, const int err);
	virtual void RunBillingPlanCheck(TelCommonLogicStateMachineContext &context);
	virtual void RunMobileEnvCheck(TelCommonLogicStateMachineContext &context, const int arg);
	virtual void RunNetworkRegistrationCheck(TelCommonLogicStateMachineContext &context);
};

extern IdleState Idle;

} /* namespace TelCommonLogicStateMachineSm */

class TelCommonLogicStateMachineContext : public statemap::FSMContext {
public:
	explicit TelCommonLogicStateMachineContext(TelCommonLogicAction &owner)
		: statemap::FSMContext(TelCommonLogicStateMachineSm::Idle), m_owner(owner)
	{
	}
	virtual ~TelCommonLogicStateMachineContext() {}

	virtual void enterStartState() { getState().Entry(*this); }

	TelCommonLogicAction &getOwner() { return m_owner; }
	TelCommonLogicStateMachineState &getState()
	{
		return *static_cast<TelCommonLogicStateMachineState *>(m_state);
	}

	void Abort() { setTransition("Abort"); getState().Abort(*this); setTransition(NULL); }
	void AntennaLevelInService()
	{
		setTransition("AntennaLevelInService");
		getState().AntennaLevelInService(*this);
		setTransition(NULL);
	}
	void AntennaLevelOutOfService()
	{
		setTransition("AntennaLevelOutOfService");
		getState().AntennaLevelOutOfService(*this);
		setTransition(NULL);
	}
	void ApnSettingsSucceeded()
	{
		setTransition("ApnSettingsSucceeded");
		getState().ApnSettingsSucceeded(*this);
		setTransition(NULL);
	}
	void CheckBillingPlanFinished(const int &plan)
	{
		setTransition("CheckBillingPlanFinished");
		getState().CheckBillingPlanFinished(*this, plan);
		setTransition(NULL);
	}
	void ErrorOccurred(const int err)
	{
		setTransition("ErrorOccurred");
		getState().ErrorOccurred(*this, err);
		setTransition(NULL);
	}
	void Finish() { setTransition("Finish"); getState().Finish(*this); setTransition(NULL); }
	void FlightModeDisabled()
	{
		setTransition("FlightModeDisabled");
		getState().FlightModeDisabled(*this);
		setTransition(NULL);
	}
	void FlightModeEnabled()
	{
		setTransition("FlightModeEnabled");
		getState().FlightModeEnabled(*this);
		setTransition(NULL);
	}
	void GeneralStatusError()
	{
		setTransition("GeneralStatusError");
		getState().GeneralStatusError(*this);
		setTransition(NULL);
	}
	void GeneralStatusError(const int err)
	{
		setTransition("GeneralStatusError");
		getState().GeneralStatusError(*this, err);
		setTransition(NULL);
	}
	void GeneralStatusNG(const int &reason)
	{
		setTransition("GeneralStatusNG");
		getState().GeneralStatusNG(*this, reason);
		setTransition(NULL);
	}
	void GeneralStatusOK() { setTransition("GeneralStatusOK"); getState().GeneralStatusOK(*this); setTransition(NULL); }
	void GetApnInfoListFinished(const TelApnInfoListItems &items, const TelephonyOperator current)
	{
		setTransition("GetApnInfoListFinished");
		getState().GetApnInfoListFinished(*this, items, current);
		setTransition(NULL);
	}
	void GetProfilesFinished(const TelOperatorProfiles &profiles)
	{
		setTransition("GetProfilesFinished");
		getState().GetProfilesFinished(*this, profiles);
		setTransition(NULL);
	}
	void INetConnectFailed(const int errorId)
	{
		setTransition("INetConnectFailed");
		getState().INetConnectFailed(*this, errorId);
		setTransition(NULL);
	}
	void INetConnectSucceeded()
	{
		setTransition("INetConnectSucceeded");
		getState().INetConnectSucceeded(*this);
		setTransition(NULL);
	}
	void InetDidDisconnect()
	{
		setTransition("InetDidDisconnect");
		getState().InetDidDisconnect(*this);
		setTransition(NULL);
	}
	void NetRegistrationTimeout()
	{
		setTransition("NetRegistrationTimeout");
		getState().NetRegistrationTimeout(*this);
		setTransition(NULL);
	}
	void NetworkRegisterd()
	{
		setTransition("NetworkRegisterd");
		getState().NetworkRegisterd(*this);
		setTransition(NULL);
	}
	void PinStatusAuthorized()
	{
		setTransition("PinStatusAuthorized");
		getState().PinStatusAuthorized(*this);
		setTransition(NULL);
	}
	void PinStatusNotRequired()
	{
		setTransition("PinStatusNotRequired");
		getState().PinStatusNotRequired(*this);
		setTransition(NULL);
	}
	void PinStatusPermanentryBlocked()
	{
		setTransition("PinStatusPermanentryBlocked");
		getState().PinStatusPermanentryBlocked(*this);
		setTransition(NULL);
	}
	void PinStatusPinRequired()
	{
		setTransition("PinStatusPinRequired");
		getState().PinStatusPinRequired(*this);
		setTransition(NULL);
	}
	void PinStatusPukRequired()
	{
		setTransition("PinStatusPukRequired");
		getState().PinStatusPukRequired(*this);
		setTransition(NULL);
	}
	void PowerTickTimerTimeout()
	{
		setTransition("PowerTickTimerTimeout");
		getState().PowerTickTimerTimeout(*this);
		setTransition(NULL);
	}
	void RegistratoinInfoUpdated()
	{
		setTransition("RegistratoinInfoUpdated");
		getState().RegistratoinInfoUpdated(*this);
		setTransition(NULL);
	}
	void RunBillingPlanCheck()
	{
		setTransition("RunBillingPlanCheck");
		getState().RunBillingPlanCheck(*this);
		setTransition(NULL);
	}
	void RunMobileEnvCheck(const int arg)
	{
		setTransition("RunMobileEnvCheck");
		getState().RunMobileEnvCheck(*this, arg);
		setTransition(NULL);
	}
	void RunNetworkRegistrationCheck()
	{
		setTransition("RunNetworkRegistrationCheck");
		getState().RunNetworkRegistrationCheck(*this);
		setTransition(NULL);
	}
	void SetBillingPlanFinished()
	{
		setTransition("SetBillingPlanFinished");
		getState().SetBillingPlanFinished(*this);
		setTransition(NULL);
	}
	void SimBlockedNormalOperation()
	{
		setTransition("SimBlockedNormalOperation");
		getState().SimBlockedNormalOperation(*this);
		setTransition(NULL);
	}
	void SimDisabled() { setTransition("SimDisabled"); getState().SimDisabled(*this); setTransition(NULL); }
	void SimEnabled() { setTransition("SimEnabled"); getState().SimEnabled(*this); setTransition(NULL); }
	void SimPermintNormalOperation()
	{
		setTransition("SimPermintNormalOperation");
		getState().SimPermintNormalOperation(*this);
		setTransition(NULL);
	}
	void StateThrough() { setTransition("StateThrough"); getState().StateThrough(*this); setTransition(NULL); }
	void SupportedSim() { setTransition("SupportedSim"); getState().SupportedSim(*this); setTransition(NULL); }
	void UnsupportedSim() { setTransition("UnsupportedSim"); getState().UnsupportedSim(*this); setTransition(NULL); }
	void WwanDisabled() { setTransition("WwanDisabled"); getState().WwanDisabled(*this); setTransition(NULL); }
	void WwanEnabled() { setTransition("WwanEnabled"); getState().WwanEnabled(*this); setTransition(NULL); }

private:
	TelCommonLogicAction &m_owner;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_COMMON_LOGIC_MEDIATOR_SM_H */
