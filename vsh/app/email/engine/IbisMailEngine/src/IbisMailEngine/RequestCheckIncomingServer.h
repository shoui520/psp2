#pragma once

#include "EventRequest.h"
#include "../Protocol/Socket.h"
#include "../Utility/StringBase.h"

class ProtocolBase;

class RequestCheckIncomingServer : public EventRequest, public SocketEventListener {
public:
	explicit RequestCheckIncomingServer(int sequenceId);
	virtual ~RequestCheckIncomingServer();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel();
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	void SetHostName(const char *value, int length) { m_hostName = new StringBase(value, length); }
	void SetUserId(const char *value) { m_userId = new StringBase(value, -1); }
	void SetPassword(const char *value) { m_password = new StringBase(value, -1); }
	void SetAddress(const char *value) { m_address = new StringBase(value, -1); }

	int m_type;
	StringBase *m_hostName;
	int m_port;
	StringBase *m_userId;
	StringBase *m_password;
	StringBase *m_address;
	int m_useSSL;
	int m_authType;

private:
	int ConnectPop3();
	bool CheckPop3(EventListener *listener);
	int ConnectImap();
	bool CheckImap(EventListener *listener);

	ProtocolBase *m_protocol;
	EventListener *m_listener;
	int m_error;
};
