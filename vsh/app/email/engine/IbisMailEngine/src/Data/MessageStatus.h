#pragma once

#include "../Utility/Object.h"

class EmailMessageStatus : public IbisObject {
public:
	EmailMessageStatus();
	virtual ~EmailMessageStatus();

	int accountId;
	int folderId;
	int messageId;
	IbisObject *uid;
	IbisObject *extra;
	int flags;
};
