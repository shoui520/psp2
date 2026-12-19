#pragma once

#include "EventRequest.h"
#include <stddef.h>

class EmailAccount;
class EmailFolder;
class SqliteDatabase;

class RequestSpecialFolderChange : public EventRequest {
public:
	explicit RequestSpecialFolderChange(int sequenceId);
	virtual ~RequestSpecialFolderChange();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_specialFolderId;
	int m_folderId;
	int m_sentFolderId;
	int m_trashFolderId;
	int m_draftFolderId;
	bool m_multipleFolders;

private:
	void SetAccountProcessStatus(int accountId, int status);
	int ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int folderId,
					   int messageId);
	int ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int folderId,
					   int messageId);
	int GetOldestMessageId(SqliteDatabase *db, int accountId, int folderId, int *outMessageId);
	int UpdateFolderId(SqliteDatabase *db, EventListener *listener, int srcFolderId,
			   int dstFolderId, int mode);
	void DeleteFolder(SqliteDatabase *db, int *outError);
	int UpdateParentFolderId(SqliteDatabase *db, EventListener *listener, int folderId,
				 int parentFolderId);
	int ReplaceLocalFolder(SqliteDatabase *db, EventListener *listener,
			       EmailFolder *specialFolder, EmailFolder *targetFolder,
			       bool useTransaction);
	int InsertDefaultFolder(SqliteDatabase *db, EventListener *listener);
	int MoveSpecialFolder(SqliteDatabase *db, EventListener *listener,
			      EmailFolder *specialFolder, int newFolderId, bool useTransaction);
	int SwapFolders(SqliteDatabase *db, EventListener *listener, EmailFolder *specialFolder,
			EmailFolder *targetFolder, bool useTransaction);
	int GetTargetFolder(SqliteDatabase *db, EmailFolder *folder, int folderId);
	int GetMaxFolderId(SqliteDatabase *db, int *outFolderId);
	int GetSpecialFolder(SqliteDatabase *db, EmailFolder *folder, int folderId);
	int GetAccount(SqliteDatabase *db, EmailAccount *account);
	bool ChangeSpecialFolder(SqliteDatabase *db, EventListener *listener, bool useTransaction);
	bool IsNetworkError(int accountId);
	int HasPendingTask(SqliteDatabase *db, EventListener *listener, bool *outHasTask);
	int GetAccountProcessStatus(int accountId);
	bool WaitAccountIdle(SqliteDatabase *db, EventListener *listener, int accountId);
	bool ChangeFolder(EventListener *listener);
	int GetFolderIdByPath(SqliteDatabase *db, const char *folderPath, int *outFolderId);
	bool CheckFolderIds(EventListener *listener);
	bool ChangeFolders(EventListener *listener);
};
