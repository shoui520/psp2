#ifndef GAIKAI_CLIENT_FORCE_LOGOUT_FSM_H
#define GAIKAI_CLIENT_FORCE_LOGOUT_FSM_H

#include "ClientFsmBase.h"

#include <string>

class ForceLogoutInitState : public ClientFsmState {
public:
	ForceLogoutInitState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class ForceLogoutFsm : public ClientFsmBase {
public:
	ForceLogoutFsm(SessionInfo *session, EventMgr *eventMgr);
	virtual ~ForceLogoutFsm();

	virtual void init(ClientEventListener *listener, ClientConfig *config);
	virtual void start();

private:
	static void *transitionThreadProc(void *arg);

	StringGuard *m_nextGuard;
	StringGuard *m_cancelGuard;
	StringGuard *m_errorGuard;
	StringGuard *m_pollGuard;
	StringGuard *m_doneGuard;
	StringGuard *m_simulationGuard;
};

#endif
