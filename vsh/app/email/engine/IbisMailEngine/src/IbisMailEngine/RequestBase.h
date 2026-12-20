#pragma once

#include "../Utility/Object.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#if defined(FW_TYPE_CEX)
#define EMAIL_ENGINE_BUILD "J01509657"
#else
#define EMAIL_ENGINE_BUILD "J01509658"
#endif
#define EMAIL_ENGINE_SOURCE(name) \
	"W:\\Build\\" EMAIL_ENGINE_BUILD "\\vsh\\app\\email\\engine\\IbisMailEngine\\src\\IbisMailEngine\\" name

class EventListener;
class EventRequest;
class SocketEventListener;
class EmailAccount;
class EmailSmtpInfo;
class EmailMessagePartInfo;
class EmailMessageStatus;
class EventResultBase;
class EmailFolder;
class EmailMessage;
class EmailMessagePart;
class IbisVector;
template <typename T> class IbisPointerVector;
class SqliteDatabase;
class StringBase;

struct TaskRecord {
	__attribute__((always_inline)) TaskRecord()
	{
		taskId = -1;
		accountId = -1;
		sequenceId = -1;
		type = -1;
		process = 0;
		params[0] = NULL;
		params[1] = NULL;
		params[2] = NULL;
		params[3] = NULL;
		params[4] = NULL;
		params[5] = NULL;
		params[6] = NULL;
		params[7] = NULL;
		params[8] = NULL;
		params[9] = NULL;
	}

	__attribute__((always_inline)) ~TaskRecord()
	{
		if (params[0]) {
			delete params[0];
			params[0] = NULL;
		}
		if (params[1]) {
			delete params[1];
			params[1] = NULL;
		}
		if (params[2]) {
			delete params[2];
			params[2] = NULL;
		}
		if (params[3]) {
			delete params[3];
			params[3] = NULL;
		}
		if (params[4]) {
			delete params[4];
			params[4] = NULL;
		}
		if (params[5]) {
			delete params[5];
			params[5] = NULL;
		}
		if (params[6]) {
			delete params[6];
			params[6] = NULL;
		}
		if (params[7]) {
			delete params[7];
			params[7] = NULL;
		}
		if (params[8]) {
			delete params[8];
			params[8] = NULL;
		}
		if (params[9]) {
			delete params[9];
			params[9] = NULL;
		}
	}

	int taskId;
	int accountId;
	int sequenceId;
	int type;
	int process;
	StringBase *params[10];
};

class RequestBase : public IbisObject {
public:
	RequestBase();
	virtual ~RequestBase();
	virtual bool IsCanceled(bool ignoreLock) = 0;

