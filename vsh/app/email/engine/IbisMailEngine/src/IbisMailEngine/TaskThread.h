#pragma once

#include "../Utility/Thread.h"
#include "RequestBase.h"

class WorkerThread;
class MailReceiveManager;
class EmailMessage;
class EmailMessagePart;
class EmailFolder;
class IbisInteger;
struct Pop3UidlEntry;
template <typename T> class IbisPointerVector;
template <typename K, typename V> class IbisHashtable;

class TaskThread : public IbisThread, public RequestBase {
public:
	explicit TaskThread(WorkerThread *worker);
	virtual ~TaskThread();
	virtual void Run();
	virtual bool IsCanceled(bool ignoreLock);

	void SetSequenceId(int sequenceId) { m_sequenceId = sequenceId; }

private:
	int RequeueTask(SqliteDatabase *db, const TaskRecord *task);
	int DeleteLocalMessage(SqliteDatabase *db, int accountId, int folderId, int messageId, int eventId);
	int LoadMessage(SqliteDatabase *db, int messageId, EmailMessage *message, StringBase *outBoundary);
	int LoadMessageByUid(SqliteDatabase *db, const TaskRecord *task, StringBase *messageUid, EmailMessage *message);
	int ApplyRemoteUpdate(SqliteDatabase *db, MailReceiveManager *receiveManager, const TaskRecord *task,
			      StringBase *messageUid, int eventId);
	int LoadMessageParts(SqliteDatabase *db, int accountId, int folderId, int messageId,
			     IbisPointerVector<EmailMessagePart> *outParts);
	int AppendMessageToImap(SqliteDatabase *db, const TaskRecord *task, int eventId,
				StringBase *outAppendUid, int *outError);
	int ExecuteAppendDraftTask(SqliteDatabase *db, const TaskRecord *task, int *outError);
	int DeleteReceivedUid(SqliteDatabase *db, int accountId, int unusedFolderId, int messageId);
	int DeletePop3MatchingMessage(SqliteDatabase *db, int accountId, int folderId, int messageId,
				      StringBase *messageUid, IbisPointerVector<Pop3UidlEntry> *uidlList);
	int DeletePop3MessageByTop(SqliteDatabase *db, int accountId, int folderId, int messageId,
				   StringBase *messageUid, int msgCount);
	int DeletePop3Message(SqliteDatabase *db, int accountId, int folderId, int messageId,
			      StringBase *messageUid);
	int DeleteImapMessage(SqliteDatabase *db, int accountId, int folderId, int messageId,
			      StringBase *messageUid, StringBase *folderPath);
	int GetAccountType(SqliteDatabase *db, int accountId, int *outType);
	int ExecuteDeleteTask(SqliteDatabase *db, const TaskRecord *task, int *outError);
	int UpdateMessagePartFolder(SqliteDatabase *db, int accountId, int destFolderId, int messageId);
	int UpdateMessageFolderAndFlag(SqliteDatabase *db, int destFolderId, int messageId,
				       StringBase *messageUid, int flag);
	int LoadFolder(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder);
	int RevertFailedTask(SqliteDatabase *db, const TaskRecord *task, EventListener *listener, int eventId);
	int ExecuteAppendMoveTask(SqliteDatabase *db, const TaskRecord *task, int *outError);
	int ExecuteDeleteMovedTask(SqliteDatabase *db, const TaskRecord *task, int *outError);
	int ExecuteFlagTask(SqliteDatabase *db, const TaskRecord *task, int *outError);
	int ApplyImapCopyResult(SqliteDatabase *db, MailReceiveManager *receiveManager, const TaskRecord *task,
				IbisHashtable<IbisInteger, IbisInteger> *uidMap, int eventId);
	int ExecuteMoveTask(SqliteDatabase *db, const TaskRecord *task, int *outError);
	bool IsAccountActive(SqliteDatabase *db, int accountId, int *outError);

	WorkerThread *m_worker;
	int m_sequenceId;
};
