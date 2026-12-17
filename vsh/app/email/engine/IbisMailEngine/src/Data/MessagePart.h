#pragma once

#include "../Utility/StringBase.h"

class EmailMessagePart : public IbisObject {
public:
	EmailMessagePart();
	virtual ~EmailMessagePart();

	int accountId;
	int folderId;
	int messageId;
	int partId;
	int size;
	StringBase *section;
	StringBase *contentType;
	StringBase *contentId;
	StringBase *encoding;
	StringBase *charset;
	StringBase *fileName;
	StringBase *filePath;
	int downloadStatus;
};
