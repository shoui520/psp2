#pragma once

#include "../Utility/List.h"
#include "../Utility/StringBase.h"

class EmailDraftMessage : public IbisObject {
public:
	EmailDraftMessage();
	virtual ~EmailDraftMessage();

	void SetTo(const StringBase *value)
	{
		if (to != NULL) {
			delete to;
			to = NULL;
		}
		to = new StringBase(value);
	}

	void SetTo(const char *value)
	{
		if (to != NULL) {
			delete to;
			to = NULL;
		}
		to = new StringBase(value, -1);
	}

	void SetCc(const StringBase *value)
	{
		if (cc != NULL) {
			delete cc;
			cc = NULL;
		}
		cc = new StringBase(value);
	}

	void SetCc(const char *value)
	{
		if (cc != NULL) {
			delete cc;
			cc = NULL;
		}
		cc = new StringBase(value, -1);
	}

	void SetBcc(const StringBase *value)
	{
		if (bcc != NULL) {
			delete bcc;
			bcc = NULL;
		}
		bcc = new StringBase(value);
	}

	void SetBcc(const char *value)
	{
		if (bcc != NULL) {
			delete bcc;
			bcc = NULL;
		}
		bcc = new StringBase(value, -1);
	}

	void SetSubject(const StringBase *value)
	{
		if (subject != NULL) {
			delete subject;
			subject = NULL;
		}
		subject = new StringBase(value);
	}

	void SetSubject(const char *value)
	{
		if (subject != NULL) {
			delete subject;
			subject = NULL;
		}
		subject = new StringBase(value, -1);
	}

	void SetBody(const StringBase *value)
	{
		if (body != NULL) {
			delete body;
			body = NULL;
		}
		body = new StringBase(value);
	}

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
