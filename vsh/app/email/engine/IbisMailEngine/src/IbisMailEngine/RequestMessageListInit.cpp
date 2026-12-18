#include "RequestMessageListInit.h"
#include "EventResult.h"
#include "WorkerThread.h"
#include "../Data/MessageStatus.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageListInit.cpp")

RequestMessageListInit::RequestMessageListInit(int sequenceId)
	: EventRequest(sequenceId, 1090, 1091)
	, m_accountId(0)
	, m_folderId(0)
	, m_sortType(0)
	, m_worker(NULL)
{
}

void RequestMessageListInit::ClearParameter()
{
	m_worker = NULL;
}

RequestMessageListInit::~RequestMessageListInit()
{
	m_worker = NULL;
}

__attribute__((noinline)) int RequestMessageListInit::LoadMessageList(SqliteDatabase *db)
{
	IbisAutoPtr<StringBase> sql(new StringBase(SqlQuery::SelectMessageHeadersPaged(), -1));
	switch (m_sortType) {
	case 0:
		sql.Reset(sql->Replace(":SortKey", "`SentDate` ASC, `MessageID` ASC"));
		break;
	case 1:
		sql.Reset(sql->Replace(":SortKey", "`SentDate` DESC, `MessageID` DESC"));
		break;
	case 2:
		sql.Reset(sql->Replace(":SortKey", "`From` ASC, `MessageID` ASC"));
		break;
	case 3:
		sql.Reset(sql->Replace(":SortKey", "`From` DESC, `MessageID` DESC"));
		break;
	case 4:
		sql.Reset(sql->Replace(":SortKey", "`Subject` ASC, `MessageID` ASC"));
		break;
	case 5:
		sql.Reset(sql->Replace(":SortKey", "`Subject` DESC, `MessageID` DESC"));
		break;
	default:
		sql.Reset(sql->Replace(":SortKey", ""));
		break;
	}

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> statement;
	int ret = db->PrepareStatement(statement.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	statement->BindInt(":AccountID", m_accountId);
	statement->BindInt(":FolderID", m_folderId);
	statement->BindInt(":DownloadedFlag", -3);
	statement->BindInt(":Limit", g_env.m_syncMessageCount);
	IbisAutoPtr<SqliteResultSet> rows;
	ret = 0;
	ret = statement->ExecuteQuery(rows.GetAddress());
	if (ret != 0) {
		statement->Close();
		db->Unlock();
		return ret;
	}
	if (!rows.Get()) {
		statement->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}

	while (rows->Next(&ret)) {
		IbisAutoPtr<IbisInteger> accountId(rows->GetInt(0, &ret));
		IbisAutoPtr<IbisInteger> folderId(rows->GetInt(1, &ret));
		IbisAutoPtr<IbisInteger> messageId(rows->GetInt(2, &ret));
		IbisAutoPtr<StringBase> sortKey;
		switch (m_sortType) {
		case 0:
		case 1:
			sortKey.Reset(rows->GetString(3, &ret));
			break;
		case 2:
		case 3:
			sortKey.Reset(rows->GetString(4, &ret));
			break;
		case 4:
		case 5:
			sortKey.Reset(rows->GetString(5, &ret));
			break;
		}
		IbisAutoPtr<IbisInteger> flags(rows->GetInt(6, &ret));
		if (ret != 0)
			break;

		EmailMessageStatus *status = new EmailMessageStatus();
		status->accountId = accountId->value;
		status->folderId = folderId->value;
		status->messageId = messageId->value;
		if (status->sortKey)
			delete status->sortKey;
		status->sortKey = sortKey.Release();
		if ((flags->value & 1) != 0)
			status->flags |= 1;
		else
			status->flags &= ~1;
		m_worker->m_messages->Add(status);
	}

	statement->Close();
	db->Unlock();
	if (ret == 0) {
		m_worker->m_listAccountId = m_accountId;
		m_worker->m_listFolderId = m_folderId;
		m_worker->m_listSortType = m_sortType;
	}
	return ret;
}

bool RequestMessageListInit::Execute(EventListener *listener)
{
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 80);
		return false;
	}

	IbisAutoPtr<SceEmailMessageListInitResult> result(new SceEmailMessageListInitResult());
	db.Get()->Lock();
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		m_worker->ResetMessageList();
		int ret = LoadMessageList(db.operator->());
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 96);
			db.Get()->Unlock();
			return false;
		}
		if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			db.Get()->Unlock();
			return false;
		}

		result->SetCount(m_worker->m_messages->GetCount());
		result->SetListID(m_worker->m_listVersion);
		m_worker->m_listLoaded = true;
		db.Get()->Unlock();
	}

	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), result.Release());
	return true;
}

bool RequestMessageListInit::CheckParameter(EventListener *listener)
{
	return false;
}