	void ReleaseReceiveConnection();
	int ConnectReceiveServer(int accountId, int protocol, const char *host, int port,
				 const char *user, const char *password, const char *pathPrefix,
				 int useSsl, int authType, int eventId, EventListener *listener,
				 SocketEventListener *socketListener);
	int AcquireReceiveConnection(SqliteDatabase *db, int accountId, int eventId,
				     EventListener *listener, SocketEventListener *socketListener);
	EmailAccount *GetAccountDetail(SqliteDatabase *db, int accountId, int *outError);
	int GetMessageParts(SqliteDatabase *db, int accountId, int folderId, int messageId,
			    IbisVector *parts);
	int DeleteTask(SqliteDatabase *db, StringBase *taskId);
	StringBase *GetMhtmlPath(int messageId);
	int DeleteMhtmlFile(int messageId);
	int DeleteMessagePartFiles(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int DeleteMessagePartFiles(SqliteDatabase *db, int accountId, int folderId,
				   StringBase *messageIds);
	int DeleteMessagePart(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int DeleteMessagePart(SqliteDatabase *db, int accountId, int folderId, StringBase *messageIds);
	int DeleteMessage(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int DeleteMessage(SqliteDatabase *db, int accountId, int folderId, StringBase *messageIds);
	int DeleteReceivedUids(SqliteDatabase *db, int accountId);
	int DeleteReceivedUid(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int DeleteReceivedUid(SqliteDatabase *db, int accountId, int folderId, StringBase *messageIds);
	int UpdateMessageUid(SqliteDatabase *db, int accountId, int folderId, int messageId,
			     StringBase *messageUid);
	bool IsImapAccount(SqliteDatabase *db, int accountId, int *outError);
	int UpdateMessageStatusFlag(SqliteDatabase *db, int messageId, int statusFlag);
	int UpdateMessagePartStatusFlag(SqliteDatabase *db, int messageId, int statusFlag);
	bool IsNonGmailTrash(int flag, StringBase *hostName, int folderType);
	int DeleteTask(SqliteDatabase *db, int taskId);
	int GetTask(SqliteDatabase *db, int taskId, TaskRecord *task, bool remove);
	bool IsSameString(StringBase *left, StringBase *right);
	TaskRecord *MergeTask(TaskRecord *existing, TaskRecord *update);
	int UpdateAccountUnreadCount(SqliteDatabase *db, int accountId, bool decrement);
	int GetFolderCount(SqliteDatabase *db, const char *sql, int accountId, int folderId,
			   int *outCount);
	int GetSpecialFolderMessageCount(SqliteDatabase *db, int accountId, int *outCount);
	int MoveFolderUnreadCount(SqliteDatabase *db, int accountId, int srcFolderId,
				  int dstFolderId);
	int SetMessageFlag(SqliteDatabase *db, int accountId, int folderId, int messageId,
			   bool set);
	int InsertTask(SqliteDatabase *db, const TaskRecord *task);
	int GetFolderMessageCount(SqliteDatabase *db, int accountId, int folderId, int *outCount);
	int GetFolderMessageIds(SqliteDatabase *db, int accountId, int folderId, int *outIds,
				int maxCount);
	int GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
	int MoveMessage(SqliteDatabase *db, int accountId, int srcFolderId, int dstFolderId,
			int messageId, StringBase *messageUid, bool moved, bool synced);
	int IsInboxReady(SqliteDatabase *db, EmailAccount *account, bool *outReady);
	bool IsCustomSentFolder(EmailAccount *account, EmailSmtpInfo *smtpInfo,
				EmailFolder *folder);
	int DecrementPop3UnreadCount(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int GetFolder(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder);
	void DecrementAccountUnreadCount(SqliteDatabase *db, int accountId, int *outError);
	void DecrementFolderUnreadCount(SqliteDatabase *db, int accountId, int folderId,
					int *outError);
	int InsertMessageStatus(EmailMessageStatus *status, IbisObject *message,
				EventListener *listener, int eventId, EventResultBase *result,
				bool ignoreLimit);
	EmailMessagePartInfo *CreateRemovedInfo(int index);
	int UpdateMessageStatus(EmailMessageStatus *status, IbisObject *message,
				EventListener *listener, int eventId, bool insertIfMissing,
				bool ignoreLimit);
	int TrimMessageStatuses(int accountId, int folderId, EventListener *listener, int eventId,
				int maxCount);
	int RemoveMessageStatus(int accountId, int folderId, int messageId,
				EventListener *listener, int eventId, EventResultBase *result);
	int RemoveMessageStatuses(int accountId, int folderId, StringBase *messageIds,
				  EventListener *listener, int eventId, EventResultBase *result);
	int GetMessageStatus(SqliteDatabase *db, int messageId, int sortType,
			     EmailMessageStatus *status, EmailMessage *message);
	int BuildMimeHeaders(SqliteDatabase *db, EmailMessage *message,
			     IbisPointerVector<EmailMessagePart> *parts, StringBase *outHeaders,
			     IbisPointerVector<StringBase> *outPartHeaders, StringBase *outUtcDate,
			     bool useNow);

protected:
	EventRequest *m_eventRequest;
	bool m_active;
	bool m_connected;
};
