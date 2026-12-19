#include "RequestFindIncomingServer.h"
#include "../Data/Account.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/Pop3Protocol.h"
#include "../Protocol/ProtocolBase.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestFindIncomingServer.cpp")

RequestFindIncomingServer::RequestFindIncomingServer(int sequenceId)
	: EventRequest(sequenceId, 110, 116)
{
	m_type = 0;
	m_hostName = NULL;
	m_port = 0;
	m_userId = NULL;
	m_password = NULL;
	m_address = NULL;
	m_useSSL = 0;
	m_authType = 5;
	m_useSecurePort = 0;
	m_listener = NULL;
	m_error = 0;
	m_protocol = NULL;
}

void RequestFindIncomingServer::ClearParameter()
{
	if (m_hostName) {
		delete m_hostName;
		m_hostName = NULL;
	}
	if (m_userId) {
		delete m_userId;
		m_userId = NULL;
	}
	if (m_password) {
		delete m_password;
		m_password = NULL;
	}
	if (m_protocol) {
		delete m_protocol;
		m_protocol = NULL;
	}
	if (m_address) {
		delete m_address;
		m_address = NULL;
	}
}

RequestFindIncomingServer::~RequestFindIncomingServer()
{
	ClearParameter();
}

void RequestFindIncomingServer::NotifyServerFound(EventListener *listener)
{
	EmailAccount *account = new EmailAccount();
	switch (m_type) {
	case 0:
	case 1:
		account->type = m_type;
		break;
	default:
		account->type = -1;
		break;
	}
	account->SetHostName(m_hostName->GetString());
	account->port = m_port;
	account->SetUserId(m_userId->GetString());
	account->SetPassword(m_password->GetString());
	switch (m_useSSL) {
	case 0:
	case 1:
	case 2:
		account->useSSL = m_useSSL;
		break;
	default:
		account->useSSL = -1;
		break;
	}
	switch (m_authType) {
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
		account->authType = m_authType;
		break;
	default:
		account->authType = -1;
		break;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), account);
}

int RequestFindIncomingServer::ConnectImap()
{
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	if (m_address)
		m_protocol = new ImapProtocol(m_hostName->GetString(), m_port, m_userId->GetString(),
					      m_password->GetString(), m_address->GetString());
	else
		m_protocol = new ImapProtocol(m_hostName->GetString(), m_port, m_userId->GetString(),
					      m_password->GetString());
	if (m_protocol == NULL) {
		m_error = 0x80106A16;
		return 0x80106A16;
	}
	switch (m_useSSL) {
	case 0:
		m_protocol->m_securityType = 0;
		break;
	case 1:
		m_protocol->m_securityType = 2;
		break;
	case 2:
		m_protocol->m_securityType = 1;
		break;
	}
	switch (m_authType) {
	case 5:
		m_protocol->m_authType = 5;
		break;
	case 3:
		m_protocol->m_authType = 3;
		break;
	case 2:
		m_protocol->m_authType = 2;
		break;
	case 1:
		m_protocol->m_authType = 1;
		break;
	}
	int ret = m_protocol->Connect(this, 15000000, 15000000, 1000000, 5);
	if (ret != 0)
		m_error = ret;
	return ret;
}

int RequestFindIncomingServer::FindImapSslServer(EventListener *listener)
{
	int stage = 0;
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	m_port = 993;
	m_useSSL = 1;
	m_authType = 3;
	int ret = ConnectImap();
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (ret != 0)
		return 2;
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			protocol->OnBeforeStartTls();
			authenticated = true;
		}
	}
	if (!authenticated) {
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		switch (stage) {
		case 0:
			break;
		case 1:
			if (m_error != 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
							  NULL, REQUEST_SOURCE, 207);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
							  NULL, REQUEST_SOURCE, 209);
			}
			return 1;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
						  NULL, REQUEST_SOURCE, 214);
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 2;
		ret = ConnectImap();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 235);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error != 0) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 249);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  NULL, REQUEST_SOURCE, 251);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 256);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 1;
		ret = ConnectImap();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 277);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error != 0) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 291);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  NULL, REQUEST_SOURCE, 293);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 298);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 5;
		ret = ConnectImap();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 319);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			if (m_protocol->GetServerMessage() != NULL) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A11, 0,
							  m_protocol->GetServerMessage(), REQUEST_SOURCE, 328);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A11, 0,
							  NULL, REQUEST_SOURCE, 330);
			}
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	NotifyServerFound(listener);
	return 0;
}

