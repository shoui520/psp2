#ifndef GAIKAI_CLIENT_REQUEST_CLIENT_ID_FSM_H
#define GAIKAI_CLIENT_REQUEST_CLIENT_ID_FSM_H

#include "ClientFsmBase.h"

#include <string>

class RequestClientIdInitState : public ClientFsmState {
public:
	RequestClientIdInitState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	static bool checkOptionSet(ConfigValueBase *opt, std::string &missingOut);
	static bool validateRequiredOptions(ClientConfig &cfg, std::string &missingOut);
};

class RequestClientIdFsm : public ClientFsmBase {
public:
	RequestClientIdFsm(SessionInfo *session, EventMgr *eventMgr);
	virtual ~RequestClientIdFsm();

	virtual void init(ClientEventListener *listener, ClientConfig *config);
	virtual void start();

private:
	static void *transitionThreadProc(void *arg);

	StringGuard *m_nextGuard;
	StringGuard *m_cancelGuard;
	StringGuard *m_errorGuard;
	StringGuard *m_doneGuard;
	StringGuard *m_simulationGuard;
};

#endif
