#ifndef GAIKAI_CLIENT_CLIENT_FSM_BASE_H
#define GAIKAI_CLIENT_CLIENT_FSM_BASE_H

#include "ClientConfig.h"
#include "ClientEventListener.h"
#include "EventMgr.h"
#include "FsmBase.h"
#include "SessionInfo.h"

#include <stdint.h>
#include <string>

class ClientFsmBase;

class ClientFsmState : public FsmState {
public:
	ClientFsmState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	ClientFsmBase *getClientFsm();
};

class ClientFsmBase : public FsmBase {
public:
	ClientFsmBase(SessionInfo *session, EventMgr *eventMgr);
	virtual ~ClientFsmBase();

	virtual void init(ClientEventListener *listener, ClientConfig *config) = 0;
	virtual void start() = 0;

	void sendEvent(uint32_t eventCode, const std::string &payload);
	void sendError(uint32_t eventCode, const std::string &payload);
	bool isActive() const;
	void setActive(bool active);

	ClientConfig *m_config;
	ClientEventListener *m_listener;
	SessionInfo *m_session;
	EventMgr *m_eventMgr;
	bool m_active;
};

#endif
