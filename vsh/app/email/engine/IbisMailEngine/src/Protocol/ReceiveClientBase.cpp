#include "ReceiveClientBase.h"

ReceiveClientBase::ReceiveClientBase()
	: m_callback(NULL)
	, m_callbackContext(0)
	, m_cancelled(false)
	, m_accountId(-1)
	, m_folderId(-1)
	, m_messageId(-1)
	, m_statusCode(0)
	, m_headerMap(NULL)
	, m_bodyParts(NULL)
	, m_lastError(0)
	, m_serverMessage(NULL)
	, m_statusText(NULL)
	, m_statusExtra(NULL)
{
}

ReceiveClientBase::~ReceiveClientBase()
{
	m_callback = NULL;
	if (m_headerMap) {
		delete m_headerMap;
		m_headerMap = NULL;
	}
	if (m_bodyParts) {
		delete m_bodyParts;
		m_bodyParts = NULL;
	}
	if (m_serverMessage) {
		delete m_serverMessage;
		m_serverMessage = NULL;
	}
	if (m_statusText) {
		delete m_statusText;
		m_statusText = NULL;
	}
	if (m_statusExtra) {
		delete m_statusExtra;
		m_statusExtra = NULL;
	}
}

EmailMessageStatus *ReceiveClientBase::CreateMessageStatus(const EmailMessage *message)
{
	EmailMessageStatus *status = new EmailMessageStatus();
	status->accountId = m_accountId;
	status->folderId = m_folderId;
	status->messageId = m_statusCode;

	if (m_statusText) {
		StringBase *copy = new StringBase(m_statusText);
		if (status->sortKey)
			delete status->sortKey;
		status->sortKey = copy;
	} else if (message) {
		switch (m_targetType) {
		case 0:
		case 1: {
			StringBase *copy = new StringBase(message->references ? message->references->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		case 2:
		case 3: {
			StringBase *copy = new StringBase(message->fromAddress ? message->fromAddress->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		case 4:
		case 5: {
			StringBase *copy = new StringBase(message->receivedDate ? message->receivedDate->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		default: {
			StringBase *copy = new StringBase("", -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		}
	} else {
		StringBase *copy = new StringBase("", -1);
		if (status->sortKey)
			delete status->sortKey;
		status->sortKey = copy;
	}

	return status;
}
