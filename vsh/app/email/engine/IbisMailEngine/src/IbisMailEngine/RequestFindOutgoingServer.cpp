#include "RequestFindOutgoingServer.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/Pop3Protocol.h"
#include "../Protocol/ProtocolBase.h"
#include "../Protocol/SmtpProtocol.h"
#include "../Utility/StringBase.h"
#include "../Data/SmtpInfo.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestFindOutgoingServer.cpp")

RequestFindOutgoingServer::RequestFindOutgoingServer(int sequenceId)
	: EventRequest(sequenceId, 131, 137)
{
	m_hostName = NULL;
	m_port = 0;
	m_userId = NULL;
	m_password = NULL;
	m_useSSL = 0;
	m_reserved = 0;
	m_authType = 5;
	m_incomingType = 0;
	m_incomingHostName = NULL;
	m_incomingPort = 0;
	m_incomingUserId = NULL;
	m_incomingPassword = NULL;
	m_incomingAddress = NULL;
	m_incomingUseSSL = 0;
	m_incomingReserved = 0;
	m_incomingAuthType = 5;
	m_protocol = NULL;
	m_listener = NULL;
	m_useSecurePort = 0;
}

void RequestFindOutgoingServer::ClearParameter()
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
	if (m_incomingHostName) {
		delete m_incomingHostName;
		m_incomingHostName = NULL;
	}
	if (m_incomingUserId) {
		delete m_incomingUserId;
		m_incomingUserId = NULL;
	}
	if (m_incomingPassword) {
		delete m_incomingPassword;
		m_incomingPassword = NULL;
	}
	if (m_incomingAddress) {
		delete m_incomingAddress;
		m_incomingAddress = NULL;
	}
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
}

RequestFindOutgoingServer::~RequestFindOutgoingServer()
{
	ClearParameter();
}

int RequestFindOutgoingServer::ConnectSmtp()
{
	m_protocol = new SmtpProtocol(m_hostName->GetString(), m_port, m_userId->GetString(),
				      m_password->GetString());
	if (m_protocol == NULL) {
		m_error = 0x80106A04;
		return 0x80106A04;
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
	case 0:
		m_protocol->m_authType = 0;
		break;
	case 1:
		m_protocol->m_authType = 1;
		break;
	case 2:
		m_protocol->m_authType = 2;
		break;
	case 3:
		m_protocol->m_authType = 3;
		break;
	case 5:
		m_protocol->m_authType = 5;
		break;
	}
	int ret = m_protocol->Connect(this, 15000000, 15000000, 1000000, 5);
	if (ret != 0)
		m_error = ret;
	return ret;
}


int RequestFindOutgoingServer::CheckSmtp(EventListener *listener, bool *outConnectFailed)
{
	int ret = ConnectSmtp();
	if (IsCanceled(false)) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return -1;
	}
	if (ret != 0) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		*outConnectFailed = true;
		return ret;
	}
	int stage = 0;
	ProtocolBase *protocol = m_protocol;
	if (protocol == NULL) {
		ret = 0x80106A10;
	} else {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error != 0) {
			protocol->Quit();
			protocol->Disconnect();
			ret = m_error;
		} else {
			protocol->OnBeforeStartTls();
			ret = 0;
		}
	}
	if (IsCanceled(false)) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return -1;
	}
	if (ret != 0) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return ret;
	}
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	EmailSmtpInfo *info = new EmailSmtpInfo();
	info->SetHostName(m_hostName->GetString());
	info->port = m_port;
	info->SetUserId(m_userId->GetString());
	info->SetPassword(m_password->GetString());
	switch (m_useSSL) {
	case 0:
	case 1:
	case 2:
		info->useSSL = m_useSSL;
		break;
	default:
		info->useSSL = -1;
		break;
	}
	int authType = m_authType;
	switch (authType) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 5:
		break;
	default:
		authType = -1;
		break;
	}
	info->authType = authType;
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), info);
	return 0;
}

