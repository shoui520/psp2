#include "RequestCheckOutgoingServer.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/Pop3Protocol.h"
#include "../Protocol/ProtocolBase.h"
#include "../Protocol/SmtpProtocol.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestCheckOutgoingServer.cpp")

RequestCheckOutgoingServer::RequestCheckOutgoingServer(int sequenceId)
	: EventRequest(sequenceId, 120, 126)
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
}

void RequestCheckOutgoingServer::ClearParameter()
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
		delete m_protocol;
		m_protocol = NULL;
	}
}

RequestCheckOutgoingServer::~RequestCheckOutgoingServer()
{
	ClearParameter();
}

int RequestCheckOutgoingServer::ConnectSmtp()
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

bool RequestCheckOutgoingServer::CheckSmtp(EventListener *listener)
{
	int ret = ConnectSmtp();
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 296);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	int stage = 0;
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			authenticated = true;
		} else {
			protocol->Quit();
			protocol->Disconnect();
		}
	}
	if (!authenticated) {
		switch (stage) {
		case 0:
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error,
							  0, m_protocol->GetServerMessage(), REQUEST_SOURCE, 312);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  m_error, 0, NULL, REQUEST_SOURCE, 314);
			}
			break;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  m_error, 0, NULL, REQUEST_SOURCE, 319);
			break;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
		if (m_protocol) {
			delete m_protocol;
			m_protocol = NULL;
		}
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

int RequestCheckOutgoingServer::ConnectPop3()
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

bool RequestCheckOutgoingServer::CheckPop3(EventListener *listener)
{
	int ret = ConnectPop3();
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 239);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	int stage = 0;
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			authenticated = true;
		} else {
			protocol->Quit();
			protocol->Disconnect();
		}
	}
	if (!authenticated) {
		switch (stage) {
		case 0:
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error,
							  0, m_protocol->GetServerMessage(), REQUEST_SOURCE, 255);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  m_error, 0, NULL, REQUEST_SOURCE, 257);
			}
			break;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  m_error, 0, NULL, REQUEST_SOURCE, 262);
			break;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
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
		return false;
	}
	return true;
}

int RequestCheckOutgoingServer::ConnectImap()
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
					      m_incomingPassword->GetString());
	else
		m_protocol = new ImapProtocol(m_incomingHostName->GetString(), m_incomingPort,
					      m_incomingUserId->GetString(),
					      m_incomingPassword->GetString(),
					      m_incomingAddress->GetString());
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

bool RequestCheckOutgoingServer::CheckImap(EventListener *listener)
{
	int ret = ConnectImap();
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 182);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	int stage = 0;
	bool authenticated = false;
	ProtocolBase *protocol = m_protocol;
	if (protocol) {
		OnSocketEvent(3);
		m_error = protocol->Authenticate(&stage);
		if (m_error == 0) {
			authenticated = true;
		}
	}
	if (!authenticated) {
		switch (stage) {
		case 0:
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error,
							  0, m_protocol->GetServerMessage(), REQUEST_SOURCE, 198);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  m_error, 0, NULL, REQUEST_SOURCE, 200);
			}
			break;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  m_error, 0, NULL, REQUEST_SOURCE, 205);
			break;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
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
		return false;
	}
	return true;
}

bool RequestCheckOutgoingServer::Execute(EventListener *listener)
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
	if (m_authType == 0) {
		if (listener)
			listener->OnSuccess(m_eventRequest, 127, NULL);
		bool result = false;
		if (m_incomingType == 0) {
			result = CheckImap(listener);
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return false;
			}
		}
		if (m_incomingType == 1) {
			result = CheckPop3(listener);
			if (IsCanceled(false)) {
				if (listener)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return false;
			}
		}
		if (m_protocol) {
			m_protocol->Quit();
			m_protocol->Disconnect();
			if (m_protocol) {
				delete m_protocol;
				m_protocol = NULL;
			}
		}
		if (!result)
			return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	bool ret = CheckSmtp(listener);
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

void RequestCheckOutgoingServer::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 122, NULL);
		break;
	case 1:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 123, NULL);
		break;
	case 2:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 124, NULL);
		break;
	case 3:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 125, NULL);
		break;
	}
}

void RequestCheckOutgoingServer::OnCancel()
{
	if (m_protocol)
		m_protocol->Cancel();
}

bool RequestCheckOutgoingServer::CheckParameter(EventListener *listener)
{
	if (listener)
		listener->OnSuccess(m_eventRequest, 121, NULL);
	int invalid = 0;
	if (m_hostName == NULL)
		invalid = 2;
	else if (m_hostName->GetLength() == 0)
		invalid = 2;
	else if (!IsPrintableAsciiString(m_hostName))
		invalid = 2;
	if (m_port < 0 || m_port > 0xFFFF)
		invalid |= 4;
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
	switch (m_useSSL) {
	case 0:
	case 1:
	case 2:
		break;
	default:
		invalid |= 0x20;
		break;
	}
	switch (m_authType) {
	case 1:
	case 2:
	case 3:
	case 5:
		break;
	case 0:
		if (m_incomingType < 0 || m_incomingType > 1)
			invalid |= 0x20;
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
	default:
		invalid |= 0x40;
		break;
	}
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 492);
	return true;
}
