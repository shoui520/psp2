#include "RequestMessageListSearch2.h"
#include "PRXMain.h"
#include "SearchThread.h"
#include "WorkerThread.h"
#include "../Data/Message.h"
#include "../Data/MessageStatus.h"
#include "../Data/SearchCondition.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <ces/libces_ucs.h>
#include <libkernel/libkernel.h>
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageListSearch2.cpp")

#define SEARCH_FLAG_FROM 0x01
#define SEARCH_FLAG_TO 0x02
#define SEARCH_FLAG_CC 0x04
#define SEARCH_FLAG_BCC 0x08
#define SEARCH_FLAG_SUBJECT 0x10
#define SEARCH_FLAG_BODY 0x20
#define SEARCH_FLAG_HEADERS                                                                    \
	(SEARCH_FLAG_FROM | SEARCH_FLAG_TO | SEARCH_FLAG_CC | SEARCH_FLAG_BCC | SEARCH_FLAG_SUBJECT)

#define SEARCH_PROGRESS_HEADERS 0x02
#define SEARCH_PROGRESS_MATCHED 0x04
#define SEARCH_PROGRESS_PARTS 0x08
#define SEARCH_PROGRESS_BODIES 0x10

#define SEARCH_THREAD_STACK_SIZE 0x1000
#define SEARCH_THREAD_POLL_MILLIS 1

void RequestMessageListSearch2::Init()
{
	m_accountId = 0;
	m_folderId = 0;
	m_searchFlags = 0;
	m_matchCount = 0;
	m_worker = NULL;
	m_listener = NULL;
	email_memset(m_keyword, 0, sizeof(m_keyword));
	m_maxCount = 0;
	m_db = NULL;
	m_complete = 0;
	for (int i = 0; i < SEARCH_THREAD_COUNT; i++) {
		sceClibSnprintf(m_threads[i].name, sizeof(m_threads[i].name), "%s%02d",
				"SceEmailEngineSearchThread", i + 1);
		m_threads[i].thread = NULL;
	}
}

RequestMessageListSearch2::RequestMessageListSearch2(int sequenceId)
	: EventRequest(sequenceId, 1660, 1662)
{
	Init();
	m_maxCount = g_env.m_syncMessageCount;
	m_progressEventId = 1661;
}

RequestMessageListSearch2::RequestMessageListSearch2(int sequenceId, int startEventId, int eventId)
	: EventRequest(sequenceId, startEventId, eventId)
{
	Init();
	m_maxCount = g_env.m_syncMessageCount;
	m_progressEventId = 1661;
}

void RequestMessageListSearch2::ClearParameter()
{
	for (int i = 0; i < SEARCH_THREAD_COUNT; i++) {
		if (m_threads[i].thread) {
			delete m_threads[i].thread;
			m_threads[i].thread = NULL;
		}
	}
}

RequestMessageListSearch2::~RequestMessageListSearch2()
{
	ClearParameter();
}

bool RequestMessageListSearch2::CheckParameter(EventListener *listener)
{
	if (m_accountId < 0 || m_folderId == 0 || m_worker == NULL || m_listener == NULL ||
	    m_searchFlags == 0 || m_keyword[0] == '\0')
		return true;
	return false;
}

void RequestMessageListSearch2::NotifyCancel()
{
	if (m_listener)
		m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
	m_worker->ClearSearchConditions();
}

void RequestMessageListSearch2::NotifyError(int error)
{
	if (m_listener)
		m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), error, 0, NULL,
				    REQUEST_SOURCE, 116);
	m_worker->ClearSearchConditions();
}

