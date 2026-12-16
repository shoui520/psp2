#ifndef GAIKAI_CLIENT_REQUEST_GAME_FSM_H
#define GAIKAI_CLIENT_REQUEST_GAME_FSM_H

#include "ClientFsmBase.h"

#include <string>

class RequestGameInitState : public ClientFsmState {
public:
	RequestGameInitState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	static bool checkOptionSet(ConfigValueBase *opt, std::string &missingOut);
	static bool validateRequiredOptions(ClientConfig &cfg, std::string &missingOut);
};

class SlotCycleFsmState : public ClientFsmState {
public:
	SlotCycleFsmState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class RequestGameFsm : public ClientFsmBase {
public:
	RequestGameFsm(SessionInfo *session, EventMgr *eventMgr);
	virtual ~RequestGameFsm();

	virtual void init(ClientEventListener *listener, ClientConfig *config);
	virtual void start();

private:
	static void *transitionThreadProc(void *arg);

	StringGuard *m_nextGuard;
	StringGuard *m_nextCycleGuard;
	StringGuard *m_cancelGuard;
	StringGuard *m_errorGuard;
	StringGuard *m_pollGuard;
	StringGuard *m_doneGuard;
	StringGuard *m_simulationGuard;
};

#endif
