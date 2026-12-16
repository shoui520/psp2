#include "ClientFsmBase.h"

#include <iostream>

ClientFsmState::ClientFsmState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: FsmState(name, fsm, isTerminal)
{
}

ClientFsmBase *ClientFsmState::getClientFsm()
{
	return static_cast<ClientFsmBase *>(m_fsm);
}

ClientFsmBase::ClientFsmBase(SessionInfo *session, EventMgr *eventMgr)
	: FsmBase()
	, m_config(0)
	, m_listener(0)
	, m_session(session)
	, m_eventMgr(eventMgr)
	, m_active(true)
{
}

ClientFsmBase::~ClientFsmBase()
{
}

void ClientFsmBase::sendEvent(uint32_t eventCode, const std::string &payload)
{
	if (m_eventMgr != 0)
		m_eventMgr->sendEventString(eventCode, payload);
	if (m_listener != 0)
		m_listener->onEvent(eventCode, payload);
}

void ClientFsmBase::sendError(uint32_t eventCode, const std::string &payload)
{
	if (m_eventMgr != 0)
		m_eventMgr->sendEventString(eventCode, payload);
	if (m_listener != 0)
		m_listener->onError(eventCode, payload);
}

bool ClientFsmBase::isActive() const
{
	return m_active;
}

void ClientFsmBase::setActive(bool active)
{
	m_active = active;
}