int RequestMessageListSearch2::GetMessage(int messageId, EmailMessageStatus *status,
					  EmailMessage *message)
{
	SqliteDatabase *db = m_db;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageList(5));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", messageId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> accountId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> messageIdValue(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> uid(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> from(rs->GetString(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> to(rs->GetString(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> cc(rs->GetString(9, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> bcc(rs->GetString(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> receivedDate(rs->GetString(17, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> references(rs->GetString(19, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachCount(rs->GetInt(23, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> charset(rs->GetString(22, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(24, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(25, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(messageIdValue->value);
		message->SetUid(uid->GetString());
		message->SetFromAddress(from->GetString());
		message->SetToAddress(to->GetString());
		message->SetCcAddress(cc->GetString());
		message->SetBccAddress(bcc->GetString());
		message->SetReceivedDate(receivedDate->GetString());
		message->SetReferences(references->GetString());
		message->attachCount = attachCount->value;
		message->SetCharset(charset->GetString());
		message->flags = flags->value;
		status->accountId = accountId->value;
		status->folderId = folderId->value;
		status->messageId = messageIdValue->value;
		StringBase *sortKey = new StringBase(references->GetString(), -1);
		delete status->sortKey;
		status->sortKey = sortKey;
	} else {
		ret = 0x80106A95;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestMessageListSearch2::ProcessMessage(int messageId)
{
	if (m_listener == NULL)
		return 0x80106A04;
	IbisScopedLock lock(g_env.m_messageBufferMutex);
	if (IsCanceled(false))
		return 0x80106A02;
	if (m_complete == 1)
		return 1;
	EmailMessageStatus *status = new EmailMessageStatus();
	EmailMessage *message = new EmailMessage();
	int ret = GetMessage(messageId, status, message);
	if (ret != 0)
		return ret;
	ret = InsertMessageStatus(status, message, m_listener, m_progressEventId, NULL, false);
	if (ret < 0)
		return ret;
	if (++m_matchCount >= m_maxCount)
		m_complete = 1;
	return 0;
}

int RequestMessageListSearch2::SearchCallback(int messageId, void *arg)
{
	RequestMessageListSearch2 *request = (RequestMessageListSearch2 *)arg;
	int ret = 0;
	if (request)
		ret = request->ProcessMessage(messageId);
	return ret;
}

inline int RequestMessageListSearch2::CreateSearchThreads()
{
	for (int i = 0; i < SEARCH_THREAD_COUNT; i++) {
		m_threads[i].thread = new SearchThread(m_threads[i].name, SEARCH_THREAD_STACK_SIZE,
						       g_env.m_requestThread.priority,
						       g_env.m_requestThread.cpuMask, i);
		if (m_threads[i].thread == NULL)
			return 0x80106A04;
		int ret = m_threads[i].thread->Initialize(m_keyword, email_strlen(m_keyword),
							  SearchCallback, this);
		if (ret != 0)
			return ret;
	}
	return 0;
}

inline void RequestMessageListSearch2::DeleteSearchThreads()
{
	for (int i = 0; i < SEARCH_THREAD_COUNT; i++) {
		if (m_threads[i].thread) {
			delete m_threads[i].thread;
			m_threads[i].thread = NULL;
		}
	}
}

inline void RequestMessageListSearch2::WaitSearchThreads()
{
	for (int i = 0; i < SEARCH_THREAD_COUNT; i++) {
		for (;;) {
			if (m_threads[i].thread->m_state != SEARCH_STATE_SEARCHING)
				break;
			IbisThread::Sleep(SEARCH_THREAD_POLL_MILLIS);
		}
	}
}

inline int RequestMessageListSearch2::StartSearch(EmailSearchCondition *condition, bool *busy)
{
	int ret = 0;
	int index = -1;
	for (int i = 0; i < SEARCH_THREAD_COUNT; i++) {
		SearchThread *thread = m_threads[i].thread;
		if (thread->m_state == SEARCH_STATE_ERROR)
			return thread->m_error;
		if (thread->m_state == SEARCH_STATE_WAITING) {
			index = i;
			break;
		}
	}
	if (index < 0) {
		*busy = true;
		return ret;
	}
	ret = m_threads[index].thread->Search(condition);
	if (ret != 0)
		return ret;
	return ret;
}

int RequestMessageListSearch2::SearchBodies()
{
	if (m_worker->m_searchProgress & SEARCH_PROGRESS_BODIES)
		return 0;
	int ret = CreateSearchThreads();
	if (ret != 0) {
		DeleteSearchThreads();
		return ret;
	}
	int count = m_worker->GetSearchConditionCount();
	int index = 0;
	while (index < count) {
		if (IsCanceled(false)) {
			ret = 0x80106A02;
			break;
		}
		if (m_complete == 1) {
			WaitSearchThreads();
			DeleteSearchThreads();
			return ret;
		}
		EmailSearchCondition *condition = m_worker->GetSearchCondition(index);
		if (condition == NULL) {
			ret = 0x80106A04;
			break;
		}
		if (condition->searched) {
			index++;
			continue;
		}
		bool busy = false;
		ret = StartSearch(condition, &busy);
		if (ret != 0)
			break;
		if (busy)
			IbisThread::Sleep(SEARCH_THREAD_POLL_MILLIS);
		else
			index++;
	}
	WaitSearchThreads();
	DeleteSearchThreads();
	m_worker->m_searchProgress |= SEARCH_PROGRESS_BODIES;
	return ret;
}

int RequestMessageListSearch2::LoadBodyParts()
{
	int ret = 0;
	if (m_worker->m_searchProgress & SEARCH_PROGRESS_PARTS)
		return 0;
	SqliteDatabase *db = m_db;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectDownloadedBodyParts());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":DownloadedFlag", 1);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> partIndex(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> charset(rs->GetString(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> filePath(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		int charsetId = CharsetConverter::GetCharsetId(charset->GetString());
		m_worker->SetSearchCondition(messageId->value, partIndex->value, charsetId,
					     filePath->GetString());
	}
	stmt->Close();
	db->Unlock();
	m_worker->m_searchProgress |= SEARCH_PROGRESS_PARTS;
	return ret;
}

int RequestMessageListSearch2::ProcessMatched()
{
	if (m_worker->m_searchProgress & SEARCH_PROGRESS_MATCHED)
		return 0;
	int count = m_worker->GetSearchConditionCount();
	for (int i = 0; i < count; i++) {
		if (m_complete == 1)
			return 0;
		EmailSearchCondition *condition = m_worker->GetSearchCondition(i);
		if (!condition->searched) {
			int ret = ProcessMessage(condition->messageId);
			if (ret != 0)
				return ret;
			condition->searched = true;
		}
	}
	m_worker->m_searchProgress |= SEARCH_PROGRESS_MATCHED;
	return 0;
}

static StringBase *CreateLikePattern(const char *keyword, int *error)
{
	*error = 0;
	if (keyword == NULL)
		return new StringBase();
	StringBase *pattern = new StringBase(keyword, -1);
	const uint8_t *text = (const uint8_t *)keyword;
	unsigned int length = 0;
	int size = email_strlen(keyword);
	int escaped = 0;
	for (int i = 0; i < size; i += length) {
		int ret = sceCesUtf8CheckCode(text + i, 4, &length);
		if (ret < 0) {
			*error = ret;
			delete pattern;
			return NULL;
		}
		if (length == 1 && (text[i] == '$' || text[i] == '_' || text[i] == '%')) {
			pattern->Insert(escaped + i, '$');
			escaped++;
		}
	}
	return pattern;
}

int RequestMessageListSearch2::SearchHeaders()
{
	int ret = 0;
	if (m_worker->m_searchProgress & SEARCH_PROGRESS_HEADERS)
		return 0;
	SqliteDatabase *db = m_db;
	db->Lock();
	IbisAutoPtr<StringBase> query(new StringBase(SqlQuery::SelectMessageIdsAndDates(), -1));
	IbisAutoPtr<StringBase> like(new StringBase("'%' || :SearchKey || '%' ESCAPE '$' ", -1));
	IbisAutoPtr<StringBase> pattern(CreateLikePattern(m_keyword, &ret));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	query->Append(" AND ( ");
	int terms = 0;
	if (m_searchFlags & SEARCH_FLAG_FROM) {
		if (terms++ != 0)
			query->Append("OR ");
		query->Append("`From` LIKE ");
		query->Append(like.Get());
	}
	if (m_searchFlags & SEARCH_FLAG_TO) {
		if (terms++ != 0)
			query->Append("OR ");
		query->Append("`To` LIKE ");
		query->Append(like.Get());
	}
	if (m_searchFlags & SEARCH_FLAG_CC) {
		if (terms++ != 0)
			query->Append("OR ");
		query->Append("`Cc` LIKE ");
		query->Append(like.Get());
	}
	if (m_searchFlags & SEARCH_FLAG_BCC) {
		if (terms++ != 0)
			query->Append("OR ");
		query->Append("`Bcc` LIKE ");
		query->Append(like.Get());
	}
	if (m_searchFlags & SEARCH_FLAG_SUBJECT) {
		if (terms++ != 0)
			query->Append("OR ");
		query->Append("`Subject` LIKE ");
		query->Append(like.Get());
	}
	query->Append(") ");
	query->Append("ORDER BY SentDate DESC ");
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), query->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindText(":SearchKey", pattern->GetString());
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0;
	}
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> sentDate(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		m_worker->AddSearchCondition(messageId->value);
	}
	stmt->Close();
	db->Unlock();
	m_worker->m_searchProgress |= SEARCH_PROGRESS_HEADERS;
	return ret;
}

