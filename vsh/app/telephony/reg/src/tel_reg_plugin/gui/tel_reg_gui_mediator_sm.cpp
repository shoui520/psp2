/*
 * tel_reg_gui_mediator_sm.cpp: TelRegGuiStateMachineSm, the SMC state machine of the GUI
 * mediator: 17 states (ids in name order) that walk the start-up or initial-setup flow
 * through the GUI action's Proc steps (3.650.011-CEX: 0x8100127C..0x81001C2B).
 */
#include <stddef.h>
#include "tel_reg_gui_mediator_sm.h"

namespace telephony {
namespace reg {
namespace gui {

/* a transition a state does not take does nothing */
void TelRegGuiStateMachineState::Accepted(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::ApnListDidChange(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn)
{
	(void)apn;
	Default(context);
}
void TelRegGuiStateMachineState::ApnSelected(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn)
{
	(void)apn;
	Default(context);
}
void TelRegGuiStateMachineState::Back(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::BackProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::BackProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::CancelProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::CancelProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::Canceled(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::CheckEnvProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::CheckEnvProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::EmptyApnInfoListItems(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::NetworkConnectionProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::NetworkConnectionProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PostConnectionFailedProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PostConnectionFailedProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PostConnectionProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PostConnectionProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PreConnectionProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PreConnectionProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PrepareProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::PrepareProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::Run(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::SetApnProcProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::SetApnProcProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::TerminateProcNG(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::TerminateProcOK(TelRegGuiStateMachineContext &context) { Default(context); }
void TelRegGuiStateMachineState::ToExit(TelRegGuiStateMachineContext &context) { Default(context); }

void TelRegGuiStateMachineState::Default(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

/* the map's Default state handles InterruptUnload in every state that does not */
void TelRegGuiStateMachineState::InterruptUnload(TelRegGuiStateMachineContext &context)
{
	context.getOwner().AbortAndNotify();
}

namespace TelRegGuiStateMachineSm {

class CancelingState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) CancelingState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void CancelProcNG(TelRegGuiStateMachineContext &context);
	virtual void CancelProcOK(TelRegGuiStateMachineContext &context);
};

class InitialsetupApnSelectExitState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitialsetupApnSelectExitState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void SetApnProcProcNG(TelRegGuiStateMachineContext &context);
	virtual void SetApnProcProcOK(TelRegGuiStateMachineContext &context);
};

class InitialsetupBackState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitialsetupBackState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void BackProcNG(TelRegGuiStateMachineContext &context);
	virtual void BackProcOK(TelRegGuiStateMachineContext &context);
};

class InitialsetupCancelExitState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitialsetupCancelExitState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void TerminateProcNG(TelRegGuiStateMachineContext &context);
	virtual void TerminateProcOK(TelRegGuiStateMachineContext &context);
};

class InitialsetupEntryState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitialsetupEntryState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void PrepareProcNG(TelRegGuiStateMachineContext &context);
	virtual void PrepareProcOK(TelRegGuiStateMachineContext &context);
};

class InitialsetupEnvCheckState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitialsetupEnvCheckState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void PreConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void PreConnectionProcOK(TelRegGuiStateMachineContext &context);
};

class InitialsetupTopState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) InitialsetupTopState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void Exit(TelRegGuiStateMachineContext &context);
	virtual void Accepted(TelRegGuiStateMachineContext &context);
	virtual void ApnSelected(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn);
	virtual void Back(TelRegGuiStateMachineContext &context);
	virtual void Canceled(TelRegGuiStateMachineContext &context);
};

class OperatorSiteState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) OperatorSiteState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void Exit(TelRegGuiStateMachineContext &context);
	virtual void Canceled(TelRegGuiStateMachineContext &context);
	virtual void NetworkConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void NetworkConnectionProcOK(TelRegGuiStateMachineContext &context);
	virtual void ToExit(TelRegGuiStateMachineContext &context);
};

class PostConnectionState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) PostConnectionState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionProcOK(TelRegGuiStateMachineContext &context);
};

class PostConnectionFailedState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) PostConnectionFailedState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionFailedProcNG(TelRegGuiStateMachineContext &context);
	virtual void PostConnectionFailedProcOK(TelRegGuiStateMachineContext &context);
};

class StartUpEnvCheckState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) StartUpEnvCheckState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void PreConnectionProcNG(TelRegGuiStateMachineContext &context);
	virtual void PreConnectionProcOK(TelRegGuiStateMachineContext &context);
};

class StartupEntryState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) StartupEntryState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void InterruptUnload(TelRegGuiStateMachineContext &context);
	virtual void PrepareProcNG(TelRegGuiStateMachineContext &context);
	virtual void PrepareProcOK(TelRegGuiStateMachineContext &context);
};

class StartupPrepareApnInfoListState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) StartupPrepareApnInfoListState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void CheckEnvProcNG(TelRegGuiStateMachineContext &context);
	virtual void CheckEnvProcOK(TelRegGuiStateMachineContext &context);
};

