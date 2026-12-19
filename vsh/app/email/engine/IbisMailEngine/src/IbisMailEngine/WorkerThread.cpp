#include "WorkerThread.h"
#include "EventQueueAdapter.h"
#include "EventResultBase.h"
#include "RequestThread.h"
#include "TaskThread.h"
#include "../Data/MessageStatus.h"
#include "../Data/SearchCondition.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

WorkerThread::WorkerThread()
	: IbisThread(g_env.m_workerThread.name->GetString(), g_env.m_workerThread.stackSize,
		     g_env.m_workerThread.priority, g_env.m_workerThread.cpuMask)
{
	m_paused = false;
	m_mutex = new IbisMutex("SceEmailEngineEventData");
	m_listLoaded = false;
	m_requests = new IbisPointerVector<EventRequest>(false, true);
	m_threads = new IbisPointerVector<RequestThread>(false, true);
	m_queue = new EventQueueAdapter();
	m_taskThread = new TaskThread(this);
	m_listAccountId = -1;
	m_listFolderId = 0;
	m_messages = new IbisPointerVector<EmailMessageStatus>(false, true);
	m_listVersion = 0;
	m_loadingMessageId = -1;
	m_searchConditions = NULL;
	m_searchProgress = 0;
}

void WorkerThread::AbortAll(int keepSequenceId)
{
	IbisScopedLock lock(m_mutex);
	for (int i = m_threads->GetCount() - 1; i >= 0; --i) {
		RequestThread *thread = m_threads->GetAt(i);
		if (thread->GetSequenceId() != keepSequenceId) {
			thread->Abort();
			thread->Join();
		}
	}
	for (int i = m_requests->GetCount() - 1; i >= 0; --i) {
		EventRequest *request = m_requests->GetAt(i);
		request->Abort();
		m_requests->RemoveRange(i, i + 1);
		if (request)
			delete request;
	}
	m_requests->DeleteAll();
}