int RequestFindOutgoingServer::ConnectPop3()
{
	m_protocol = new Pop3Protocol(m_incomingHostName->GetString(), m_incomingPort,
				      m_incomingUserId->GetString(), m_incomingPassword->GetString());
	if (m_protocol == NULL) {
		m_error = 0x80106A04;
		return 0x80106A04;
	}
	switch (m_incomingUseSSL) {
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
	switch (m_incomingAuthType) {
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

int RequestFindOutgoingServer::CheckPop3(EventListener *listener)
{
	int ret = ConnectPop3();
	if (IsCanceled(false)) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return -1;
	}
	if (ret != 0) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return ret;
	}
	int stage = 0;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error != 0) {
			protocol->Quit();
			protocol->Disconnect();
			ret = m_error;
		} else {
			protocol->OnBeforeStartTls();
			ret = 0;
		}
	} else {
		ret = 0x80106A10;
	}
	if (IsCanceled(false)) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return -1;
	}
	if (ret != 0) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return ret;
	}
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	return 0;
}

int RequestFindOutgoingServer::ConnectImap()
{
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	if (m_incomingAddress)
		m_protocol = new ImapProtocol(m_incomingHostName->GetString(), m_incomingPort,
					      m_incomingUserId->GetString(),
					      m_incomingPassword->GetString(),
					      m_incomingAddress->GetString());
	else
		m_protocol = new ImapProtocol(m_incomingHostName->GetString(), m_incomingPort,
					      m_incomingUserId->GetString(),
					      m_incomingPassword->GetString());
	if (m_protocol == NULL) {
		m_error = 0x80106A04;
		return 0x80106A04;
	}
	switch (m_incomingUseSSL) {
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
	switch (m_incomingAuthType) {
	case 1:
		m_protocol->m_authType = 1;
		break;
	case 2:
		m_protocol->m_authType = 2;
		break;
	case 3:
		m_protocol->m_authType = 3;
		break;
	case 5:
		m_protocol->m_authType = 5;
		break;
	}
	int ret = m_protocol->Connect(this, 15000000, 15000000, 1000000, 5);
	if (ret != 0)
		m_error = ret;
	return ret;
}

int RequestFindOutgoingServer::CheckImap(EventListener *listener)
{
	int ret = ConnectImap();
	if (IsCanceled(false)) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return -1;
	}
	if (ret != 0) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return ret;
	}
	int stage = 0;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		int error = protocol->Authenticate(&stage);
		if (error != 0) {
			m_error = error;
			ret = error;
		} else {
			protocol->OnBeforeStartTls();
			ret = 0;
		}
	} else {
		ret = 0x80106A10;
	}
	if (IsCanceled(false)) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return -1;
	}
	if (ret != 0) {
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		return ret;
	}
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	return 0;
}

int RequestFindOutgoingServer::FindServer(EventListener *listener)
{
	bool connectFailed = false;
	int ports[2] = { 587, 25 };
	int authTypes[4] = { 3, 2, 5, 1 };
	int ret;
	for (unsigned int i = 0; i < sizeof(ports) / sizeof(ports[0]); i++) {
		for (unsigned int j = 0; j < sizeof(authTypes) / sizeof(authTypes[0]); j++) {
			m_useSSL = 0;
			m_port = ports[i];
			m_authType = authTypes[j];
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			ret = CheckSmtp(listener, &connectFailed);
			if (m_protocol) {
				m_protocol->Quit();
				m_protocol->Disconnect();
				if (m_protocol) {
					delete m_protocol;
					m_protocol = NULL;
				}
			}
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return 1;
			}
			if (ret == 0)
				return 0;
			if (ret == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
							  REQUEST_SOURCE, 337);
				return 1;
			}
			if (connectFailed) {
				connectFailed = false;
				break;
			}
		}
	}
	for (unsigned int i = 0; i < sizeof(ports) / sizeof(ports[0]); i++) {
		m_useSSL = 0;
		m_port = ports[i];
		m_authType = 0;
		if (m_incomingType == 0)
			ret = CheckImap(listener);
		if (m_incomingType == 1)
			ret = CheckPop3(listener);
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret != 0) {
			if (ret == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
							  REQUEST_SOURCE, 369);
				return 1;
			}
			continue;
		}
		ret = CheckSmtp(listener, &connectFailed);
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret == 0)
			return 0;
		if (ret == 0x80106A18) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 383);
			return 1;
		}
	}
	return 2;
}

