#include "Folder.h"
#include <stddef.h>

EmailFolder::EmailFolder()
{
	accountId = -1;
	folderId = -6;
	folderName = new StringBase();
	delimiter = new StringBase();
	parentId = 0;
	serverPath = new StringBase();
	decodedPath = new StringBase();
	messageCount = 0;
	unreadCount = 0;
	flags = 0;
	selected = false;
	synced = false;
	dirty = false;
}

EmailFolder::~EmailFolder()
{
	if (folderName) {
		delete folderName;
		folderName = NULL;
	}
	if (delimiter) {
		delete delimiter;
		delimiter = NULL;
	}
	if (serverPath) {
		delete serverPath;
		serverPath = NULL;
	}
	if (decodedPath) {
		delete decodedPath;
		decodedPath = NULL;
	}
}
