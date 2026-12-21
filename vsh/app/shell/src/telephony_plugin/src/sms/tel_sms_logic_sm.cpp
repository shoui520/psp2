/*
 * tel_sms_logic_sm.cpp: SMC state machine for TelSmsLogicMediator
 * (3.650.011-CEX: 0x812530B0..0x812533B3, 0x8142CA3C..0x8142CAEF).
 */
#include <stddef.h>
#include <scetypes.h>
#include "../tel_internal.h"

namespace telephony {

/* Default state handlers (0x812530B0) */
void TelSmsLogicMediatorState::InitializeFinished(TelSmsLogicMediatorContext &context)
{
	Default(context);
}

void TelSmsLogicMediatorState::ReceiveSmsFailed(TelSmsLogicMediatorContext &context)
{
	Default(context);
}

void TelSmsLogicMediatorState::ReceiveSmsRequest(TelSmsLogicMediatorContext &context)
{
	Default(context);
}

void TelSmsLogicMediatorState::ReceiveSmsSucceeded(TelSmsLogicMediatorContext &context)
{
	Default(context);
}

void TelSmsLogicMediatorState::ResendSmsFailed(TelSmsLogicMediatorContext &context,
					       const TelSmsMessageId &messageId)
{
	(void)messageId;
	Default(context);
}

void TelSmsLogicMediatorState::ResendSmsRequest(TelSmsLogicMediatorContext &context,
						const TelSmsMessageId &messageId)
{
	(void)messageId;
	Default(context);
}

void TelSmsLogicMediatorState::ResendSmsSucceeded(TelSmsLogicMediatorContext &context,
						  const TelSmsMessageId &messageId)
{
	(void)messageId;
	Default(context);
}

void TelSmsLogicMediatorState::SendSmsFailed(TelSmsLogicMediatorContext &context,
					     const TelSmsMessageId &messageId)
{
	(void)messageId;
	Default(context);
}

void TelSmsLogicMediatorState::SendSmsRequest(TelSmsLogicMediatorContext &context,
					      const TelSmsMessageId &messageId)
{
	(void)messageId;
	Default(context);
}

void TelSmsLogicMediatorState::SendSmsSucceeded(TelSmsLogicMediatorContext &context,
						const TelSmsMessageId &messageId)
{
	(void)messageId;
	Default(context);
}

namespace {

class TelSmsMediatorIdleState : public TelSmsLogicMediatorState {
public:
	TelSmsMediatorIdleState(const char *name, int stateId)
		: TelSmsLogicMediatorState(name, stateId)
	{
	}
	virtual void ReceiveSmsRequest(TelSmsLogicMediatorContext &context);
	virtual void ResendSmsRequest(TelSmsLogicMediatorContext &context,
				      const TelSmsMessageId &messageId);
	virtual void SendSmsRequest(TelSmsLogicMediatorContext &context,
				    const TelSmsMessageId &messageId);
};

class TelSmsMediatorInitialState : public TelSmsLogicMediatorState {
public:
	TelSmsMediatorInitialState(const char *name, int stateId)
		: TelSmsLogicMediatorState(name, stateId)
	{
	}
	virtual void InitializeFinished(TelSmsLogicMediatorContext &context);
};

class TelSmsMediatorReceivingState : public TelSmsLogicMediatorState {
public:
	TelSmsMediatorReceivingState(const char *name, int stateId)
		: TelSmsLogicMediatorState(name, stateId)
	{
	}
	virtual void Entry(TelSmsLogicMediatorContext &context);
	virtual void ReceiveSmsFailed(TelSmsLogicMediatorContext &context);
	virtual void ReceiveSmsRequest(TelSmsLogicMediatorContext &context);
	virtual void ReceiveSmsSucceeded(TelSmsLogicMediatorContext &context);
};

class TelSmsMediatorResendingState : public TelSmsLogicMediatorState {
public:
	TelSmsMediatorResendingState(const char *name, int stateId)
		: TelSmsLogicMediatorState(name, stateId)
	{
	}
	virtual void Entry(TelSmsLogicMediatorContext &context);
	virtual void ResendSmsFailed(TelSmsLogicMediatorContext &context,
				     const TelSmsMessageId &messageId);
	virtual void ResendSmsSucceeded(TelSmsLogicMediatorContext &context,
					const TelSmsMessageId &messageId);
};

class TelSmsMediatorSendingState : public TelSmsLogicMediatorState {
public:
	TelSmsMediatorSendingState(const char *name, int stateId)
		: TelSmsLogicMediatorState(name, stateId)
	{
	}
	virtual void Entry(TelSmsLogicMediatorContext &context);
	virtual void SendSmsFailed(TelSmsLogicMediatorContext &context,
				   const TelSmsMessageId &messageId);
	virtual void SendSmsSucceeded(TelSmsLogicMediatorContext &context,
				      const TelSmsMessageId &messageId);
};

static TelSmsMediatorIdleState g_idleState("TelSmsLogicMediatorSm::Idle", 0);
static TelSmsMediatorInitialState g_initialState("TelSmsLogicMediatorSm::Initial", 1);
static TelSmsMediatorReceivingState g_receivingState("TelSmsLogicMediatorSm::Receiving", 2);
static TelSmsMediatorResendingState g_resendingState("TelSmsLogicMediatorSm::Resending", 3);
static TelSmsMediatorSendingState g_sendingState("TelSmsLogicMediatorSm::Sending", 4);

/* Idle transitions (0x812530BC..0x81253147) */
void TelSmsMediatorIdleState::ReceiveSmsRequest(TelSmsLogicMediatorContext &context)
{
	context.getState().Exit(context);
	context.setState(g_receivingState);
	context.getState().Entry(context);
}

void TelSmsMediatorIdleState::ResendSmsRequest(TelSmsLogicMediatorContext &context,
					       const TelSmsMessageId &messageId)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.SetCurrentMessageId(messageId);
	context.setState(g_resendingState);
	context.getState().Entry(context);
}

void TelSmsMediatorIdleState::SendSmsRequest(TelSmsLogicMediatorContext &context,
					     const TelSmsMessageId &messageId)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.SetCurrentMessageId(messageId);
	context.setState(g_sendingState);
	context.getState().Entry(context);
}

