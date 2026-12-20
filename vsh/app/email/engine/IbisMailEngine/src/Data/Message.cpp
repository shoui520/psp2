#include "Message.h"
#include "../IbisMailEngine/PRXMain.h"
#include <libkernel/libkernel.h>
#include <stddef.h>

extern StringBase *g_emailWorkDir;

EmailMessage::EmailMessage()
	: accountId(-1)
	, folderId(-1)
	, messageId(-1)
	, uid(NULL)
	, messageIdHeader(NULL)
	, fromAddress(NULL)
	, fromName(NULL)
	, toAddress(NULL)
	, toName(NULL)
	, ccAddress(NULL)
	, ccName(NULL)
	, bccAddress(NULL)
	, bccName(NULL)
	, replyToAddress(NULL)
	, replyToName(NULL)
	, subject(NULL)
	, dateHeader(NULL)
	, receivedDate(NULL)
	, inReplyTo(NULL)
	, references(NULL)
	, preview(NULL)
	, size(0)
	, charset(NULL)
	, attachCount(0)
	, flags(0)
	, receiveStatus(1)
	, mhtmlPath(NULL)
	, extraFlag(0)
{
}

EmailMessage::~EmailMessage()
{
	if (uid) {
		delete uid;
		uid = NULL;
	}
	if (messageIdHeader) {
		delete messageIdHeader;
		messageIdHeader = NULL;
	}
	if (fromAddress) {
		delete fromAddress;
		fromAddress = NULL;
	}
	if (fromName) {
		delete fromName;
		fromName = NULL;
	}
	if (toAddress) {
		delete toAddress;
		toAddress = NULL;
	}
	if (toName) {
		delete toName;
		toName = NULL;
	}
	if (ccAddress) {
		delete ccAddress;
		ccAddress = NULL;
	}
	if (ccName) {
		delete ccName;
		ccName = NULL;
	}
	if (bccAddress) {
		delete bccAddress;
		bccAddress = NULL;
	}
	if (bccName) {
		delete bccName;
		bccName = NULL;
	}
	if (replyToAddress) {
		delete replyToAddress;
		replyToAddress = NULL;
	}
	if (replyToName) {
		delete replyToName;
		replyToName = NULL;
	}
	if (subject) {
		delete subject;
		subject = NULL;
	}
	if (dateHeader) {
		delete dateHeader;
		dateHeader = NULL;
	}
	if (receivedDate) {
		delete receivedDate;
		receivedDate = NULL;
	}
	if (inReplyTo) {
		delete inReplyTo;
		inReplyTo = NULL;
	}
	if (references) {
		delete references;
		references = NULL;
	}
	if (preview) {
		delete preview;
		preview = NULL;
	}
	if (charset) {
		delete charset;
		charset = NULL;
	}
	if (mhtmlPath) {
		delete mhtmlPath;
		mhtmlPath = NULL;
	}
}

StringBase *EmailMessage::BuildMhtmlPath(int messageId)
{
	char dir[256];
	char leaf[32];
	email_memset(dir, 0, sizeof(dir));
	emailFormatMessageDir(messageId, dir, sizeof(dir));
	StringBase *path = new StringBase(g_emailWorkDir);
	if (path) {
		path->Append(dir);
		sceClibSnprintf(leaf, sizeof(leaf), "/%02d.Mhtml.mht",
				emailGetMessageDirLeaf(messageId));
		path->Append(leaf);
	}
	return path;
}

void EmailMessage::EnsureMhtmlPath()
{
	if (!mhtmlPath) {
		if (messageId >= 0) {
			mhtmlPath = BuildMhtmlPath(messageId);
		} else {
			mhtmlPath = new StringBase("");
		}
	}
}

void EmailMessage::SetMessageId(int value)
{
	messageId = value;
	if (mhtmlPath) {
		delete mhtmlPath;
		mhtmlPath = NULL;
	}
}
