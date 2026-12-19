#pragma once

#include "EventRequest.h"
#include "../Protocol/Socket.h"

class EmailFolder;

class RequestMessagePartFileDownloadImap : public EventRequest, public SocketEventListener {
public:
	explicit RequestMessagePartFileDownloadImap(int sequenceId);
	virtual ~RequestMessagePartFileDownloadImap();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	int m_accountId;
	int m_folderId;
	int m_messageId;
	int m_partIndex;

private:
	bool DownloadPart(SqliteDatabase *db, EmailFolder *folder, int uid, int type,
			  const char *section, const char *path, const char *encoding,
			  const char *charset, int *downloadedFlag, int *error);
	int UpdateDownloadedFlag(SqliteDatabase *db, int flag);
	int GetAttachmentSections(SqliteDatabase *db, IbisPointerVector<StringBase> *sections);
	int GetPartInfo(SqliteDatabase *db, int *type, StringBase **section, StringBase **filePath,
			StringBase **encoding, StringBase **charset);
	int GetMessageUid(SqliteDatabase *db, int *uid);
	int GetFolder(SqliteDatabase *db, EmailFolder *folder);

	EventListener *m_listener;
};
