#pragma once

#include "../Utility/Object.h"
#include "ProtocolBase.h"

class SocketEventListener;
class StringBase;

class MailReceiveManager : public IbisObject {
public:
	MailReceiveManager();
	virtual ~MailReceiveManager();

	int Disconnect();
	StringBase *GetServerMessage() const;
	int Connect(int accountId, const char *host, int protocolType, int port, const char *user,
		    const char *password, const char *pathPrefix, int useSsl, int useStartTls,
		    int authType, SocketEventListener *listener);

	int GetAccountId() const { return m_accountId; }
	int GetProtocolType() const { return m_protocolType; }
	bool IsConnected(int accountId) const
	{
		return m_accountId == accountId && m_protocol != NULL &&
		       m_protocol->m_socket != NULL && m_protocol->m_recvStopped != true;
	}

private:
	void SaveServerMessage()
	{
		if (m_protocol->GetServerMessage()) {
			if (m_serverMessage) {
				delete m_serverMessage;
				m_serverMessage = NULL;
			}
			m_serverMessage = new StringBase(m_protocol->GetServerMessage()->GetString(), -1);
		}
	}

	int m_accountId;
	int m_protocolType;
	ProtocolBase *m_protocol;
	StringBase *m_serverMessage;
};
