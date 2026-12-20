#pragma once

#include "../Utility/StringBase.h"
#include <stddef.h>

class EmailFolder : public IbisObject {
public:
	EmailFolder();
	virtual ~EmailFolder();

#ifdef EMAIL_FOLDER_NOINLINE_SETTERS
#define EMAIL_FOLDER_SETTER_ATTR __attribute__((noinline))
#else
#define EMAIL_FOLDER_SETTER_ATTR
#endif

	EMAIL_FOLDER_SETTER_ATTR void SetFolderUid(const char *value, int length)
	{
		if (folderUid) {
			delete folderUid;
			folderUid = NULL;
		}
		folderUid = new StringBase(value, length);
	}
	EMAIL_FOLDER_SETTER_ATTR void SetFolderName(const char *value, int length)
	{
		if (folderName) {
			delete folderName;
			folderName = NULL;
		}
		folderName = new StringBase(value, length);
	}
	EMAIL_FOLDER_SETTER_ATTR void SetFolderPath(const char *value, int length)
	{
		if (folderPath) {
			delete folderPath;
			folderPath = NULL;
		}
		folderPath = new StringBase(value, length);
	}


	__attribute__((noinline)) bool IsFolderPathEmpty() const
	{
		return folderPath ? folderPath->IsEmpty() : true;
	}
	const char *GetFolderUid() const;
	const char *GetFolderPath() const;

	int accountId;
	int folderId;
	StringBase *folderUid;
	StringBase *folderName;
	int parentId;
	StringBase *folderPath;
	StringBase *decodedPath;
	int unreadCount;
	int unreadCountDisplayFlag;
	int flags;
	bool selected;
	bool synced;
	bool dirty;
};
