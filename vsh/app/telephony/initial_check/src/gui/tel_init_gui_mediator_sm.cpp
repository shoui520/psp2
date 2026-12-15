/*
 * tel_init_gui_mediator_sm.cpp: TelInitGuiStateMachineSm (SMC state machine)
 * (3.650.011-CEX: 0x81000f20..0x810010cf).
 */
#include <stddef.h>
#include "src/tel_init_gui.h"

using namespace telephony::initial_check;

void TelInitGuiStateMachineState::OperatorDependentProcNG(TelInitGuiStateMachineContext &context)
{
	Default(context);
}

void TelInitGuiStateMachineState::OperatorDependentProcOK(TelInitGuiStateMachineContext &context)
{
	Default(context);
}

void TelInitGuiStateMachineState::PinPukAuthProcNG(TelInitGuiStateMachineContext &context)
{
	Default(context);
}

void TelInitGuiStateMachineState::PinPukAuthProcOK(TelInitGuiStateMachineContext &context)
{
	Default(context);
}

void TelInitGuiStateMachineState::RetryPinPukAuth(TelInitGuiStateMachineContext &context)
{
	Default(context);
}

void TelInitGuiStateMachineState::Run(TelInitGuiStateMachineContext &context)
{
	Default(context);
}

void TelInitGuiStateMachineState::Default(TelInitGuiStateMachineContext &context)
{
	(void)context;
}

namespace telephony {
namespace initial_check {
namespace TelInitGuiStateMachineSm {

class OperatorDependentState : public TelInitGuiStateMachineState {
public:
	__attribute__((noinline)) OperatorDependentState(const char *name, int stateId)
		: TelInitGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelInitGuiStateMachineContext &context);
	virtual void OperatorDependentProcNG(TelInitGuiStateMachineContext &context);
	virtual void OperatorDependentProcOK(TelInitGuiStateMachineContext &context);
	virtual void RetryPinPukAuth(TelInitGuiStateMachineContext &context);
};

class PinPukAuthState : public TelInitGuiStateMachineState {
public:
	__attribute__((noinline)) PinPukAuthState(const char *name, int stateId)
		: TelInitGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelInitGuiStateMachineContext &context);
	virtual void PinPukAuthProcNG(TelInitGuiStateMachineContext &context);
	virtual void PinPukAuthProcOK(TelInitGuiStateMachineContext &context);
};

class TermState : public TelInitGuiStateMachineState {
public:
	__attribute__((noinline)) TermState(const char *name, int stateId)
		: TelInitGuiStateMachineState(name, stateId)
	{
	}

	virtual void Entry(TelInitGuiStateMachineContext &context);
};

InitState Init("TelInitGuiStateMachineSm::Init", 0);
OperatorDependentState OperatorDependent("TelInitGuiStateMachineSm::OperatorDependent", 1);
PinPukAuthState PinPukAuth("TelInitGuiStateMachineSm::PinPukAuth", 2);
TermState Term("TelInitGuiStateMachineSm::Term", 3);

void InitState::Run(TelInitGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(PinPukAuth);
	context.getState().Entry(context);
}

void PinPukAuthState::Entry(TelInitGuiStateMachineContext &context)
{
	context.getOwner().PinPukAuthProc();
}

void PinPukAuthState::PinPukAuthProcNG(TelInitGuiStateMachineContext &context)
{
	(void)context;
}

void PinPukAuthState::PinPukAuthProcOK(TelInitGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(OperatorDependent);
	context.getState().Entry(context);
}

void OperatorDependentState::Entry(TelInitGuiStateMachineContext &context)
{
	context.getOwner().OperatorDependentProc();
}

void OperatorDependentState::OperatorDependentProcNG(TelInitGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Term);
	context.getState().Entry(context);
}

void OperatorDependentState::OperatorDependentProcOK(TelInitGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(Term);
	context.getState().Entry(context);
}

void OperatorDependentState::RetryPinPukAuth(TelInitGuiStateMachineContext &context)
{
	context.getState().Exit(context);
	context.setState(PinPukAuth);
	context.getState().Entry(context);
}

void TermState::Entry(TelInitGuiStateMachineContext &context)
{
	context.getOwner().TerminateProc();
}

} /* namespace TelInitGuiStateMachineSm */
} /* namespace initial_check */
} /* namespace telephony */
