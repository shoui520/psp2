#include "Folder.h"
#include <stddef.h>

EmailFolder::EmailFolder()
{
	accountId = -1;
	folderId = -6;
	folderUid = new StringBase();
	folderName = new StringBase();
	parentId = 0;
	folderPath = new StringBase();
	decodedPath = new StringBase();
	unreadCount = 0;
	unreadCountDisplayFlag = 0;
	flags = 0;
	selected = false;
	synced = false;
	dirty = false;
}

EmailFolder::~EmailFolder()
{
	if (folderUid) {
		delete folderUid;
		folderUid = NULL;
	}
	if (folderName) {
		delete folderName;
		folderName = NULL;
	}
	if (folderPath) {
		delete folderPath;
		folderPath = NULL;
	}
	if (decodedPath) {
		delete decodedPath;
		decodedPath = NULL;
	}
}

const char *EmailFolder::GetFolderUid() const
{
	return folderUid ? folderUid->GetString() : NULL;
}

const char *EmailFolder::GetFolderPath() const
{
	return folderPath ? folderPath->GetString() : NULL;
}