bool RequestMessageListSearch2::Execute(EventListener *listener)
{
	m_listener = listener;
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		NotifyCancel();
		return false;
	}
	if (CheckParameter(listener)) {
		NotifyError(0x80106A03);
		return false;
	}
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 207);
		return false;
	}
	m_db = db.operator->();
	m_worker->m_messages->DeleteAll();
	m_worker->ResetSearchConditions();
	m_worker->m_listSearchType = m_searchFlags;
	m_worker->SetListSearchKeyword(new StringBase(m_keyword, -1));
	if (m_searchFlags & SEARCH_FLAG_HEADERS) {
		int ret = SearchHeaders();
		if (ret != 0) {
			NotifyError(ret);
			return false;
		}
		ret = ProcessMatched();
		if (ret != 0) {
			if (ret == 0x80106A02)
				NotifyCancel();
			else
				NotifyError(ret);
			return false;
		}
	}
	if (m_complete != 1 && (m_searchFlags & SEARCH_FLAG_BODY)) {
		int ret = LoadBodyParts();
		if (ret != 0) {
			NotifyError(ret);
			return false;
		}
		ret = SearchBodies();
		if (ret != 0) {
			if (ret == 0x80106A02)
				NotifyCancel();
			else
				NotifyError(ret);
			return false;
		}
	}
	int hasMore = 1;
	if (m_complete == 0) {
		m_worker->ClearSearchConditions();
		hasMore = 0;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(),
				     new IbisInteger(hasMore));
	return true;
}
