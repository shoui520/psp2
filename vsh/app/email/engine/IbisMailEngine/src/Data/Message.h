#pragma once

#include "../Utility/StringBase.h"
#include <scetypes.h>
#include <stddef.h>

int emailFormatMessageDir(int messageId, char *dst, SceSize dstMaxSize);
int emailGetMessageDirLeaf(int messageId);
StringBase *emailBuildMessagePartPath(const StringBase *messageDir, int messageId, int partIndex);

class EmailMessage : public IbisObject {
public:
	EmailMessage();
	virtual ~EmailMessage();

	static StringBase *BuildMhtmlPath(int messageId);
	void EnsureMhtmlPath();
	void SetMessageId(int value);
	__attribute__((noinline)) const char *GetToAddress() const
	{
		return toAddress ? toAddress->GetString() : NULL;
	}
	void SetUid(const char *value)
	{
		if (uid) {
			delete uid;
			uid = NULL;
		}
		uid = new StringBase(value, -1);
	}
	void SetFromAddress(const char *value)
	{
		if (fromAddress) {
			delete fromAddress;
			fromAddress = NULL;
		}
		fromAddress = new StringBase(value, -1);
	}
	void SetToAddress(const char *value)
	{
		if (toAddress) {
			delete toAddress;
			toAddress = NULL;
		}
		toAddress = new StringBase(value, -1);
	}
	void SetCcAddress(const char *value)
	{
		if (ccAddress) {
			delete ccAddress;
			ccAddress = NULL;
		}
		ccAddress = new StringBase(value, -1);
	}
	void SetBccAddress(const char *value)
	{
		if (bccAddress) {
			delete bccAddress;
			bccAddress = NULL;
		}
		bccAddress = new StringBase(value, -1);
	}
	void SetReceivedDate(const char *value)
	{
		if (receivedDate) {
			delete receivedDate;
			receivedDate = NULL;
		}
		receivedDate = new StringBase(value, -1);
	}
	void SetReferences(const char *value)
	{
		if (references) {
			delete references;
			references = NULL;
		}
		references = new StringBase(value, -1);
	}
	void SetCharset(const char *value)
	{
		if (charset) {
			delete charset;
			charset = NULL;
		}
		charset = new StringBase(value, -1);
	}

	int accountId;
	int folderId;
	int messageId;
	StringBase *uid;
	StringBase *messageIdHeader;
	StringBase *fromAddress;
	StringBase *fromName;
	StringBase *toAddress;
	StringBase *toName;
	StringBase *ccAddress;
	StringBase *ccName;
	StringBase *bccAddress;
	StringBase *bccName;
	StringBase *replyToAddress;
	StringBase *replyToName;
	StringBase *subject;
	StringBase *dateHeader;
	StringBase *receivedDate;
	StringBase *inReplyTo;
	StringBase *references;
	StringBase *preview;
	int size;
	StringBase *charset;
	int attachCount;
	int flags;
	int receiveStatus;
	int sortDate;
	int sortOrder;
	StringBase *mhtmlPath;
	int extraFlag;
};