class StartupSetApnState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) StartupSetApnState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void SetApnProcProcNG(TelRegGuiStateMachineContext &context);
	virtual void SetApnProcProcOK(TelRegGuiStateMachineContext &context);
};

class StartupTopState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) StartupTopState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void Exit(TelRegGuiStateMachineContext &context);
	virtual void Accepted(TelRegGuiStateMachineContext &context);
	virtual void ApnListDidChange(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn);
	virtual void CheckEnvProcOK(TelRegGuiStateMachineContext &context);
	virtual void EmptyApnInfoListItems(TelRegGuiStateMachineContext &context);
	virtual void InterruptUnload(TelRegGuiStateMachineContext &context);
};

class TerminateState : public TelRegGuiStateMachineState {
public:
	__attribute__((noinline)) TerminateState(const char *name, int stateId)
		: TelRegGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelRegGuiStateMachineContext &context);
	virtual void TerminateProcNG(TelRegGuiStateMachineContext &context);
	virtual void TerminateProcOK(TelRegGuiStateMachineContext &context);
};

extern CancelingState Canceling;
extern InitialsetupApnSelectExitState Initialsetup_ApnSelectExit;
extern InitialsetupBackState Initialsetup_Back;
extern InitialsetupCancelExitState Initialsetup_CancelExit;
extern InitialsetupEntryState Initialsetup_Entry;
extern InitialsetupEnvCheckState Initialsetup_EnvCheck;
extern InitialsetupTopState Initialsetup_Top;
extern OperatorSiteState OperatorSite;
extern PostConnectionState PostConnection;
extern PostConnectionFailedState PostConnectionFailed;
extern StartUpEnvCheckState StartUp_EnvCheck;
extern StartupEntryState Startup_Entry;
extern StartupPrepareApnInfoListState Startup_PrepareApnInfoList;
extern StartupSetApnState Startup_SetApn;
extern StartupTopState Startup_Top;
extern TerminateState Terminate;

/* 0x810013DA */
void CancelingState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().CancelProc();
}

void CancelingState::CancelProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void CancelingState::CancelProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.Run();
}

/* 0x81001436 */
void InitState::Run(TelRegGuiStateMachineContext &context)
{
	if (context.getOwner().IsInitialSetup()) {
		context.pushState(Initialsetup_Entry);
		context.getState().Entry(context);
	} else {
		context.pushState(Startup_Entry);
		context.getState().Entry(context);
	}
}

void InitialsetupApnSelectExitState::SetApnProcProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupApnSelectExitState::SetApnProcProcOK(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupBackState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().BackProc();
}

void InitialsetupBackState::BackProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupBackState::BackProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Initialsetup_Entry);
	context.getState().Entry(context);
}

void InitialsetupCancelExitState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().TerminateProc();
}

void InitialsetupCancelExitState::TerminateProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupCancelExitState::TerminateProcOK(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupEntryState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().PrepareProc();
}

void InitialsetupEntryState::PrepareProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupEntryState::PrepareProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Initialsetup_Top);
	context.getState().Entry(context);
}

void InitialsetupEnvCheckState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().PreConnectionProc();
}

void InitialsetupEnvCheckState::PreConnectionProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void InitialsetupEnvCheckState::PreConnectionProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(OperatorSite);
	context.getState().Entry(context);
}

void InitialsetupTopState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().OpenStartUpGui();
}

void InitialsetupTopState::Exit(TelRegGuiStateMachineContext &context)
{
	context.getOwner().CloseStartUpGui();
}

void InitialsetupTopState::Accepted(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Initialsetup_EnvCheck);
	context.getState().Entry(context);
}

void InitialsetupTopState::ApnSelected(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn)
{
	TelRegGuiAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.SetApnProc(apn);
	context.setState(Initialsetup_ApnSelectExit);
	context.getState().Entry(context);
}

void InitialsetupTopState::Back(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Initialsetup_Back);
	context.getState().Entry(context);
}

void InitialsetupTopState::Canceled(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Initialsetup_CancelExit);
	context.getState().Entry(context);
}

void OperatorSiteState::Entry(TelRegGuiStateMachineContext &context)
{
	TelRegGuiAction &owner = context.getOwner();

	owner.OpenWebGui();
	owner.NetworkConnectionProc();
}

void OperatorSiteState::Exit(TelRegGuiStateMachineContext &context)
{
	context.getOwner().CloseWebGui();
}

void OperatorSiteState::Canceled(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Canceling);
	context.getState().Entry(context);
}

void OperatorSiteState::NetworkConnectionProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(PostConnectionFailed);
	context.getState().Entry(context);
}

void OperatorSiteState::NetworkConnectionProcOK(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void OperatorSiteState::ToExit(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(PostConnection);
	context.getState().Entry(context);
}

void PostConnectionState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().PostConnectionProc();
}

void PostConnectionState::PostConnectionProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Terminate);
	context.getState().Entry(context);
}

void PostConnectionState::PostConnectionProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Terminate);
	context.getState().Entry(context);
}

