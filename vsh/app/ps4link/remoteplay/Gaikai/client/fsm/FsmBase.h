#ifndef GAIKAI_CLIENT_FSM_BASE_H
#define GAIKAI_CLIENT_FSM_BASE_H

#include "GaikaiQueue.h"
#include "GaikaiTimer.h"
#include "Thread.h"

#include <string>
#include <vector>

class FsmBase;

class FsmEvent {
public:
	explicit FsmEvent(const std::string &name);
	std::string getName() const;

	std::string m_name;
};

class StringGuard {
public:
	explicit StringGuard(const std::string &value);
	virtual ~StringGuard();

	virtual bool evaluate(const FsmEvent *event) const;
	virtual const std::string *getValue() const;

	std::string *m_value;
};

typedef StringGuard FsmGuard;

class FsmState {
public:
	FsmState(const std::string &name, FsmBase *fsm, bool isTerminal);
	virtual ~FsmState();

	virtual void process() = 0;
	virtual void enter();
	virtual void exit();
	virtual void abort();

	FsmBase *getFsm();
	std::string getName() const;
	bool isTerminal() const;

protected:
	static void *threadProc(void *arg);

	FsmBase *m_fsm;
	GaikaiThread *m_thread;
	bool m_abortRequested;
	double m_executionTime;
	std::string m_name;
	bool m_isTerminal;
};

struct FsmTransition {
	FsmState *from;
	FsmState *to;
	FsmGuard *guard;
};

class FsmBase {
public:
	FsmBase();
	virtual ~FsmBase();

	void pushEvent(FsmEvent *event);
	bool addState(FsmState *state, bool isStart);
	bool addTransition(FsmState *from, FsmState *to, FsmGuard *guard);
	FsmState *getCurrentState();
	void cancel();
	void runLoop();

	GaikaiStopwatch m_stopwatch;
	std::string m_name;
	GaikaiThread *m_thread;
	FsmState *m_currentState;
	std::vector<FsmState *> m_states;
	std::vector<FsmTransition *> m_transitions;
	GaikaiQueue<FsmEvent *> m_queue;
	bool m_stopRequested;
};

#endif
