#pragma once

#include "EventRequest.h"

class EmailFolder;
class EmailMessage;
class EmailMessageStatus;
class IbisInteger;
class SqliteDatabase;
template <typename T> class IbisPointerVector;

class RequestMessageReceiveBase : public EventRequest {
public:
	RequestMessageReceiveBase(int sequenceId, int startEventId, int eventId);
	virtual ~RequestMessageReceiveBase();
	virtual void ClearParameter();

protected:
	EmailFolder *GetFolder(SqliteDatabase *db, int accountId, int folderId, int *outError);
	int DeleteUnloadedMessages(SqliteDatabase *db, int accountId, int folderId,
				   IbisPointerVector<IbisInteger> *messageIds);
	int SyncDeletedImapMessages(SqliteDatabase *db, int accountId, EmailFolder *folder,
				    IbisPointerVector<EmailMessageStatus> *statusList,
				    IbisPointerVector<EmailMessage> *messageList,
				    EventListener *listener, int eventId);
	int GetFolderUnreadCount(SqliteDatabase *db, int accountId, int folderId,
				 IbisInteger **outUnreadCount);
	int GetMessageList(SqliteDatabase *db, int accountId, int folderId, int sortType,
			   int offset, int limit,
			   IbisPointerVector<EmailMessageStatus> *statusList,
			   IbisPointerVector<EmailMessage> *messageList, bool uidOnly);
	int GetMessageStatusAndMessage(SqliteDatabase *db, int messageId,
				       EmailMessageStatus *status, EmailMessage *message);
};
