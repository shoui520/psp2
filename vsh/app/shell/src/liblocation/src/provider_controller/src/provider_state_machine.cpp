/*
 * provider_state_machine.cpp: 5-state ProviderStateMachine and event handlers
 */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include "provider_internal.h"

class ProviderStateStop : public ProviderState {
public:
	virtual int HandleEvent(ProviderStateEvent *ev, ProviderStateMachine *sm)
	{
		return ev->OnStop(this, sm);
	}
	virtual int GetStateId() { return PROVIDER_STATE_STOP; }
};

class ProviderStateStarting : public ProviderState {
public:
	virtual int HandleEvent(ProviderStateEvent *ev, ProviderStateMachine *sm)
	{
		return ev->OnStarting(this, sm);
	}
	virtual int GetStateId() { return PROVIDER_STATE_STARTING; }
};

class ProviderStateRunning : public ProviderState {
public:
	virtual int HandleEvent(ProviderStateEvent *ev, ProviderStateMachine *sm)
	{
		return ev->OnRunning(this, sm);
	}
	virtual int GetStateId() { return PROVIDER_STATE_RUNNING; }
};

class ProviderStateStopScheduled : public ProviderState {
public:
	virtual int HandleEvent(ProviderStateEvent *ev, ProviderStateMachine *sm)
	{
		return ev->OnStopScheduled(this, sm);
	}
	virtual int GetStateId() { return PROVIDER_STATE_STOP_SCHEDULED; }
};

class ProviderStateStopping : public ProviderState {
public:
	virtual int HandleEvent(ProviderStateEvent *ev, ProviderStateMachine *sm)
	{
		return ev->OnStopping(this, sm);
	}
	virtual int GetStateId() { return PROVIDER_STATE_STOPPING; }
};

static ProviderStateStop s_stateStop;
static ProviderStateStarting s_stateStarting;
static ProviderStateRunning s_stateRunning;
static ProviderStateStopScheduled s_stateStopScheduled;
static ProviderStateStopping s_stateStopping;

int ProviderEventStart::OnStop(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "START Event(STOP state)\n");
	return m_scheduler->ScheduleCommand(&g_providerStartCommand, 0);
}

int ProviderEventStart::OnStarting(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "START Event(STARTING state)\n");
	return m_scheduler->CancelCommand(1);
}

int ProviderEventStart::OnStopScheduled(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "START Event(STOP_SCHEDULED state)\n");
	int ret = m_scheduler->CancelCommand(1);

	if (ret == 0)
		return sm->ChangeState(PROVIDER_STATE_RUNNING);
	return ret;
}

int ProviderEventStart::OnStopping(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "START Event(STOPPING state)\n");
	return m_scheduler->ScheduleCommand(&g_providerStartCommand, 0);
}

int ProviderEventExec::OnStop(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "EXEC Event(STOP state)\n");
	return sm->ChangeState(PROVIDER_STATE_STARTING);
}

int ProviderEventExec::OnStopScheduled(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "EXEC Event(STOP_SCHEDULED state)\n");
	return sm->ChangeState(PROVIDER_STATE_STOPPING);
}

int ProviderEventStop::OnStop(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "STOP Event(STOP state)\n");
	return m_scheduler->CancelCommand(0);
}

int ProviderEventStop::OnStarting(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "STOP Event(STARTING state)\n");
	return m_scheduler->ScheduleCommand(&g_providerStopCommand, m_delayMs);
}

int ProviderEventStop::OnRunning(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "STOP Event(RUNNING state)\n");
	int ret = m_scheduler->ScheduleCommand(&g_providerStopCommand, m_delayMs);

	if (ret == 0)
		return sm->ChangeState(PROVIDER_STATE_STOP_SCHEDULED);
	return ret;
}

int ProviderEventStop::OnStopping(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "STOP Event(STOPPING state)\n");
	return m_scheduler->CancelCommand(0);
}

int ProviderEventExecFinish::OnStarting(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "EXEC_FINISH Event(STARTING state)\n");
	ProviderCommand *pending = m_scheduler->PeekPendingCommand();

	if (pending != NULL && pending->m_type == 1)
		return sm->ChangeState(PROVIDER_STATE_STOP_SCHEDULED);
	return sm->ChangeState(PROVIDER_STATE_RUNNING);
}

int ProviderEventExecFinish::OnStopping(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "EXEC_FINISH Event(STOPPING state)\n");
	return sm->ChangeState(PROVIDER_STATE_STOP);
}

int ProviderEventPostpone::OnStarting(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "POSTPONE Event(STARTING state)\n");
	return m_scheduler->PostponeCommand(1, m_delayMs);
}

int ProviderEventPostpone::OnStopScheduled(ProviderState *state, ProviderStateMachine *sm)
{
	(void)state;
	(void)sm;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "POSTPONE Event(STOP_SCHEDULED state)\n");
	return m_scheduler->PostponeCommand(1, m_delayMs);
}

int ProviderStateMachine::ChangeState(int nextState)
{
	int ret = 0;

	switch (nextState) {
	case PROVIDER_STATE_STOP:
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "Changing to STOP state\n");
		m_currentState = &s_stateStop;
		break;
	case PROVIDER_STATE_STARTING:
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "Changing to STARTING state\n");
		m_currentState = &s_stateStarting;
		break;
	case PROVIDER_STATE_RUNNING:
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "Changing to RUNNING state\n");
		m_currentState = &s_stateRunning;
		break;
	case PROVIDER_STATE_STOP_SCHEDULED:
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "Changing to STOP_SCHEDULED state\n");
		m_currentState = &s_stateStopScheduled;
		break;
	case PROVIDER_STATE_STOPPING:
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "Changing to STOPPING state\n");
		m_currentState = &s_stateStopping;
		break;
	default:
		ret = SCE_LOCATION_ERROR_FATAL_ERROR;
		break;
	}
	return ret;
}

int ProviderStateMachine::InitState()
{
	m_currentState = &s_stateStop;
	return 0;
}

int ProviderStateMachine::TermState()
{
	m_currentState = NULL;
	return 0;
}
