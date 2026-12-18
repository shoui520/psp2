#pragma once

#include "../Utility/Object.h"

class StringBase;

class EmailMessageStatus : public IbisObject {
public:
	EmailMessageStatus();
	virtual ~EmailMessageStatus();

	int accountId;
	int folderId;
	int messageId;
	IbisObject *uid;
	StringBase *sortKey;
	int flags;
};
