#pragma once

#include "../Utility/List.h"
#include "../Utility/StringBase.h"

class EmailDraftMessage : public IbisObject {
public:
	EmailDraftMessage();
	virtual ~EmailDraftMessage();

	void SetAccounts(const IbisList *source);
	void SetAttachments(const IbisList *source);

	StringBase *to;
	StringBase *cc;
	StringBase *bcc;
	StringBase *subject;
	StringBase *body;
	IbisList *accounts;
	int flags;
	IbisList *attachments;
	int accountId;
	int messageId;
};
