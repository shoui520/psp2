#pragma once

#include "../Utility/Thread.h"
#include "../Utility/Hashtable.h"
#include "EventRequest.h"

class EmailMessageStatus;
class EmailSearchCondition;
class EventQueueAdapter;
class EventResultBase;
class RequestThread;
class TaskThread;

extern "C" EventResultBase *SceEmailEngine_F4871458();

class WorkerThread : public IbisThread, public EventListener {
public:
	WorkerThread();
	virtual ~WorkerThread();
	virtual void Run();

	virtual void OnStart(EventRequest *request, int eventId);
	virtual void OnCancel(EventRequest *request, int eventId);
	virtual void OnError(EventRequest *request, int eventId, int error, int detail,
			     StringBase *message, const char *file, int line);
	virtual void OnSuccess(EventRequest *request, int eventId, IbisObject *result);
	virtual void OnComplete(EventRequest *request, int eventId, IbisObject *result);

	void AbortAll(int keepSequenceId);
	void RemoveFinishedThreads();
	int AddRequest(EventRequest *request);
	void PushResult(EventResultBase *result);
	void CancelAll();
	void Cancel(int sequenceId);
	int GetRequestCount();
	TaskThread *GetTaskThread() { return m_taskThread; }

	int InsertMessageStatus(EmailMessageStatus *status, int index);
	int FindInsertPosition(EmailMessageStatus *status);
	int FindMessageStatus(EmailMessageStatus *status);
	int ReplaceMessageStatus(EmailMessageStatus *status, int index);
	int RemoveMessageStatus(int accountId, int folderId, int messageId, int *index);
	int FindMessageIndex(int messageId);
	int RemoveLastMessageStatus(int accountId, int folderId);
	void ResetMessageList();
	int GetMessageCount()
	{
		int count = 0;
		if (m_messages)
			count = m_messages->GetCount();
		return count;
	}

	void SetLoadingMessageId(int messageId);
	bool IsLoadingMessageId(int messageId);

	int ClearSearchConditions();
	int ResetSearchConditions();
	void AddSearchCondition(int messageId);
	EmailSearchCondition *GetSearchCondition(int index);
	int GetSearchConditionCount();
	void SetSearchCondition(int messageId, int index, int matchType, const char *keyword);
	void SetListSearchKeyword(StringBase *keyword)
	{
		if (m_listSearchKeyword) {
			delete m_listSearchKeyword;
			m_listSearchKeyword = NULL;
		}
		if (keyword)
			m_listSearchKeyword = keyword;
	}

private:
	friend EventResultBase *SceEmailEngine_F4871458();

	static void TakeConsoleInfo(EventRequest *request, EventResultBase *result);
	void QueueResult(EventRequest *request, EventResultBase *result);

	bool m_paused;
	IbisMutex *m_mutex;
	IbisPointerVector<EventRequest> *m_requests;
	IbisPointerVector<RequestThread> *m_threads;
	EventQueueAdapter *m_queue;
	TaskThread *m_taskThread;

public:
	bool m_listLoaded;
	int m_listAccountId;
	int m_listFolderId;
	int m_listSortType;
	int m_listSearchType;
	StringBase *m_listSearchKeyword;
	IbisPointerVector<EmailMessageStatus> *m_messages;
	int m_listVersion;

private:
	int m_loadingMessageId;
	IbisPointerVector<EmailSearchCondition> *m_searchConditions;

public:
	int m_searchProgress;
};
