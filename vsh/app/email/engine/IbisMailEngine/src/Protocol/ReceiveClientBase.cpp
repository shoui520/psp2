#include "ReceiveClientBase.h"

ReceiveClientBase::ReceiveClientBase()
	: m_callback(NULL)
	, m_callbackContext(0)
	, m_cancelled(false)
	, m_accountId(-1)
	, m_folderId(-1)
	, m_messageId(-1)
	, m_statusCode(0)
	, m_messageUid(NULL)
	, m_messageDirectory(NULL)
	, m_lastError(0)
	, m_serverMessage(NULL)
	, m_statusText(NULL)
	, m_mailbox(NULL)
{
}

ReceiveClientBase::~ReceiveClientBase()
{
	m_callback = NULL;
	if (m_messageUid) {
		delete m_messageUid;
		m_messageUid = NULL;
	}
	if (m_messageDirectory) {
		delete m_messageDirectory;
		m_messageDirectory = NULL;
	}
	if (m_serverMessage) {
		delete m_serverMessage;
		m_serverMessage = NULL;
	}
	if (m_statusText) {
		delete m_statusText;
		m_statusText = NULL;
	}
	if (m_mailbox) {
		delete m_mailbox;
		m_mailbox = NULL;
	}
}

EmailMessageStatus *ReceiveClientBase::CreateMessageStatus(const EmailMessage *message)
{
	EmailMessageStatus *status = new EmailMessageStatus();
	status->accountId = m_accountId;
	status->folderId = m_folderId;
	StringBase *sortKey = m_statusText;
	status->messageId = m_statusCode;

	if (sortKey) {
		StringBase *copy = new StringBase(m_statusText);
		if (status->sortKey)
			delete status->sortKey;
		status->sortKey = copy;
	} else if (message) {
		switch (m_targetType) {
		case 2:
		case 3: {
			StringBase *copy = new StringBase(message->fromAddress ? message->fromAddress->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		case 0:
		case 1: {
			StringBase *copy = new StringBase(message->references ? message->references->GetString() : NULL, -1);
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