int RequestFindIncomingServer::FindImapServer(EventListener *listener)
{
	int stage = 0;
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	m_port = 143;
	m_useSSL = 0;
	m_authType = 3;
	int ret = ConnectImap();
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 369);
		return 1;
	}
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			protocol->OnBeforeStartTls();
			authenticated = true;
		}
	}
	if (!authenticated) {
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		switch (stage) {
		case 0:
			break;
		case 1:
			if (m_error != 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
							  NULL, REQUEST_SOURCE, 383);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
							  NULL, REQUEST_SOURCE, 385);
			}
			return 1;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
						  NULL, REQUEST_SOURCE, 390);
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 2;
		ret = ConnectImap();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 411);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error != 0) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 425);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  NULL, REQUEST_SOURCE, 427);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 432);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 1;
		ret = ConnectImap();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 453);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error != 0) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 467);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  NULL, REQUEST_SOURCE, 469);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 474);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 5;
		ret = ConnectImap();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 495);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			if (m_protocol->GetServerMessage() != NULL) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A11, 0,
							  m_protocol->GetServerMessage(), REQUEST_SOURCE, 504);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A11, 0,
							  NULL, REQUEST_SOURCE, 506);
			}
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	NotifyServerFound(listener);
	return 0;
}

int RequestFindIncomingServer::ConnectPop3()
{
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	m_protocol = new Pop3Protocol(m_hostName->GetString(), m_port, m_userId->GetString(),
				      m_password->GetString());
	if (m_protocol == NULL) {
		m_error = 0x80106A16;
		return 0x80106A16;
	}
	switch (m_useSSL) {
	case 0:
		m_protocol->m_securityType = 0;
		break;
	case 1:
		m_protocol->m_securityType = 2;
		break;
	case 2:
		m_protocol->m_securityType = 1;
		break;
	}
	switch (m_authType) {
	case 6:
		m_protocol->m_authType = 6;
		break;
	case 4:
		m_protocol->m_authType = 4;
		break;
	case 3:
		m_protocol->m_authType = 3;
		break;
	case 2:
		m_protocol->m_authType = 2;
		break;
	}
	int ret = m_protocol->Connect(this, 15000000, 15000000, 1000000, 5);
	if (ret != 0)
		m_error = ret;
	return ret;
}

int RequestFindIncomingServer::FindPop3SslServer(EventListener *listener)
{
	int stage = 0;
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	m_port = 995;
	m_useSSL = 1;
	m_authType = 3;
	int ret = ConnectPop3();
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (ret != 0)
		return 2;
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			protocol->OnBeforeStartTls();
			authenticated = true;
		}
	}
	if (!authenticated) {
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		switch (stage) {
		case 0:
			break;
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
							  m_protocol->GetServerMessage(), REQUEST_SOURCE, 559);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
							  NULL, REQUEST_SOURCE, 561);
			}
			return 1;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
						  NULL, REQUEST_SOURCE, 566);
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 2;
		ret = ConnectPop3();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 587);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error == 0x80106A18) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  m_protocol->GetServerMessage(), REQUEST_SOURCE, 601);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 603);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 608);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 4;
		ret = ConnectPop3();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 629);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error == 0x80106A18) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  m_protocol->GetServerMessage(), REQUEST_SOURCE, 643);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 645);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 650);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 6;
		ret = ConnectPop3();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 671);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
							  m_protocol->GetServerMessage(), REQUEST_SOURCE, 680);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
							  NULL, REQUEST_SOURCE, 682);
			}
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	NotifyServerFound(listener);
	return 0;
}

