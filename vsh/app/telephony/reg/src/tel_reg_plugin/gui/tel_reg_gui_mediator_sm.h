/*
 * tel_reg_gui_mediator_sm.h: TelRegGuiStateMachineSm, the SMC state machine that the
 * GUI mediator runs. Its owner is the GUI action: a state's entry starts one of the
 * action's "Proc" steps, and the step's result comes back as that step's ProcOK or
 * ProcNG transition (3.650.011-CEX: 0x8100127C..0x81001C2B).
 */
#ifndef TEL_REG_GUI_MEDIATOR_SM_H
#define TEL_REG_GUI_MEDIATOR_SM_H

#include <stddef.h>
#include "../../tel_reg_main/statemap.h"
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiStateMachineContext;

class TelRegGuiStateMachineState : public statemap::State {
public:
	TelRegGuiStateMachineState(const char *name, int stateId)
		: statemap::State(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context) { (void)context; }
	virtual void Exit(TelRegGuiStateMachineContext &context) { (void)context; }

	/* transitions, in SMC's name order */
	virtual void Accepted(TelRegGuiStateMachineContext &context);
	virtual void ApnListDidChange(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn);
	virtual void ApnSelected(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn);
	virtual void Back(TelRegGuiStateMachineContext &context);
	virtual void BackProcNG(TelRegGuiStateMachineContext &context);
	virtual void BackProcOK(TelRegGuiStateMachineContext &context);
	virtual void CancelProcNG(TelRegGuiStateMachineContext &context);
	virtual void CancelProcOK(TelRegGuiStateMachineContext &context);
	virtual void Canceled(TelRegGuiStateMachineContext &context);
	virtual void CheckEnvProcNG(TelRegGuiStateMachineContext &context);
	virtual void CheckEnvProcOK(TelRegGuiStateMachineContext &context);
	virtual void EmptyApnInfoListItems(TelRegGuiStateMachineContext &context);
	virtual void InterruptUnload(TelRegGuiStateMachineContext &context);
	virtual void NetworkConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void NetworkConnectionProcOK(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionFailedProcNG(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionFailedProcOK(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionProcOK(TelRegGuiStateMachineContext &context);
	virtual void PreConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void PreConnectionProcOK(TelRegGuiStateMachineContext &context);
	virtual void PrepareProcNG(TelRegGuiStateMachineContext &context);
	virtual void PrepareProcOK(TelRegGuiStateMachineContext &context);
	virtual void Run(TelRegGuiStateMachineContext &context);
	virtual void SetApnProcProcNG(TelRegGuiStateMachineContext &context);
	virtual void SetApnProcProcOK(TelRegGuiStateMachineContext &context);
	/* no 3.65 code fires these two (no name string is left); the terminal states, whose
	   entry runs the action's TerminateProc, take them */
	virtual void TerminateProcNG(TelRegGuiStateMachineContext &context);
	virtual void TerminateProcOK(TelRegGuiStateMachineContext &context);
	virtual void ToExit(TelRegGuiStateMachineContext &context);
	virtual void Default(TelRegGuiStateMachineContext &context);
};

namespace TelRegGuiStateMachineSm {

/* the start state: Run enters the initial-setup or the start-up flow */
class InitState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Run(TelRegGuiStateMachineContext &context);
};

extern InitState Init;

} /* namespace TelRegGuiStateMachineSm */

class TelRegGuiStateMachineContext : public statemap::FSMContext {
public:
	explicit TelRegGuiStateMachineContext(TelRegGuiAction &owner)
		: statemap::FSMContext(TelRegGuiStateMachineSm::Init), m_owner(owner)
	{
	}
	virtual ~TelRegGuiStateMachineContext() {}

	virtual void enterStartState() { getState().Entry(*this); }

	TelRegGuiAction &getOwner() { return m_owner; }
	TelRegGuiStateMachineState &getState()
	{
		return *static_cast<TelRegGuiStateMachineState *>(m_state);
	}

	void Accepted() { setTransition("Accepted"); getState().Accepted(*this); setTransition(NULL); }
	void ApnListDidChange(const TelOperatorApnInfo &apn)
	{
		setTransition("ApnListDidChange");
		getState().ApnListDidChange(*this, apn);
		setTransition(NULL);
	}
	void ApnSelected(const TelOperatorApnInfo &apn)
	{
		setTransition("ApnSelected");
		getState().ApnSelected(*this, apn);
		setTransition(NULL);
	}
	void Back() { setTransition("Back"); getState().Back(*this); setTransition(NULL); }
	void BackProcNG() { setTransition("BackProcNG"); getState().BackProcNG(*this); setTransition(NULL); }
	void BackProcOK() { setTransition("BackProcOK"); getState().BackProcOK(*this); setTransition(NULL); }
	void CancelProcNG() { setTransition("CancelProcNG"); getState().CancelProcNG(*this); setTransition(NULL); }
	void CancelProcOK() { setTransition("CancelProcOK"); getState().CancelProcOK(*this); setTransition(NULL); }
	void Canceled() { setTransition("Canceled"); getState().Canceled(*this); setTransition(NULL); }
	void CheckEnvProcNG() { setTransition("CheckEnvProcNG"); getState().CheckEnvProcNG(*this); setTransition(NULL); }
	void CheckEnvProcOK() { setTransition("CheckEnvProcOK"); getState().CheckEnvProcOK(*this); setTransition(NULL); }
	void EmptyApnInfoListItems()
	{
		setTransition("EmptyApnInfoListItems");
		getState().EmptyApnInfoListItems(*this);
		setTransition(NULL);
	}
	void InterruptUnload() { setTransition("InterruptUnload"); getState().InterruptUnload(*this); setTransition(NULL); }
	void NetworkConnectionProcNG()
	{
		setTransition("NetworkConnectionProcNG");
		getState().NetworkConnectionProcNG(*this);
		setTransition(NULL);
	}
	void NetworkConnectionProcOK()
	{
		setTransition("NetworkConnectionProcOK");
		getState().NetworkConnectionProcOK(*this);
		setTransition(NULL);
	}
	void PostConnectionFailedProcNG()
	{
		setTransition("PostConnectionFailedProcNG");
		getState().PostConnectionFailedProcNG(*this);
		setTransition(NULL);
	}
	void PostConnectionFailedProcOK()
	{
		setTransition("PostConnectionFailedProcOK");
		getState().PostConnectionFailedProcOK(*this);
		setTransition(NULL);
	}
	void PostConnectionProcNG()
	{
		setTransition("PostConnectionProcNG");
		getState().PostConnectionProcNG(*this);
		setTransition(NULL);
	}
	void PostConnectionProcOK()
	{
		setTransition("PostConnectionProcOK");
		getState().PostConnectionProcOK(*this);
		setTransition(NULL);
	}
	void PreConnectionProcNG()
	{
		setTransition("PreConnectionProcNG");
		getState().PreConnectionProcNG(*this);
		setTransition(NULL);
	}
	void PreConnectionProcOK()
	{
		setTransition("PreConnectionProcOK");
		getState().PreConnectionProcOK(*this);
		setTransition(NULL);
	}
	void PrepareProcNG() { setTransition("PrepareProcNG"); getState().PrepareProcNG(*this); setTransition(NULL); }
	void PrepareProcOK() { setTransition("PrepareProcOK"); getState().PrepareProcOK(*this); setTransition(NULL); }
	void Run() { setTransition("Run"); getState().Run(*this); setTransition(NULL); }
	void SetApnProcProcNG()
	{
		setTransition("SetApnProcProcNG");
		getState().SetApnProcProcNG(*this);
		setTransition(NULL);
	}
	void SetApnProcProcOK()
	{
		setTransition("SetApnProcProcOK");
		getState().SetApnProcProcOK(*this);
		setTransition(NULL);
	}
	void ToExit() { setTransition("ToExit"); getState().ToExit(*this); setTransition(NULL); }

private:
	TelRegGuiAction &m_owner;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_MEDIATOR_SM_H */
