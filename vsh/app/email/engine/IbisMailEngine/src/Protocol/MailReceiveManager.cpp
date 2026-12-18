#include "MailReceiveManager.h"
#include "ImapProtocol.h"
#include "Pop3Protocol.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Mutex.h"
#include "../Utility/StringBase.h"

MailReceiveManager::MailReceiveManager()
{
	m_serverMessage = NULL;
	m_accountId = -1;
	m_protocolType = -1;
	m_protocol = NULL;
}

int MailReceiveManager::Disconnect()
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (m_protocol) {
		m_protocol->Quit();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
		if (m_serverMessage)
			delete m_serverMessage;
		m_serverMessage = NULL;
		m_accountId = -1;
		m_protocolType = -1;
		m_protocol = NULL;
	}
	return 0;
}

MailReceiveManager::~MailReceiveManager()
{
	Disconnect();
}

StringBase *MailReceiveManager::GetServerMessage() const
{
	return m_serverMessage;
}

int MailReceiveManager::Connect(int accountId, const char *host, int protocolType, int port,
				const char *user, const char *password, const char *pathPrefix,
				int useSsl, int useStartTls, int authType,
				SocketEventListener *listener)
{
	switch (protocolType) {
	case 0:
		m_protocol = new ImapProtocol(host, port, user, password, pathPrefix);
		break;
	case 1:
		m_protocol = new Pop3Protocol(host, port, user, password);
		break;
	default:
		return 0x80106A03;
	}
	if (m_protocol == NULL)
		return 0x80106A04;

	if (useSsl == 1)
		m_protocol->m_securityType = 2;
	else
		m_protocol->m_securityType = useStartTls ? 1 : 0;

	switch (authType) {
	case 1:
		m_protocol->m_authType = 1;
		break;
	case 2:
		m_protocol->m_authType = 2;
		break;
	case 3:
		m_protocol->m_authType = 3;
		break;
	case 4:
		if (protocolType == 0)
			return 0x80106A03;
		m_protocol->m_authType = 4;
		break;
	case 5:
		m_protocol->m_authType = 5;
		break;
	case 6:
		if (protocolType == 0)
			return 0x80106A03;
		m_protocol->m_authType = 6;
		break;
	default:
		return 0x80106A03;
	}

	int ret = m_protocol->Connect(listener, 300000000, 30000000, 0, 0);
	if (ret != 0) {
		SaveServerMessage();
		return ret;
	}
	if (listener)
		listener->OnSocketEvent(3);
	int authResult = 0;
	ret = m_protocol->Authenticate(&authResult);
	if (ret != 0) {
		SaveServerMessage();
		m_protocol->Quit();
		m_protocol->Disconnect();
		m_accountId = -1;
		m_protocolType = -1;
		return ret;
	}
	m_accountId = accountId;
	m_protocolType = protocolType;
	return 0;
}