WorkerThread::~WorkerThread()
{
	AbortAll(-1);
	Stop();
	Join();
	if (m_requests) {
		delete m_requests;
		m_requests = NULL;
	}
	if (m_threads) {
		delete m_threads;
		m_threads = NULL;
	}
	if (m_taskThread) {
		delete m_taskThread;
		m_taskThread = NULL;
	}
	if (m_queue) {
		delete m_queue;
		m_queue = NULL;
	}
	if (m_messages) {
		delete m_messages;
		m_messages = NULL;
	}
	if (m_searchConditions) {
		delete m_searchConditions;
		m_searchConditions = NULL;
	}
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

void WorkerThread::RemoveFinishedThreads()
{
	IbisScopedLock lock(m_mutex);
	for (int i = m_threads->GetCount() - 1; i >= 0; --i) {
		RequestThread *thread = m_threads->GetAt(i);
		if (!thread->IsFinished())
			continue;
		m_threads->RemoveRange(i, i + 1);
		if (thread)
			delete thread;
	}
}

void WorkerThread::Run()
{
	while (!m_isFinished) {
		RemoveFinishedThreads();
		if (m_threads->GetCount() < 3) {
			IbisScopedLock lock(m_mutex);
			if (m_requests->GetCount() > 0) {
				EventRequest *request = m_requests->GetAt(0);
				m_requests->RemoveRange(0, 1);
				RequestThread *thread = new RequestThread(this, request, m_mutex);
				m_threads->Add(thread);
				thread->Start();
			}
		}
		Sleep(10);
	}
	IbisScopedLock lock(m_mutex);
	for (int i = m_threads->GetCount() - 1; i >= 0; --i)
		m_threads->DeleteRange(i, i + 1);
	m_threads->DeleteAll();
}

int WorkerThread::AddRequest(EventRequest *request)
{
	IbisScopedLock lock(m_mutex);
	m_requests->Add(request);
	return 0;
}

void WorkerThread::PushResult(EventResultBase *result)
{
	IbisScopedLock lock(m_mutex);
	m_queue->Push(result);
}

void WorkerThread::CancelAll()
{
	IbisScopedLock lock(m_mutex);
	for (int i = m_threads->GetCount() - 1; i >= 0; --i)
		m_threads->GetAt(i)->Cancel();
	for (int i = m_requests->GetCount() - 1; i >= 0; --i) {
		EventRequest *request = m_requests->GetAt(i);
		request->Cancel();
		m_requests->RemoveRange(i, i + 1);
		if (request)
			delete request;
	}
	m_requests->DeleteAll();
}

void WorkerThread::Cancel(int sequenceId)
{
	IbisScopedLock lock(m_mutex);
	for (int i = m_threads->GetCount() - 1; i >= 0; --i) {
		RequestThread *thread = m_threads->GetAt(i);
		if (thread->GetSequenceId() == sequenceId) {
			thread->Cancel();
			return;
		}
	}
	for (int i = m_requests->GetCount() - 1; i >= 0; --i) {
		EventRequest *request = m_requests->GetAt(i);
		if (request->GetSequenceId() == sequenceId) {
			request->Cancel();
			m_requests->RemoveRange(i, i + 1);
			OnSuccess(request, request->GetStartEventId(), NULL);
			OnCancel(request, request->GetEventId());
			if (request)
				delete request;
			return;
		}
	}
}

int WorkerThread::GetRequestCount()
{
	IbisScopedLock lock(m_mutex);
	return m_threads->GetCount() + m_requests->GetCount();
}

int WorkerThread::InsertMessageStatus(EmailMessageStatus *status, int index)
{
	if (index < 0)
		return -1;
	if (index < m_messages->GetCount())
		m_messages->InsertAt(index, status);
	else
		m_messages->Add(status);
	return 0;
}

int WorkerThread::FindInsertPosition(EmailMessageStatus *status)
{
	if (m_messages == NULL || status == NULL)
		return -1;
	if (status->accountId != m_listAccountId || status->folderId != m_listFolderId)
		return -1;
	for (int i = 0; i < m_messages->GetCount(); ++i) {
		if (m_messages->GetAt(i)->messageId == status->messageId)
			return -2;
	}
	int count = m_messages->GetCount();
	if (status->sortKey == NULL)
		return count;
	const char *key = status->sortKey->GetString();
	if (key == NULL || email_strlen(key) == 0)
		return count;
	int keyLength = email_strlen(key);
	bool ascending = true;
	if (m_listSortType == 1 || m_listSortType == 3 || m_listSortType == 5)
		ascending = false;
	int position = 0;
	while (position < m_messages->GetCount()) {
		if (m_messages->GetAt(position) == NULL)
			break;
		StringBase *entryKey = m_messages->GetAt(position)->sortKey;
		const char *text;
		if (entryKey != NULL && (text = entryKey->GetString()) != NULL && email_strlen(text) != 0) {
			int length = email_strlen(text);
			int compareLength = length > keyLength ? keyLength : length;
			int diff = email_memcmp(text, key, compareLength);
			int entryId = m_messages->GetAt(position)->messageId;
			if (ascending) {
				if (diff == 0 && ((length == keyLength && status->messageId < entryId) ||
						  length > keyLength))
					return position;
				if (diff > 0)
					return position;
			} else {
				if (diff == 0 && ((length == keyLength && status->messageId > entryId) ||
						  length < keyLength))
					return position;
				if (diff < 0)
					return position;
			}
		}
		if (++position == count)
			return position;
	}
	return position;
}

int WorkerThread::FindMessageStatus(EmailMessageStatus *status)
{
	if (m_messages == NULL || status == NULL)
		return -1;
	if (status->accountId != m_listAccountId || status->folderId != m_listFolderId)
		return -1;
	for (int i = 0; i < m_messages->GetCount(); ++i) {
		if (m_messages->GetAt(i)->messageId == status->messageId)
			return i;
	}
	return -2;
}

int WorkerThread::ReplaceMessageStatus(EmailMessageStatus *status, int index)
{
	if (index >= 0 && index < m_messages->GetCount()) {
		m_messages->DeleteRange(index, index + 1);
		if (index < m_messages->GetCount())
			m_messages->InsertAt(index, status);
		else
			m_messages->Add(status);
		return 0;
	}
	return -1;
}

int WorkerThread::RemoveMessageStatus(int accountId, int folderId, int messageId, int *index)
{
	if (m_messages == NULL || index == NULL)
		return -1;
	if (accountId != m_listAccountId || folderId != m_listFolderId) {
		*index = -1;
		return -1;
	}
	for (int i = 0; i < m_messages->GetCount(); ++i) {
		if (m_messages->GetAt(i)->messageId == messageId) {
			m_messages->DeleteRange(i, i + 1);
			*index = i;
			return 0;
		}
	}
	return 0;
}

int WorkerThread::FindMessageIndex(int messageId)
{
	if (m_messages == NULL)
		return -1;
	for (int i = 0; i < m_messages->GetCount(); ++i) {
		if (m_messages->GetAt(i)->messageId == messageId)
			return i;
	}
	return -1;
}

int WorkerThread::RemoveLastMessageStatus(int accountId, int folderId)
{
	if (m_messages == NULL)
		return -1;
	if (accountId != m_listAccountId || folderId != m_listFolderId)
		return -1;
	int last = m_messages->GetCount() - 1;
	if (last < 0)
		return -1;
	m_messages->DeleteRange(last, last + 1);
	return last;
}

void WorkerThread::ResetMessageList()
{
	if (m_messages)
		m_messages->DeleteAll();
	m_listAccountId = -1;
	m_listFolderId = -6;
	m_listSortType = 1;
	m_listSearchType = 0;
	if (m_listSearchKeyword) {
		delete m_listSearchKeyword;
		m_listSearchKeyword = NULL;
	}
	m_listLoaded = false;
	++m_listVersion;
}

void WorkerThread::SetLoadingMessageId(int messageId)
{
	IbisScopedLock lock(g_env.m_messageIdMutex);
	m_loadingMessageId = messageId;
}

bool WorkerThread::IsLoadingMessageId(int messageId)
{
	IbisScopedLock lock(g_env.m_messageIdMutex);
	bool loading = false;
	if (m_loadingMessageId == messageId)
		loading = true;
	return loading;
}

int WorkerThread::ClearSearchConditions()
{
	if (m_searchConditions) {
		delete m_searchConditions;
		m_searchConditions = NULL;
	}
	m_searchProgress = 0;
	return 0;
}

int WorkerThread::ResetSearchConditions()
{
	if (m_searchConditions) {
		delete m_searchConditions;
		m_searchConditions = NULL;
		m_searchProgress = 0;
	}
	m_searchConditions = new IbisPointerVector<EmailSearchCondition>(false, true);
	m_searchProgress = 0;
	return 0;
}

void WorkerThread::AddSearchCondition(int messageId)
{
	if (m_searchConditions == NULL)
		return;
	EmailSearchCondition *condition = new EmailSearchCondition();
	condition->headerMatched = true;
	condition->messageId = messageId;
	condition->matched = true;
	m_searchConditions->Add(condition);
}

EmailSearchCondition *WorkerThread::GetSearchCondition(int index)
{
	if (m_searchConditions == NULL)
		return NULL;
	return m_searchConditions->GetAt(index);
}

int WorkerThread::GetSearchConditionCount()
{
	if (m_searchConditions == NULL)
		return 0;
	return m_searchConditions->GetCount();
}

void WorkerThread::SetSearchCondition(int messageId, int index, int matchType, const char *keyword)
{
	if (m_searchConditions == NULL)
		return;
	int count = m_searchConditions->GetCount();
	for (int i = 0; i < count; ++i) {
		EmailSearchCondition *condition = GetSearchCondition(i);
		if (condition != NULL && condition->messageId == messageId) {
			condition = GetSearchCondition(i);
			if (!condition->headerMatched) {
				condition->SetMatchType(index, matchType);
				condition->AppendKeyword(index, keyword);
			}
			return;
		}
	}
	EmailSearchCondition *condition = new EmailSearchCondition();
	condition->messageId = messageId;
	condition->SetMatchType(index, matchType);
	condition->AppendKeyword(index, keyword);
	m_searchConditions->Add(condition);
}

inline void WorkerThread::TakeConsoleInfo(EventRequest *request, EventResultBase *result)
{
	bool hasConsoleInfo = request->HasConsoleInfo();
	EmailConsoleInfo *consoleInfo = request->m_consoleInfo;
	if (hasConsoleInfo) {
		if (result->consoleInfo)
			delete result->consoleInfo;
		result->consoleInfo = consoleInfo;
	} else if (consoleInfo) {
		delete consoleInfo;
		request->m_consoleInfo = NULL;
	}
}

inline void WorkerThread::QueueResult(EventRequest *request, EventResultBase *result)
{
	IbisScopedLock lock(m_mutex);
	if (!request->IsCanceled(false))
		m_queue->Push(result);
	else if (result->error == 0x80106A02)
		m_queue->Push(result);
	else
		m_queue->Push(result);
}

void WorkerThread::OnStart(EventRequest *request, int eventId)
{
	if (request->IsAborted())
		return;
	EventResultBase *result = new EventResultBase(request->GetSequenceId(), eventId, NULL);
	QueueResult(request, result);
}

void WorkerThread::OnCancel(EventRequest *request, int eventId)
{
	if (request->IsAborted())
		return;
	EventResultBase *result =
		new EventResultBase(request->GetSequenceId(), eventId, 0x80106A02, 0, NULL, NULL, 0);
	TakeConsoleInfo(request, result);
	QueueResult(request, result);
}

void WorkerThread::OnError(EventRequest *request, int eventId, int error, int detail,
			   StringBase *message, const char *file, int line)
{
	if (request->IsAborted())
		return;
	if (request->IsCanceled(false)) {
		OnCancel(request, eventId);
		return;
	}
	EventResultBase *result = new EventResultBase(
		request->GetSequenceId(), eventId, error, detail,
		(message != NULL && message->GetLength() > 0) ? message->GetString() : NULL, file,
		line);
	TakeConsoleInfo(request, result);
	QueueResult(request, result);
}

void WorkerThread::OnSuccess(EventRequest *request, int eventId, IbisObject *data)
{
	if (request->IsAborted())
		return;
	EventResultBase *result = new EventResultBase(request->GetSequenceId(), eventId, data);
	QueueResult(request, result);
}

void WorkerThread::OnComplete(EventRequest *request, int eventId, IbisObject *data)
{
	if (request->IsAborted())
		return;
	if (request->IsCanceled(false)) {
		OnCancel(request, eventId);
		return;
	}
	EventResultBase *result = new EventResultBase(request->GetSequenceId(), eventId, data);
	TakeConsoleInfo(request, result);
	QueueResult(request, result);
}