/* Initial transitions (0x81253148..0x81253167) */
void TelSmsMediatorInitialState::InitializeFinished(TelSmsLogicMediatorContext &context)
{
	context.getState().Exit(context);
	context.setState(g_idleState);
	context.getState().Entry(context);
}

/* Receiving transitions (0x81253168..0x812531D7) */
void TelSmsMediatorReceivingState::Entry(TelSmsLogicMediatorContext &context)
{
	context.getOwner().ExecuteReceive();
}

void TelSmsMediatorReceivingState::ReceiveSmsFailed(TelSmsLogicMediatorContext &context)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.OnReceiveFailed();
	context.setState(g_idleState);
	context.getState().Entry(context);
}

void TelSmsMediatorReceivingState::ReceiveSmsRequest(TelSmsLogicMediatorContext &context)
{
	context.getOwner().ExecuteReceive();
}

void TelSmsMediatorReceivingState::ReceiveSmsSucceeded(TelSmsLogicMediatorContext &context)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.OnReceiveSucceeded();
	context.setState(g_idleState);
	context.getState().Entry(context);
}

/* Resending transitions (0x812531D8..0x8125325B) */
void TelSmsMediatorResendingState::Entry(TelSmsLogicMediatorContext &context)
{
	TelSmsLogicAction &owner = context.getOwner();
	owner.ExecuteResend(owner.GetCurrentMessageId());
}

void TelSmsMediatorResendingState::ResendSmsFailed(TelSmsLogicMediatorContext &context,
						   const TelSmsMessageId &messageId)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.OnResendFailed(messageId);
	context.setState(g_idleState);
	context.getState().Entry(context);
}

void TelSmsMediatorResendingState::ResendSmsSucceeded(TelSmsLogicMediatorContext &context,
						      const TelSmsMessageId &messageId)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.OnResendSucceeded(messageId);
	context.setState(g_idleState);
	context.getState().Entry(context);
}

/* Sending transitions (0x8125325C..0x812532DF) */
void TelSmsMediatorSendingState::Entry(TelSmsLogicMediatorContext &context)
{
	TelSmsLogicAction &owner = context.getOwner();
	owner.ExecuteSend(owner.GetCurrentMessageId());
}

void TelSmsMediatorSendingState::SendSmsFailed(TelSmsLogicMediatorContext &context,
					       const TelSmsMessageId &messageId)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.OnSendFailed(messageId);
	context.setState(g_idleState);
	context.getState().Entry(context);
}

void TelSmsMediatorSendingState::SendSmsSucceeded(TelSmsLogicMediatorContext &context,
						  const TelSmsMessageId &messageId)
{
	TelSmsLogicAction &owner = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	owner.OnSendSucceeded(messageId);
	context.setState(g_idleState);
	context.getState().Entry(context);
}

} /* namespace */

TelSmsLogicMediatorState &g_telSmsMediatorInitialState = g_initialState;

void TelSmsLogicMediatorContext::enterStartState()
{
	getState().Entry(*this);
}

} /* namespace telephony */
