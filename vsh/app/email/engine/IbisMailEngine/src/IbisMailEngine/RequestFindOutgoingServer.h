#pragma once

#include "EventRequest.h"
#include "../Protocol/Socket.h"
#include "../Utility/StringBase.h"

class ProtocolBase;

class RequestFindOutgoingServer : public EventRequest, public SocketEventListener {
public:
	explicit RequestFindOutgoingServer(int sequenceId);
	virtual ~RequestFindOutgoingServer();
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
	void SetIncomingHostName(const char *value)
	{
		if (m_incomingHostName) {
			delete m_incomingHostName;
			m_incomingHostName = NULL;
		}
		m_incomingHostName = new StringBase(value, -1);
	}
	void SetIncomingUserId(const char *value)
	{
		if (m_incomingUserId) {
			delete m_incomingUserId;
			m_incomingUserId = NULL;
		}
		m_incomingUserId = new StringBase(value, -1);
	}
	void SetIncomingPassword(const char *value)
	{
		if (m_incomingPassword) {
			delete m_incomingPassword;
			m_incomingPassword = NULL;
		}
		m_incomingPassword = new StringBase(value, -1);
	}
	void SetIncomingAddress(const char *value)
	{
		if (m_incomingAddress) {
			delete m_incomingAddress;
			m_incomingAddress = NULL;
		}
		m_incomingAddress = new StringBase(value, -1);
	}

	StringBase *m_hostName;
	int m_port;
	StringBase *m_userId;
	StringBase *m_password;
	int m_useSSL;
	int m_reserved;
	int m_authType;
	int m_incomingType;
	StringBase *m_incomingHostName;
	int m_incomingPort;
	StringBase *m_incomingUserId;
	StringBase *m_incomingPassword;
	StringBase *m_incomingAddress;
	int m_incomingUseSSL;
	int m_incomingReserved;
	int m_incomingAuthType;

private:
	int ConnectSmtp();
	int CheckSmtp(EventListener *listener, bool *outConnectFailed);
	int ConnectPop3();
	int CheckPop3(EventListener *listener);
	int ConnectImap();
	int CheckImap(EventListener *listener);
	int FindServer(EventListener *listener);
	int FindStartTlsServer(EventListener *listener);
	int FindSslServer(EventListener *listener);

	ProtocolBase *m_protocol;
	EventListener *m_listener;
	int m_error;

public:
	int m_useSecurePort;
};
