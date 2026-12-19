#pragma once

#include "../Utility/Object.h"
#include "RequestBase.h"
#include "EmailConsoleInfo.h"
#include <scetypes.h>
#include <stddef.h>

class EventResultBase;
class IbisFile;
class IbisInteger;
class IbisMutex;
class RequestThread;
class StringBase;
template <typename T> class IbisPointerVector;

class EventListener {
public:
	virtual ~EventListener() = 0;
	virtual void OnStart(EventRequest *request, int eventId) = 0;
	virtual void OnCancel(EventRequest *request, int eventId) = 0;
	virtual void OnError(EventRequest *request, int eventId, int error, int detail,
			     StringBase *message, const char *file, int line) = 0;
	virtual void OnSuccess(EventRequest *request, int eventId, IbisObject *result) = 0;
	virtual void OnComplete(EventRequest *request, int eventId, IbisObject *result) = 0;
};

class SyncEventListener : public EventListener {
public:
	SyncEventListener();
	virtual ~SyncEventListener();
	virtual void OnStart(EventRequest *request, int eventId) {}
	virtual void OnCancel(EventRequest *request, int eventId);
	virtual void OnError(EventRequest *request, int eventId, int error, int detail,
			     StringBase *message, const char *file, int line);
	virtual void OnSuccess(EventRequest *request, int eventId, IbisObject *result);
	virtual void OnComplete(EventRequest *request, int eventId, IbisObject *result);

	EventResultBase *GetResult() const { return m_result; }

private:
	static void TakeConsoleInfo(EventRequest *request, EventResultBase *result);

	EventResultBase *m_result;
};

class EventRequest : public RequestBase {
public:
	EventRequest(int sequenceId, int startEventId, int eventId);
	virtual ~EventRequest();
	virtual bool IsCanceled(bool ignoreLock);
	virtual bool Execute(EventListener *listener) = 0;
	virtual bool CheckParameter(EventListener *listener) = 0;
	virtual void OnCancel() = 0;

	int GetSequenceId() const;
	int GetStartEventId() const;
	int GetEventId() const;
	void Cancel();
	void Abort();
	bool IsAborted();
	bool HasConsoleInfo() const;
	void AddConsoleCounter(int count);
	void AddConsoleMessageCounters(int first, int second, int third);
	void SetConsoleAutoFetch(int setting);
	int DeleteMessageData(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int DeleteMessageRecord(SqliteDatabase *db, int accountId, int folderId, int messageId,
				EventListener *listener, int eventId, EventResultBase *result);
	int DeleteMessageRecords(SqliteDatabase *db, int accountId, int folderId,
				 StringBase *messageIds, EventListener *listener, int eventId,
				 EventResultBase *result);
	int ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int MarkMessageListDeleted(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int folderId,
					   StringBase *messageIds);
	int ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int MarkMessagePartDeleted(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int folderId,
					   StringBase *messageIds);
	int GetOverflowPopMessage(SqliteDatabase *db, int accountId, int excludeMessageId,
				  int *outFolderId, int *outMessageId);
	int DeleteOverflowPopMessages(int accountId, int excludeMessageId, bool *outDeleted,
				      EventListener *listener, int eventId, EventResultBase *result,
				      bool repeat, SqliteDatabase *db);
	int DeletePopOverflowMessages(int accountType, int accountId, EventListener *listener,
				      int eventId, EventResultBase *result, SqliteDatabase *db);
	int DeleteOverflowPopAccounts(int accountId, int excludeMessageId, bool *outDeleted,
				      EventListener *listener, int eventId,
				      EventResultBase *result, SqliteDatabase *db);
	int SelectOldestMessageForEviction(SqliteDatabase *db, int *outAccountId,
					   int *outFolderId, int *outMessageId,
					   StringBase *outSentDate, int mode);
	int EvictOldestMessage(SqliteDatabase *db, IbisFile *messageDir, int mode,
			       bool *outDeleted, bool *outReachedCurrent,
			       int curAccountId, int curFolderId, int curMessageId,
			       const char *curSentDate, EventListener *listener,
			       int eventId, EventResultBase *result);
	int FreeDiskSpaceForReceive(bool *outReachedCurrent, int curAccountId, int curFolderId,
				    int curMessageId, const char *curSentDate,
				    EventListener *listener, int eventId,
				    EventResultBase *result, SqliteDatabase *db);
	static SceUInt64 GetDeviceFreeSpace();
	StringBase *GetCurrentDateString();
	bool IsValidUtf8String(StringBase *str);
	bool IsPrintableAsciiString(StringBase *str);
	bool IsAccountRegistered(SqliteDatabase *db, StringBase *hostName, StringBase *userId,
				 int *outError);
	bool IsActiveAccount(SqliteDatabase *db, int accountId, int *outError);
	bool IsEnabledAccount(SqliteDatabase *db, int accountId, int *outError);
	bool IsSmtpExists(SqliteDatabase *db, int smtpId, int *outError);
	int CheckFolderExists(SqliteDatabase *db, int accountId, int folderId);
	int CheckMessageExists(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int GetAccountIdList(SqliteDatabase *db, IbisPointerVector<IbisInteger> *accountIds);
	int GetDeletedAccountIdList(SqliteDatabase *db, IbisPointerVector<IbisInteger> *accountIds);
	int GetMessageCount(SqliteDatabase *db, int accountId, int *outCount, bool deletedOnly);
	int UpdateConsoleAccountCounts(SqliteDatabase *db);
	int DeleteMessagesBeyondOffset(SqliteDatabase *db, int accountId, int folderId, int offset);
	int AcquireReceiveConnection(SqliteDatabase *db, int accountId, EventListener *listener,
				     SocketEventListener *socketListener);

protected:
	friend class SyncEventListener;
	friend class RequestThread;
	friend class WorkerThread;

	IbisMutex *m_mutex;
	RequestThread *m_thread;
	int m_sequenceId;
	int m_startEventId;
	int m_eventId;
	bool m_canceled;
	bool m_aborted;
	EmailConsoleInfo *m_consoleInfo;
};