int RequestFindOutgoingServer::FindStartTlsServer(EventListener *listener)
{
	bool connectFailed = false;
	int authTypes[4] = { 3, 2, 5, 1 };
	for (int i = 0; i < 4; i++) {
		m_useSSL = 2;
		m_authType = authTypes[i];
		m_port = 587;
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		int ret = CheckSmtp(listener, &connectFailed);
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret == 0)
			return 0;
		if (ret == 0x80106A18) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 279);
			return 1;
		}
		if (connectFailed)
			break;
	}
	return 2;
}

int RequestFindOutgoingServer::FindSslServer(EventListener *listener)
{
	bool connectFailed = false;
	int authTypes[4] = { 3, 2, 5, 1 };
	for (int i = 0; i < 4; i++) {
		m_useSSL = 1;
		m_authType = authTypes[i];
		m_port = 465;
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		int ret = CheckSmtp(listener, &connectFailed);
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return 1;
		}
		if (ret == 0)
			return 0;
		if (ret == 0x80106A18) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 230);
			return 1;
		}
		if (connectFailed)
			break;
	}
	return 2;
}

bool RequestFindOutgoingServer::Execute(EventListener *listener)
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
	m_listener = listener;
	int ret;
	if (m_useSecurePort) {
		ret = FindSslServer(listener);
		if (ret == 0)
			return true;
		if (ret == 1)
			return false;
		ret = FindStartTlsServer(listener);
		if (ret == 0)
			return true;
		if (ret == 1)
			return false;
	}
	ret = FindServer(listener);
	if (ret == 0)
		return true;
	if (ret != 1) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error, 0, NULL,
					  REQUEST_SOURCE, 188);
	}
	return false;
}

void RequestFindOutgoingServer::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 133, NULL);
		break;
	case 1:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 134, NULL);
		break;
	case 2:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 135, NULL);
		break;
	case 3:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 136, NULL);
		break;
	}
}

void RequestFindOutgoingServer::OnCancel()
{
	if (m_protocol)
		m_protocol->Cancel();
}

bool RequestFindOutgoingServer::CheckParameter(EventListener *listener)
{
	if (listener)
		listener->OnSuccess(m_eventRequest, 132, NULL);
	int invalid = 0;
	if (m_hostName == NULL)
		invalid = 2;
	else if (m_hostName->GetLength() == 0)
		invalid = 2;
	else if (!IsPrintableAsciiString(m_hostName))
		invalid = 2;
	if (m_userId == NULL) {
		invalid |= 8;
	} else if (m_userId->GetLength() == 0) {
		if (m_authType != 0)
			invalid |= 8;
	} else if (!IsPrintableAsciiString(m_userId)) {
		invalid |= 8;
	}
	if (m_password == NULL) {
		invalid |= 0x10;
	} else if (m_password->GetLength() == 0) {
		if (m_authType != 0)
			invalid |= 0x10;
	} else if (!IsPrintableAsciiString(m_password)) {
		invalid |= 0x10;
	}
	switch (m_authType) {
	case 1:
	case 2:
	case 3:
	case 5:
		break;
	case 0:
		if (m_incomingType < 0 || m_incomingType > 1)
			invalid |= 1;
		if (m_incomingHostName == NULL)
			invalid |= 2;
		else if (m_incomingHostName->GetLength() == 0)
			invalid |= 2;
		else if (!IsPrintableAsciiString(m_incomingHostName))
			invalid |= 2;
		if (m_incomingPort < 0 || m_incomingPort > 0xFFFF)
			invalid |= 4;
		if (m_incomingUserId == NULL)
			invalid |= 8;
		else if (m_incomingUserId->GetLength() == 0)
			invalid |= 8;
		else if (!IsPrintableAsciiString(m_incomingUserId))
			invalid |= 8;
		if (m_incomingPassword == NULL)
			invalid |= 0x10;
		else if (m_incomingPassword->GetLength() == 0)
			invalid |= 0x10;
		else if (!IsPrintableAsciiString(m_incomingPassword))
			invalid |= 0x10;
		switch (m_incomingUseSSL) {
		case 0:
		case 1:
		case 2:
			break;
		default:
			invalid |= 0x20;
			break;
		}
		switch (m_incomingAuthType) {
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
			break;
		default:
			invalid |= 0x40;
			break;
		}
		if (m_incomingType == 0 && m_incomingAuthType == 4)
			invalid |= 0x41;
		if (m_incomingType == 1 && m_incomingAuthType == 1)
			invalid |= 0x41;
		break;
	}
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 650);
	return true;
}
