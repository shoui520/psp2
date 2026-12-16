#ifndef GAIKAI_CLIENT_TEST_CONNECTION_FSM_H
#define GAIKAI_CLIENT_TEST_CONNECTION_FSM_H

#include "ClientFsmBase.h"
#include "HttpStateBase.h"

#include <string>

class TestConnectionInitState : public ClientFsmState {
public:
	TestConnectionInitState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	static bool checkOptionSet(ConfigValueBase *opt, std::string &missingOut);
	static bool validateRequiredOptions(ClientConfig &cfg, std::string &missingOut);
};

class StreamTestAuthorizeState : public HttpStateBase {
public:
	StreamTestAuthorizeState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class ReportConnectionTestState : public HttpStateBase {
public:
	ReportConnectionTestState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class TestConnectionFsm : public ClientFsmBase {
public:
	TestConnectionFsm(SessionInfo *session, EventMgr *eventMgr);
	virtual ~TestConnectionFsm();

	virtual void init(ClientEventListener *listener, ClientConfig *config);
	virtual void start();

private:
	static void *transitionThreadProc(void *arg);

	StringGuard *m_nextGuard;
	StringGuard *m_cancelGuard;
	StringGuard *m_errorGuard;
	StringGuard *m_pollGuard;
	StringGuard *m_simulationGuard;
};

#endif
