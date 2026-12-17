#include "DraftMessage.h"
#include "Account.h"
#include "Attachment.h"
#include <stddef.h>

EmailDraftMessage::EmailDraftMessage()
	: to(NULL)
	, cc(NULL)
	, bcc(NULL)
	, subject(NULL)
	, body(NULL)
	, accounts(NULL)
	, attachments(NULL)
{
}

EmailDraftMessage::~EmailDraftMessage()
{
	if (to) {
		delete to;
		to = NULL;
	}
	if (cc) {
		delete cc;
		cc = NULL;
	}
	if (bcc) {
		delete bcc;
		bcc = NULL;
	}
	if (subject) {
		delete subject;
		subject = NULL;
	}
	if (body) {
		delete body;
		body = NULL;
	}
	if (accounts) {
		delete accounts;
		accounts = NULL;
	}
	if (attachments) {
		delete attachments;
		attachments = NULL;
	}
}

void EmailDraftMessage::SetAccounts(const IbisList *source)
{
	IbisVector *vector = new IbisVector();
	IbisList *copy = new IbisList(vector);
	for (int i = 0; i < source->GetCount(); ++i) {
		const EmailAccount *item = static_cast<const EmailAccount *>(source->GetAt(i));
		copy->Add(new EmailAccount(item));
	}
	if (accounts)
		delete accounts;
	accounts = copy;
}

void EmailDraftMessage::SetAttachments(const IbisList *source)
{
	IbisVector *vector = new IbisVector();
	IbisList *copy = new IbisList(vector);
	for (int i = 0; i < source->GetCount(); ++i) {
		const EmailAttachment *item = static_cast<const EmailAttachment *>(source->GetAt(i));
		copy->Add(new EmailAttachment(item));
	}
	if (attachments)
		delete attachments;
	attachments = copy;
}
