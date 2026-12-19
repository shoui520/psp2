#pragma once

#include "../Data/Message.h"
#include "../Data/MessageStatus.h"
#include "../Utility/Object.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

class ReceiveClientBase : public IbisObject {
public:
	ReceiveClientBase();
	virtual ~ReceiveClientBase() = 0;

	virtual int ReceiveMessage(EmailMessage *message, int *outFlags) = 0;
	virtual int ReceiveTop(int lines) = 0;

	EmailMessageStatus *CreateMessageStatus(const EmailMessage *message);

protected:
	void *m_callback;
	int m_callbackContext;
	bool m_cancelled;
	int m_accountId;
	int m_folderId;
	int m_messageId;
	int m_statusCode;
	StringBase *m_messageUid;
	StringBase *m_messageDirectory;
	int m_lastError;
	StringBase *m_serverMessage;
	int m_targetType;
	StringBase *m_statusText;
	StringBase *m_mailbox;
};
