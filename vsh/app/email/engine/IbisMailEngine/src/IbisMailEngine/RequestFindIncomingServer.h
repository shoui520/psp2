#pragma once

#include "EventRequest.h"
#include "../Protocol/Socket.h"
#include "../Utility/StringBase.h"

class ProtocolBase;

class RequestFindIncomingServer : public EventRequest, public SocketEventListener {
public:
	explicit RequestFindIncomingServer(int sequenceId);
	virtual ~RequestFindIncomingServer();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel();
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	void SetHostName(const char *value)
	{
		if (m_hostName) {
			delete m_hostName;
			m_hostName = NULL;
		}
		m_hostName = new StringBase(value, -1);
	}
	void SetUserId(const char *value)
	{
		if (m_userId) {
			delete m_userId;
			m_userId = NULL;
		}
		m_userId = new StringBase(value, -1);
	}
	void SetPassword(const char *value)
	{
		if (m_password) {
			delete m_password;
			m_password = NULL;
		}
		m_password = new StringBase(value, -1);
	}
	void SetAddress(const char *value)
	{
		if (m_address) {
			delete m_address;
			m_address = NULL;
		}
		m_address = new StringBase(value, -1);
	}

	int m_type;
	StringBase *m_hostName;
	int m_port;
	StringBase *m_userId;
	StringBase *m_password;
	StringBase *m_address;
	int m_useSSL;
	int m_authType;
	int m_useSecurePort;

private:
	void NotifyServerFound(EventListener *listener);
	int ConnectPop3();
	int FindPop3Server(EventListener *listener);
	int FindPop3SslServer(EventListener *listener);
	int ConnectImap();
	int FindImapServer(EventListener *listener);
	int FindImapSslServer(EventListener *listener);

	EventListener *m_listener;
	int m_error;
	ProtocolBase *m_protocol;
};