int RequestFindIncomingServer::FindPop3Server(EventListener *listener)
{
	int stage = 0;
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	m_port = 110;
	m_useSSL = 0;
	m_authType = 3;
	int ret = ConnectPop3();
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 721);
		return 1;
	}
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			protocol->OnBeforeStartTls();
			authenticated = true;
		}
	}
	if (!authenticated) {
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		switch (stage) {
		case 0:
			break;
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
							  m_protocol->GetServerMessage(), REQUEST_SOURCE, 735);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
							  NULL, REQUEST_SOURCE, 737);
			}
			return 1;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
						  NULL, REQUEST_SOURCE, 742);
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 2;
		ret = ConnectPop3();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 763);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error == 0x80106A18) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  m_protocol->GetServerMessage(), REQUEST_SOURCE, 777);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 779);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 784);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 4;
		ret = ConnectPop3();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 805);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			switch (stage) {
			case 0:
				break;
			case 1:
				if (m_error == 0x80106A18) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
								  m_protocol->GetServerMessage(), REQUEST_SOURCE, 819);
				} else {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
								  NULL, REQUEST_SOURCE, 821);
				}
				return 1;
			default:
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A01, 0,
							  NULL, REQUEST_SOURCE, 826);
				return 1;
			}
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	if (!authenticated) {
		m_authType = 6;
		ret = ConnectPop3();
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 847);
			return 1;
		}
		protocol = m_protocol;
		if (protocol) {
			OnSocketEvent(3);
			m_error = protocol->Authenticate(&stage);
			if (m_error == 0) {
				protocol->OnBeforeStartTls();
				authenticated = true;
			}
		}
		if (!authenticated) {
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A18, 0,
							  m_protocol->GetServerMessage(), REQUEST_SOURCE, 856);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0,
							  NULL, REQUEST_SOURCE, 858);
			}
			return 1;
		}
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 1;
	}
	NotifyServerFound(listener);
	return 0;
}

bool RequestFindIncomingServer::Execute(EventListener *listener)
{
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;
	int ret = 0;
	m_listener = listener;
	if (m_type == 0) {
		if (m_useSecurePort) {
			ret = FindImapSslServer(listener);
			if (m_protocol) {
				m_protocol->Quit();
				m_protocol->Disconnect();
				if (m_protocol) {
					delete m_protocol;
					m_protocol = NULL;
				}
			}
			if (ret == 0)
				return true;
			if (ret == 1)
				return false;
		}
		ret = FindImapServer(listener);
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (ret == 0)
			return true;
		if (ret == 1)
			return false;
	}
	if (m_type == 1) {
		if (m_useSecurePort) {
			ret = FindPop3SslServer(listener);
			if (m_protocol) {
				m_protocol->Quit();
				m_protocol->Disconnect();
				if (m_protocol) {
					delete m_protocol;
					m_protocol = NULL;
				}
			}
			if (ret == 0)
				return true;
			if (ret == 1)
				return false;
		}
		ret = FindPop3Server(listener);
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (ret == 0)
			return true;
		if (ret == 1)
			return false;
	}
	return ret != 0;
}

void RequestFindIncomingServer::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 112, NULL);
		break;
	case 1:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 113, NULL);
		break;
	case 2:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 114, NULL);
		break;
	case 3:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 115, NULL);
		break;
	}
}

void RequestFindIncomingServer::OnCancel()
{
	if (m_protocol)
		m_protocol->Cancel();
}

bool RequestFindIncomingServer::CheckParameter(EventListener *listener)
{
	if (listener)
		listener->OnSuccess(m_eventRequest, 111, NULL);
	int invalid = 0;
	if (m_type < 0 || m_type > 1)
		invalid = 1;
	if (m_hostName == NULL)
		invalid |= 2;
	else if (m_hostName->GetLength() == 0)
		invalid |= 2;
	else if (!IsPrintableAsciiString(m_hostName))
		invalid |= 2;
	if (m_userId == NULL)
		invalid |= 4;
	else if (m_userId->GetLength() == 0)
		invalid |= 4;
	else if (!IsPrintableAsciiString(m_userId))
		invalid |= 4;
	if (m_password == NULL)
		invalid |= 8;
	else if (m_password->GetLength() == 0)
		invalid |= 8;
	else if (!IsPrintableAsciiString(m_password))
		invalid |= 8;
	if (m_useSecurePort != 0 && m_useSecurePort != 1)
		invalid |= 0x10;
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A03, invalid, NULL,
				  REQUEST_SOURCE, 954);
	return true;
}
