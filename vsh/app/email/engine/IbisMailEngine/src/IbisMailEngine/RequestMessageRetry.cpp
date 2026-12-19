#include "RequestMessageRetry.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Protocol/ReceiveClientBase.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageRetry.cpp")

RequestMessageRetry::RequestMessageRetry(int sequenceId)
	: RequestMessageReceiveBase(sequenceId, 1250, 1257)
	, m_accountId(0)
	, m_folderId(0)
	, m_messageId(0)
	, m_listener(NULL)
	, m_worker(NULL)
{
}

void RequestMessageRetry::ClearParameter()
{
}

RequestMessageRetry::~RequestMessageRetry()
{
}

int RequestMessageRetry::ReceivePop3Message(SqliteDatabase *db,
					    IbisPointerVector<Pop3UidlEntry> *uidlList,
					    StringBase *uid)
{
	int msgNum = -1;
	for (int i = 0; i < uidlList->GetCount(); ++i) {
		if (uidlList->GetAt(i)->uid->Equals(uid)) {
			msgNum = uidlList->GetAt(i)->msgNum;
			break;
		}
	}
	if (msgNum == -1)
		return static_cast<int>(0x80106A01u);

	int ret = 0;
	IbisAutoPtr<ReceiveClientBase> client(
		g_env.m_receiveManager->CreateReceiveClient(m_accountId, 2, &ret));
	if (ret < 0)
		return ret;

	client->SetAccountId(m_accountId);
	client->SetFolderId(-1);
	client->SetMessageId(msgNum);
	client->SetStatusCode(m_messageId);
	client->SetMessageUid(uid->GetString());
	ret = client->ReceiveMessageBody(db);
	if (ret < 0)
		return ret;
	return 0;
}

int RequestMessageRetry::GetMessageUid(SqliteDatabase *db, StringBase *outUid)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageUids(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_messageId);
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
		return static_cast<int>(0x80106A04u);
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<StringBase> uid(rs->GetString(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		outUid->Clear();
		outUid->Append(uid.Get());
	} else {
		ret = static_cast<int>(0x80106A95u);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestMessageRetry::RetryPop3(EventListener *listener, SqliteDatabase *db)
{
	IbisAutoPtr<IbisPointerVector<Pop3UidlEntry> > uidlList(
		new IbisPointerVector<Pop3UidlEntry>());
	if (g_env.m_receiveManager->Pop3UidlList(m_accountId, uidlList.Get()) != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A01u), 0, NULL,
					  REQUEST_SOURCE, 254);
		return -1;
	}
	if (uidlList->GetCount() == 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A01u), 0, NULL,
					  REQUEST_SOURCE, 231);
		return -1;
	}

	IbisAutoPtr<StringBase> uid(new StringBase());
	int ret = GetMessageUid(db, uid.Get());
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 238);
		return -1;
	}
	if (uid.Get() == NULL || uid->GetLength() == 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A01u), 0, NULL,
					  REQUEST_SOURCE, 243);
		return -1;
	}
	ret = ReceivePop3Message(db, uidlList.Get(), uid.Get());
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 250);
		return -1;
	}
	return 0;
}

int RequestMessageRetry::GetFolderInfo(SqliteDatabase *db, EmailFolder *folder)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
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
		return static_cast<int>(0x80106A04u);
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> folderUid(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> folderName(rs->GetString(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> folderPath(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadDisplayFlag(rs->GetInt(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}

		folder->accountId = m_accountId;
		folder->folderId = folderId->value;
		folder->SetFolderUid(folderUid->GetString(), folderUid->GetLength());
		folder->SetFolderName(folderName->GetString(), folderName->GetLength());
		folder->parentId = parentId->value;
		folder->SetFolderPath(folderPath->GetString(), folderPath->GetLength());
		folder->unreadCount = unreadCount->value;
		folder->unreadCountDisplayFlag = unreadDisplayFlag->value;
		folder->flags = flags->value;
	} else {
		ret = static_cast<int>(0x80106A92u);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestMessageRetry::Execute(EventListener *listener)
{
	if (listener != NULL)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	m_listener = listener;
	int ret = 0;
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL,
					  REQUEST_SOURCE, 87);
		return false;
	}

	bool enabled = IsEnabledAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 94);
		return false;
	}
	if (!enabled) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A91u), 0, NULL,
					  REQUEST_SOURCE, 98);
		return false;
	}

	bool isImap = IsImapAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 105);
		return false;
	}
	if (isImap) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A03u), 0, NULL,
					  REQUEST_SOURCE, 109);
		return false;
	}
	if (m_folderId != -1) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106AA2u), 0, NULL,
					  REQUEST_SOURCE, 114);
		return false;
	}

	IbisAutoPtr<EmailFolder> folder(new EmailFolder());
	ret = GetFolderInfo(db.operator->(), folder.Get());
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 123);
		return false;
	}

	ret = CheckMessageExists(db.operator->(), m_accountId, m_folderId, m_messageId);
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 130);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	ret = AcquireReceiveConnection(db.operator->(), m_accountId, listener, this);
	if (ret != 0)
		return false;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &ret));
	if (ret != 0)
		return false;

	ret = SetMessageFlag(db.operator->(), m_accountId, m_folderId, m_messageId, false);
	if (ret < 0)
		return true;

	if (account->type == 1)
		ret = RetryPop3(listener, db.operator->());
	if (ret != 0)
		return false;

	if (listener != NULL)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

void RequestMessageRetry::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1252, NULL);
		break;
	case 1:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1253, NULL);
		break;
	case 2:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1254, NULL);
		break;
	case 3:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1255, NULL);
		break;
	default:
		break;
	}
}

bool RequestMessageRetry::CheckParameter(EventListener *listener)
{
	(void)listener;
	return false;
}
