#pragma once

#include "../Utility/StringBase.h"
#include <scetypes.h>

int emailFormatMessageDir(int messageId, char *dst, SceSize dstMaxSize);
int emailGetMessageDirLeaf(int messageId);

class EmailMessage : public IbisObject {
public:
	EmailMessage();
	virtual ~EmailMessage();

	static StringBase *BuildMhtmlPath(int messageId);
	void EnsureMhtmlPath();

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
