#pragma once

#include "../Utility/Object.h"

class EmailMessagePartInfo : public IbisObject {
public:
	EmailMessagePartInfo();
	virtual ~EmailMessagePartInfo();

	int accountId;
	int folderId;
	int messageId;
	int partId;
	IbisObject *payload;
};
