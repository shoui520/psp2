#include "RequestCheckIncomingServer.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/Pop3Protocol.h"
#include "../Protocol/ProtocolBase.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestCheckIncomingServer.cpp")

RequestCheckIncomingServer::RequestCheckIncomingServer(int sequenceId)
	: EventRequest(sequenceId, 100, 106)
{
	m_type = 0;
	m_hostName = NULL;
	m_port = 0;
	m_userId = NULL;
	m_password = NULL;
	m_address = NULL;
	m_useSSL = 0;
	m_authType = 5;
	m_protocol = NULL;
	m_listener = NULL;
	m_error = 0;
}

void RequestCheckIncomingServer::ClearParameter()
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
	if (m_address) {
		delete m_address;
		m_address = NULL;
	}
	if (m_protocol) {
		delete m_protocol;
		m_protocol = NULL;
	}
}

RequestCheckIncomingServer::~RequestCheckIncomingServer()
{
	ClearParameter();
}

int RequestCheckIncomingServer::ConnectPop3()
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
		m_error = 0x80106A10;
		return 0x80106A10;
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

bool RequestCheckIncomingServer::CheckPop3(EventListener *listener)
{
	int ret = ConnectPop3();
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 188);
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
		if (m_error == 0)
			authenticated = true;
	}
	if (!authenticated) {
		switch (stage) {
		case 0:
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error,
							  0, m_protocol->GetServerMessage(), REQUEST_SOURCE, 204);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  m_error, 0, NULL, REQUEST_SOURCE, 206);
			}
			break;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  m_error, 0, NULL, REQUEST_SOURCE, 211);
			break;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	m_protocol->Quit();
	m_protocol->Disconnect();
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

int RequestCheckIncomingServer::ConnectImap()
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
		m_error = 0x80106A10;
		return 0x80106A10;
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

bool RequestCheckIncomingServer::CheckImap(EventListener *listener)
{
	int ret = ConnectImap();
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 131);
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
		if (m_error == 0)
			authenticated = true;
	}
	if (!authenticated) {
		switch (stage) {
		case 0:
		case 1:
			if (m_error == 0x80106A18) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), m_error,
							  0, m_protocol->GetServerMessage(), REQUEST_SOURCE, 147);
			} else {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  m_error, 0, NULL, REQUEST_SOURCE, 149);
			}
			break;
		default:
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  m_error, 0, NULL, REQUEST_SOURCE, 154);
			break;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	m_protocol->Quit();
	m_protocol->Disconnect();
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestCheckIncomingServer::Execute(EventListener *listener)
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
	bool ret = false;
	m_listener = listener;
	if (m_type == 0)
		ret = CheckImap(listener);
	if (m_type == 1)
		ret = CheckPop3(listener);
	if (m_protocol) {
		m_protocol->Quit();
		m_protocol->Disconnect();
	}
	return ret;
}

void RequestCheckIncomingServer::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 102, NULL);
		break;
	case 1:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 103, NULL);
		break;
	case 2:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 104, NULL);
		break;
	case 3:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 105, NULL);
		break;
	}
}

void RequestCheckIncomingServer::OnCancel()
{
	if (m_protocol)
		m_protocol->Cancel();
}

bool RequestCheckIncomingServer::CheckParameter(EventListener *listener)
{
	if (listener)
		listener->OnSuccess(m_eventRequest, 101, NULL);
	int invalid = 0;
	if (m_type < 0 || m_type > 1)
		invalid = 1;
	if (m_hostName == NULL)
		invalid |= 2;
	else if (m_hostName->GetLength() == 0)
		invalid |= 2;
	else if (!IsPrintableAsciiString(m_hostName))
		invalid |= 2;
	if (m_port < 0 || m_port > 0xFFFF)
		invalid |= 4;
	if (m_userId == NULL)
		invalid |= 8;
	else if (m_userId->GetLength() == 0)
		invalid |= 8;
	else if (!IsPrintableAsciiString(m_userId))
		invalid |= 8;
	if (m_password == NULL)
		invalid |= 0x10;
	else if (m_password->GetLength() == 0)
		invalid |= 0x10;
	else if (!IsPrintableAsciiString(m_password))
		invalid |= 0x10;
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
	case 4:
	case 5:
		break;
	default:
		invalid |= 0x40;
		break;
	}
	if (m_type == 0 && m_authType == 4)
		invalid |= 0x41;
	if (m_type == 1 && m_authType == 1)
		invalid |= 0x41;
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 329);
	return true;
}
