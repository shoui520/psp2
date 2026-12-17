#pragma once

#include "../Utility/StringBase.h"

class EmailFolder : public IbisObject {
public:
	EmailFolder();
	virtual ~EmailFolder();

	int accountId;
	int folderId;
	StringBase *folderName;
	StringBase *delimiter;
	int parentId;
	StringBase *serverPath;
	StringBase *decodedPath;
	int messageCount;
	int unreadCount;
	int flags;
	bool selected;
	bool synced;
	bool dirty;
};
