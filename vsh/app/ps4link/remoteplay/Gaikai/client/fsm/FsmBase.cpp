#include "FsmBase.h"

#include "GaikaiLog.h"

#include <iostream>

static GaikaiLog *s_fsmLogger = GaikaiLog::getLogger(8);

FsmEvent::FsmEvent(const std::string &name)
	: m_name(name)
{
}

std::string FsmEvent::getName() const
{
	return m_name;
}

StringGuard::StringGuard(const std::string &value)
	: m_value(new std::string(value))
{
}

StringGuard::~StringGuard()
{
	if (m_value != 0)
		delete m_value;
}

bool StringGuard::evaluate(const FsmEvent *event) const
{
	std::string lhs(*m_value);
	std::string rhs = event->getName();
	return lhs.compare(rhs) == 0;
}

const std::string *StringGuard::getValue() const
{
	return m_value;
}

FsmState::FsmState(const std::string &name, FsmBase *fsm, bool isTerminal)
	: m_fsm(fsm)
	, m_thread(0)
	, m_abortRequested(false)
	, m_executionTime(0.0)
	, m_name(name)
	, m_isTerminal(isTerminal)
{
}

FsmState::~FsmState()
{
	if (m_thread != 0) {
		m_abortRequested = true;
		m_thread->join();
		if (m_thread != 0)
			delete m_thread;
		m_thread = 0;
	}
}

void FsmState::enter()
{
	m_thread = new GaikaiThread(std::string("ProcThread"), 0, 0, 0x8000);
	m_thread->start(&FsmState::threadProc, this);
}

void FsmState::exit()
{
	if (m_thread != 0) {
		m_thread->join();
		if (m_thread != 0)
			delete m_thread;
		m_thread = 0;
	}
}

void FsmState::abort()
{
	m_abortRequested = true;
}

FsmBase *FsmState::getFsm()
{
	return m_fsm;
}

std::string FsmState::getName() const
{
	return m_name;
}

bool FsmState::isTerminal() const
{
	return m_isTerminal;
}

void *FsmState::threadProc(void *arg)
{
	static_cast<FsmState *>(arg)->process();
	return 0;
}

FsmBase::FsmBase()
	: m_stopwatch(GaikaiTimer::UNIT_MILLISECONDS, 0.0)
	, m_name("UnnamedProcess")
	, m_thread(0)
	, m_currentState(0)
	, m_states()
	, m_transitions()
	, m_queue(10)
	, m_stopRequested(false)
{
}

FsmBase::~FsmBase()
{
	m_stopRequested = true;
	if (m_thread != 0) {
		m_thread->join();
		if (m_thread != 0)
			delete m_thread;
		m_thread = 0;
	}
	m_currentState = 0;
	m_queue.close();
	while (!m_queue.empty()) {
		FsmEvent *ev = 0;
		if (m_queue.pop(&ev, 0) && ev != 0)
			delete ev;
	}
	for (std::vector<FsmTransition *>::iterator it = m_transitions.begin(); it != m_transitions.end(); ++it)
		delete *it;
	m_transitions.clear();
	for (std::vector<FsmState *>::iterator it = m_states.begin(); it != m_states.end(); ++it)
		delete *it;
	m_states.clear();
}

void FsmBase::pushEvent(FsmEvent *event)
{
	if (!m_stopRequested) {
		s_fsmLogger->debug("Adding new Transition %s", event->getName().c_str());
		m_queue.push(event);
	}
}

bool FsmBase::addState(FsmState *state, bool isStart)
{
	if (state == 0) {
		s_fsmLogger->error("newState is null");
		return false;
	}
	s_fsmLogger->debug("Adding State %s", state->getName().c_str());
	m_states.push_back(state);
	if (isStart) {
		if (m_currentState != 0) {
			s_fsmLogger->error("startState has already been set %s", state->getName().c_str());
			return false;
		}
		m_currentState = state;
	}
	return true;
}

bool FsmBase::addTransition(FsmState *from, FsmState *to, FsmGuard *guard)
{
	s_fsmLogger->debug(
		"Adding Transition %s->%s on %s",
		from->getName().c_str(),
		to->getName().c_str(),
		guard->getValue()->c_str());
	if (from == to)
		return false;

	bool hasFrom = false;
	bool hasTo = false;
	for (std::vector<FsmState *>::iterator it = m_states.begin(); it != m_states.end(); ++it) {
		if (*it == from)
			hasFrom = true;
		if (*it == to)
			hasTo = true;
	}
	if (!hasFrom || !hasTo)
		return false;

	FsmTransition *tr = new FsmTransition();
	tr->from = from;
	tr->to = to;
	tr->guard = guard;
	m_transitions.push_back(tr);
	return true;
}

FsmState *FsmBase::getCurrentState()
{
	return m_currentState;
}

void FsmBase::cancel()
{
	for (std::vector<FsmState *>::iterator it = m_states.begin(); it != m_states.end(); ++it)
		(*it)->abort();
	m_currentState->abort();
	pushEvent(new FsmEvent(std::string("cancel")));
}

void FsmBase::runLoop()
{
	while (!m_stopRequested) {
		FsmEvent *event = 0;
		if (m_queue.pop(&event, 500)) {
			s_fsmLogger->debug(
				"Attempting transition from State: %s using Guard: %s",
				m_currentState->getName().c_str(),
				event->getName().c_str());
			for (std::vector<FsmTransition *>::iterator it = m_transitions.begin(); it != m_transitions.end(); ++it) {
				if ((*it)->from == m_currentState && (*it)->guard->evaluate(event)) {
					s_fsmLogger->info(
						"Transitioning from %s to %s",
						(*it)->from->getName().c_str(),
						(*it)->to->getName().c_str());
					(*it)->from->exit();
					(*it)->to->enter();
					m_currentState = (*it)->to;
					break;
				}
			}
			delete event;
		} else if (m_currentState->isTerminal()) {
			break;
		}
	}
}