void PostConnectionFailedState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().PostConnectionFailedProc();
}

void PostConnectionFailedState::PostConnectionFailedProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Terminate);
	context.getState().Entry(context);
}

void PostConnectionFailedState::PostConnectionFailedProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Terminate);
	context.getState().Entry(context);
}

void StartUpEnvCheckState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().PreConnectionProc();
}

void StartUpEnvCheckState::PreConnectionProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Startup_Top);
	context.getState().Entry(context);
}

void StartUpEnvCheckState::PreConnectionProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(OperatorSite);
	context.getState().Entry(context);
}

void StartupEntryState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().PrepareProc();
}

void StartupEntryState::InterruptUnload(TelRegGuiStateMachineContext &context)
{
	TelRegGuiAction &owner = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	owner.Interrupt();
	context.setState(Startup_Top);
	context.getState().Entry(context);
}

void StartupEntryState::PrepareProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Startup_Top);
	context.getState().Entry(context);
}

void StartupEntryState::PrepareProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Startup_Top);
	context.getState().Entry(context);
}

void StartupPrepareApnInfoListState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().CheckEnvProc();
}

void StartupPrepareApnInfoListState::CheckEnvProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
}

void StartupPrepareApnInfoListState::CheckEnvProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.CheckEnvProcOK();
}

void StartupSetApnState::SetApnProcProcNG(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
}

void StartupSetApnState::SetApnProcProcOK(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.popState();
}

void StartupTopState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().OpenStartUpGui();
}

void StartupTopState::Exit(TelRegGuiStateMachineContext &context)
{
	context.getOwner().CloseStartUpGui();
}

void StartupTopState::Accepted(TelRegGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(StartUp_EnvCheck);
	context.getState().Entry(context);
}

void StartupTopState::ApnListDidChange(TelRegGuiStateMachineContext &context, const TelOperatorApnInfo &apn)
{
	TelRegGuiAction &owner = context.getOwner();
	TelRegGuiStateMachineState &endState = context.getState();

	context.clearState();
	owner.SetApnProc(apn);
	context.setState(endState);
	context.pushState(Startup_SetApn);
	context.getState().Entry(context);
}

void StartupTopState::CheckEnvProcOK(TelRegGuiStateMachineContext &context)
{
	context.getOwner().UpdateStartUpGui();
}

void StartupTopState::EmptyApnInfoListItems(TelRegGuiStateMachineContext &context)
{
	context.pushState(Startup_PrepareApnInfoList);
	context.getState().Entry(context);
}

void StartupTopState::InterruptUnload(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void TerminateState::Entry(TelRegGuiStateMachineContext &context)
{
	context.getOwner().TerminateProc();
}

void TerminateState::TerminateProcNG(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

void TerminateState::TerminateProcOK(TelRegGuiStateMachineContext &context)
{
	(void)context;
}

/* the states, by id (0x8106B830 + 12 * id; constructed at 0x81001978) */
CancelingState Canceling("TelRegGuiStateMachineSm::Canceling", 0);
InitState Init("TelRegGuiStateMachineSm::Init", 1);
InitialsetupApnSelectExitState Initialsetup_ApnSelectExit("TelRegGuiStateMachineSm::Initialsetup_ApnSelectExit", 2);
InitialsetupBackState Initialsetup_Back("TelRegGuiStateMachineSm::Initialsetup_Back", 3);
InitialsetupCancelExitState Initialsetup_CancelExit("TelRegGuiStateMachineSm::Initialsetup_CancelExit", 4);
InitialsetupEntryState Initialsetup_Entry("TelRegGuiStateMachineSm::Initialsetup_Entry", 5);
InitialsetupEnvCheckState Initialsetup_EnvCheck("TelRegGuiStateMachineSm::Initialsetup_EnvCheck", 6);
InitialsetupTopState Initialsetup_Top("TelRegGuiStateMachineSm::Initialsetup_Top", 7);
OperatorSiteState OperatorSite("TelRegGuiStateMachineSm::OperatorSite", 8);
PostConnectionState PostConnection("TelRegGuiStateMachineSm::PostConnection", 9);
PostConnectionFailedState PostConnectionFailed("TelRegGuiStateMachineSm::PostConnectionFailed", 10);
StartUpEnvCheckState StartUp_EnvCheck("TelRegGuiStateMachineSm::StartUp_EnvCheck", 11);
StartupEntryState Startup_Entry("TelRegGuiStateMachineSm::Startup_Entry", 12);
StartupPrepareApnInfoListState Startup_PrepareApnInfoList("TelRegGuiStateMachineSm::Startup_PrepareApnInfoList", 13);
StartupSetApnState Startup_SetApn("TelRegGuiStateMachineSm::Startup_SetApn", 14);
StartupTopState Startup_Top("TelRegGuiStateMachineSm::Startup_Top", 15);
TerminateState Terminate("TelRegGuiStateMachineSm::Terminate", 16);

} /* namespace TelRegGuiStateMachineSm */

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
