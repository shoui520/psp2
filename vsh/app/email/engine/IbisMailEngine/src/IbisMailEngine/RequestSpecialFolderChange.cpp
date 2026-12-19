#include "RequestSpecialFolderChange.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include "../Utility/Thread.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSpecialFolderChange.cpp")

RequestSpecialFolderChange::RequestSpecialFolderChange(int sequenceId)
	: EventRequest(sequenceId, 450, 451)
{
	m_accountId = 0;
	m_specialFolderId = -6;
	m_folderId = -6;
}

void RequestSpecialFolderChange::ClearParameter()
{
}

RequestSpecialFolderChange::~RequestSpecialFolderChange()
{
}

void RequestSpecialFolderChange::SetAccountProcessStatus(int accountId, int status)
{
	IbisScopedLock lock(g_env.m_accountStatusMutex);
	static_cast<IbisHashtable<StringBase, IbisInteger> *>(g_env.m_accountStatusMap)
		->Put(StringBase::ValueOf(accountId), new IbisInteger(status));
}

int RequestSpecialFolderChange::ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId,
							       int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageListDownloadedFlag(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestSpecialFolderChange::ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId,
							       int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartDownloadedFlag(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestSpecialFolderChange::GetOldestMessageId(SqliteDatabase *db, int accountId, int folderId,
						   int *outMessageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectOldestMessage(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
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
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*outMessageId = messageId->value;
	} else {
		ret = 0x80106A91;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestSpecialFolderChange::UpdateFolderId(SqliteDatabase *db, EventListener *listener,
					       int srcFolderId, int dstFolderId, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderIdAcrossTables(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":DestFolderID", dstFolderId);
	stmt->BindInt(":SrcFolderID", srcFolderId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

void RequestSpecialFolderChange::DeleteFolder(SqliteDatabase *db, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteFolder(1));
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		*outError = count;
	else
		*outError = 0;
}

int RequestSpecialFolderChange::UpdateParentFolderId(SqliteDatabase *db, EventListener *listener,
						     int folderId, int parentFolderId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateParentFolderId(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":ParentFolderID", parentFolderId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestSpecialFolderChange::ReplaceLocalFolder(SqliteDatabase *db, EventListener *listener,
						   EmailFolder *specialFolder,
						   EmailFolder *targetFolder, bool useTransaction)
{
	if (useTransaction) {
		if (!db->BeginTransaction())
			return db->GetLastError();
	} else {
		db->Lock();
	}
	int targetId = targetFolder->folderId;
	int specialId = specialFolder->folderId;
	UpdateFolderId(db, listener, targetId, -101, 0);
	UpdateFolderId(db, listener, specialId, targetId, 0);
	int ret = UpdateFolderId(db, listener, -101, specialId, 0);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	specialId = specialFolder->folderId;
	targetId = targetFolder->folderId;
	UpdateParentFolderId(db, listener, m_folderId, -101);
	UpdateParentFolderId(db, listener, m_specialFolderId, targetId);
	ret = UpdateParentFolderId(db, listener, -101, specialId);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	int error = 0;
	DeleteFolder(db, &error);
	if (error != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	targetId = targetFolder->folderId;
	specialId = specialFolder->folderId;
	UpdateFolderId(db, listener, targetId, -101, 1);
	UpdateFolderId(db, listener, specialId, targetId, 1);
	ret = UpdateFolderId(db, listener, -101, specialId, 1);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	targetId = targetFolder->folderId;
	specialId = specialFolder->folderId;
	UpdateFolderId(db, listener, targetId, -101, 2);
	UpdateFolderId(db, listener, specialId, targetId, 2);
	ret = UpdateFolderId(db, listener, -101, specialId, 2);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	if (useTransaction) {
		if (!db->CommitTransaction()) {
			int lastError = db->GetLastError();
			db->RollbackTransaction();
			return lastError;
		}
	} else {
		db->Unlock();
	}
	for (;;) {
		if (useTransaction) {
			if (!db->BeginTransaction())
				return db->GetLastError();
		} else {
			db->Lock();
		}
		int messageId = -1;
		ret = GetOldestMessageId(db, m_accountId, targetFolder->folderId, &messageId);
		if (ret != 0) {
			if (ret == 0x80106A91) {
				if (useTransaction) {
					if (!db->CommitTransaction()) {
						int lastError = db->GetLastError();
						db->RollbackTransaction();
						return lastError;
					}
				} else {
					db->Unlock();
				}
				return 0;
			}
			if (useTransaction)
				db->RollbackTransaction();
			else
				db->Unlock();
			return ret;
		}
		int accountId = m_accountId;
		int folderId = targetFolder->folderId;
		int resetError = ResetMessagePartDownloadedFlag(db, accountId, folderId, messageId);
		if (resetError == 0)
			resetError = ResetMessageListDownloadedFlag(db, accountId, folderId, messageId);
		if (resetError != 0) {
			db->RollbackTransaction();
			return resetError;
		}
		if (useTransaction) {
			if (!db->CommitTransaction()) {
				int lastError = db->GetLastError();
				db->RollbackTransaction();
				return lastError;
			}
		} else {
			db->Unlock();
		}
		if (useTransaction) {
			if (!db->BeginTransaction())
				return db->GetLastError();
		} else {
			db->Lock();
		}
		ret = DeleteMessageRecord(db, m_accountId, targetFolder->folderId, messageId, NULL, 0,
					  NULL);
		if (ret != 0) {
			if (useTransaction)
				db->RollbackTransaction();
			else
				db->Unlock();
			return ret;
		}
		if (useTransaction) {
			if (!db->CommitTransaction()) {
				int lastError = db->GetLastError();
				db->RollbackTransaction();
				return lastError;
			}
		} else {
			db->Unlock();
		}
	}
}

int RequestSpecialFolderChange::InsertDefaultFolder(SqliteDatabase *db, EventListener *listener)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertDefaultFolder());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_specialFolderId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestSpecialFolderChange::MoveSpecialFolder(SqliteDatabase *db, EventListener *listener,
						  EmailFolder *specialFolder, int newFolderId,
						  bool useTransaction)
{
	if (useTransaction) {
		if (!db->BeginTransaction())
			return db->GetLastError();
	} else {
		db->Lock();
	}
	int ret = UpdateFolderId(db, listener, specialFolder->folderId, newFolderId, 0);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	ret = InsertDefaultFolder(db, listener);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	ret = UpdateParentFolderId(db, listener, specialFolder->folderId, newFolderId);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	ret = UpdateFolderId(db, listener, specialFolder->folderId, newFolderId, 1);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	ret = UpdateFolderId(db, listener, specialFolder->folderId, newFolderId, 2);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	if (useTransaction) {
		if (!db->CommitTransaction()) {
			int lastError = db->GetLastError();
			db->RollbackTransaction();
			return lastError;
		}
	} else {
		db->Unlock();
	}
	return ret;
}

int RequestSpecialFolderChange::SwapFolders(SqliteDatabase *db, EventListener *listener,
					    EmailFolder *specialFolder, EmailFolder *targetFolder,
					    bool useTransaction)
{
	if (useTransaction) {
		if (!db->BeginTransaction())
			return db->GetLastError();
	} else {
		db->Lock();
	}
	int targetId = targetFolder->folderId;
	int specialId = specialFolder->folderId;
	UpdateFolderId(db, listener, targetId, -101, 0);
	UpdateFolderId(db, listener, specialId, targetId, 0);
	int ret = UpdateFolderId(db, listener, -101, specialId, 0);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	specialId = specialFolder->folderId;
	targetId = targetFolder->folderId;
	UpdateParentFolderId(db, listener, m_folderId, -101);
	UpdateParentFolderId(db, listener, m_specialFolderId, targetId);
	ret = UpdateParentFolderId(db, listener, -101, specialId);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	targetId = targetFolder->folderId;
	specialId = specialFolder->folderId;
	UpdateFolderId(db, listener, targetId, -101, 1);
	UpdateFolderId(db, listener, specialId, targetId, 1);
	ret = UpdateFolderId(db, listener, -101, specialId, 1);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	targetId = targetFolder->folderId;
	specialId = specialFolder->folderId;
	UpdateFolderId(db, listener, targetId, -101, 2);
	UpdateFolderId(db, listener, specialId, targetId, 2);
	ret = UpdateFolderId(db, listener, -101, specialId, 2);
	if (ret != 0) {
		if (useTransaction)
			db->RollbackTransaction();
		else
			db->Unlock();
		return ret;
	}
	if (useTransaction) {
		if (!db->CommitTransaction()) {
			int lastError = db->GetLastError();
			db->RollbackTransaction();
			return lastError;
		}
	} else {
		db->Unlock();
	}
	return ret;
}

int RequestSpecialFolderChange::GetTargetFolder(SqliteDatabase *db, EmailFolder *folder,
						int folderId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolders(3));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", folderId);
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
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
		IbisAutoPtr<StringBase> name(rs->GetString(2, &ret));
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		folder->accountId = m_accountId;
		folder->folderId = id->value;
		folder->SetFolderUid(uid->GetString(), uid->GetLength());
		folder->SetFolderName(name->GetString(), name->GetLength());
		folder->parentId = parentId->value;
		folder->SetFolderPath(path->GetString(), path->GetLength());
		folder->unreadCount = unreadCount->value;
		folder->flags = flags->value;
	} else {
		ret = 0x80106AA8;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestSpecialFolderChange::GetMaxFolderId(SqliteDatabase *db, int *outFolderId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMaxFolderId());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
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
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> maxId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if (maxId.Get() != NULL)
			*outFolderId = maxId->value;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestSpecialFolderChange::GetSpecialFolder(SqliteDatabase *db, EmailFolder *folder,
						 int folderId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolders(3));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", folderId);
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
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
		IbisAutoPtr<StringBase> name(rs->GetString(2, &ret));
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		folder->accountId = m_accountId;
		folder->folderId = id->value;
		folder->SetFolderUid(uid->GetString(), uid->GetLength());
		folder->SetFolderName(name->GetString(), name->GetLength());
		folder->parentId = parentId->value;
		folder->SetFolderPath(path->GetString(), path->GetLength());
		folder->unreadCount = unreadCount->value;
		folder->flags = flags->value;
	} else {
		ret = 0x80106AA7;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestSpecialFolderChange::GetAccount(SqliteDatabase *db, EmailAccount *account)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountDetail());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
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
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> enable(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> type(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> accountName(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> name(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> address(rs->GetString(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> hostName(rs->GetString(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> port(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> userId(rs->GetString(8, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> password(rs->GetString(9, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> useSSL(rs->GetInt(10, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> authType(rs->GetInt(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> viewOrder(rs->GetInt(12, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(13, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> primarySmtpId(rs->GetInt(14, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> leaveMessageFlag(rs->GetInt(15, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> imapPathPrefix(rs->GetString(16, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		account->accountId = id->value;
		switch (enable->value) {
		case 0:
			account->enable = 0;
			break;
		case -1:
			account->enable = -1;
			break;
		default:
			account->enable = 1;
			break;
		}
		switch (type->value) {
		case 0:
		case 1:
			account->type = type->value;
			break;
		default:
			account->type = -1;
			break;
		}
		account->SetAccountName(accountName.Get());
		account->SetName(name.Get());
		account->SetAddress(address.Get());
		account->SetHostName(hostName.Get());
		account->port = port->value;
		account->SetUserId(userId.Get());
		account->SetPassword(password.Get());
		switch (useSSL->value) {
		case 0:
		case 1:
		case 2:
			account->useSSL = useSSL->value;
			break;
		default:
			account->useSSL = -1;
			break;
		}
		switch (authType->value) {
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
			account->authType = authType->value;
			break;
		default:
			account->authType = -1;
			break;
		}
		account->viewOrder = viewOrder->value;
		account->unreadCount = unreadCount->value;
		account->primarySmtpId = primarySmtpId->value;
		account->leaveMessageFlag = leaveMessageFlag->value;
		account->SetImapPathPrefix(imapPathPrefix.Get());
	} else {
		ret = 0x80106A91;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestSpecialFolderChange::ChangeSpecialFolder(SqliteDatabase *db, EventListener *listener,
						     bool useTransaction)
{
	IbisAutoPtr<EmailAccount> account(new EmailAccount());
	int ret = GetAccount(db, account.Get());
	if (ret != 0) {
		SetAccountProcessStatus(m_accountId, 10);
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 167);
		return false;
	}
	if (account->enable != 0 && account->enable != 1 && account->enable != -1) {
		SetAccountProcessStatus(m_accountId, 10);
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA6, 0,
					  NULL, REQUEST_SOURCE, 174);
		return false;
	}
	if (m_specialFolderId == m_folderId)
		return true;

	IbisAutoPtr<EmailFolder> specialFolder(new EmailFolder());
	ret = GetSpecialFolder(db, specialFolder.Get(), m_specialFolderId);
	if (ret != 0) {
		SetAccountProcessStatus(m_accountId, 10);
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 188);
		return false;
	}
	int newFolderId = -6;
	IbisAutoPtr<EmailFolder> targetFolder(new EmailFolder());
	if (m_folderId == -100) {
		GetMaxFolderId(db, &newFolderId);
		++newFolderId;
		targetFolder->folderId = -100;
	} else {
		ret = GetTargetFolder(db, targetFolder.Get(), m_folderId);
		if (ret != 0) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 205);
			return false;
		}
		if (targetFolder->folderId != -100 &&
		    (targetFolder->folderUid == NULL || targetFolder->folderUid->GetString() == NULL)) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AA9, 0, NULL, REQUEST_SOURCE, 214);
			return false;
		}
		if (targetFolder->folderId != -100 && (targetFolder->flags & 1)) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AAA, 0, NULL, REQUEST_SOURCE, 222);
			return false;
		}
	}
	if (specialFolder->folderPath != NULL && !specialFolder->folderPath->IsEmpty() &&
	    targetFolder->folderId != -100) {
		ret = SwapFolders(db, listener, specialFolder.Get(), targetFolder.Get(),
				  useTransaction);
		if (ret != 0) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 233);
			return false;
		}
	} else if (specialFolder->folderPath != NULL && !specialFolder->folderPath->IsEmpty() &&
		   targetFolder->folderId == -100) {
		ret = MoveSpecialFolder(db, listener, specialFolder.Get(), newFolderId,
					useTransaction);
		if (ret != 0) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 243);
			return false;
		}
	} else if ((specialFolder->folderPath == NULL || specialFolder->folderPath->IsEmpty()) &&
		   targetFolder->folderId != -100) {
		ret = ReplaceLocalFolder(db, listener, specialFolder.Get(), targetFolder.Get(),
					 useTransaction);
		if (ret != 0) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 253);
			return false;
		}
	}
	return true;
}

bool RequestSpecialFolderChange::IsNetworkError(int accountId)
{
	IbisScopedLock lock(g_env.m_networkErrorMutex);
	bool networkError = false;
	StringBase *key = StringBase::ValueOf(accountId);
	IbisInteger *value =
		static_cast<IbisHashtable<StringBase, IbisInteger> *>(g_env.m_networkErrorMap)->Get(key);
	if (value != NULL) {
		if (value->value == 1)
			networkError = true;
		delete key;
		return networkError;
	}
	delete key;
	return false;
}

int RequestSpecialFolderChange::HasPendingTask(SqliteDatabase *db, EventListener *listener,
					       bool *outHasTask)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectTasks(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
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
		IbisAutoPtr<IbisInteger> count(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if (count->value > 0)
			*outHasTask = true;
		else
			*outHasTask = false;
	} else {
		ret = 0x80106A92;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int RequestSpecialFolderChange::GetAccountProcessStatus(int accountId)
{
	StringBase *key = StringBase::ValueOf(accountId);
	IbisInteger *value =
		static_cast<IbisHashtable<StringBase, IbisInteger> *>(g_env.m_accountStatusMap)->Get(key);
	if (value != NULL) {
		int status = value->value;
		delete key;
		return status;
	}
	delete key;
	return 11;
}

bool RequestSpecialFolderChange::WaitAccountIdle(SqliteDatabase *db, EventListener *listener,
						 int accountId)
{
	for (;;) {
		IbisScopedLock lock(g_env.m_accountStatusMutex);
		int status = GetAccountProcessStatus(accountId);
		if (status == 3) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AA1, 0, NULL, REQUEST_SOURCE, 720);
			return false;
		}
		if (status == 10) {
			bool hasTask = false;
			int ret = HasPendingTask(db, listener, &hasTask);
			if (ret != 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 739);
				return false;
			}
			if (!hasTask) {
				SetAccountProcessStatus(accountId, 3);
				return true;
			}
			if (IsNetworkError(accountId)) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  0x80106A19, 0, NULL, REQUEST_SOURCE, 746);
				return false;
			}
		} else if (IsCanceled(false)) {
			if (listener)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return false;
		}
		IbisThread::Sleep(10);
	}
}

bool RequestSpecialFolderChange::ChangeFolder(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		if (g_env.m_worker->m_listAccountId == m_accountId &&
		    g_env.m_worker->m_listFolderId == m_specialFolderId) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AC0, 0, NULL, REQUEST_SOURCE, 100);
			return false;
		}
	}
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE,
					  108);
		return false;
	}
	if (!WaitAccountIdle(db.operator->(), listener, m_accountId))
		return false;
	if (m_specialFolderId != -2 && m_specialFolderId != -4 && m_specialFolderId != -5) {
		SetAccountProcessStatus(m_accountId, 10);
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA3, 0,
					  NULL, REQUEST_SOURCE, 124);
		return false;
	}
	if (m_folderId == 0) {
		SetAccountProcessStatus(m_accountId, 10);
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA4, 0,
					  NULL, REQUEST_SOURCE, 132);
		return false;
	}
	if (m_folderId == -1 || m_folderId == -2 || m_folderId == -3 || m_folderId == -4 ||
	    m_folderId == -5) {
		SetAccountProcessStatus(m_accountId, 10);
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA5, 0,
					  NULL, REQUEST_SOURCE, 140);
		return false;
	}
	if (!ChangeSpecialFolder(db.operator->(), listener, true))
		return false;
	SetAccountProcessStatus(m_accountId, 10);
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

int RequestSpecialFolderChange::GetFolderIdByPath(SqliteDatabase *db, const char *folderPath,
						  int *outFolderId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderIdByPath(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":FolderPath", folderPath);
	stmt->BindInt(":AccountID", m_accountId);
	IbisAutoPtr<SqliteResultSet> rs;
	if (stmt->ExecuteQuery(rs.GetAddress()) != 0) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	ret = 0;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if (folderId.Get() != NULL)
			*outFolderId = folderId->value;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestSpecialFolderChange::CheckFolderIds(EventListener *listener)
{
	if (m_sentFolderId != -2 && m_sentFolderId == 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA4, 0,
					  NULL, REQUEST_SOURCE, 1610);
		return true;
	}
	if (m_trashFolderId != -5 && m_trashFolderId == 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA4, 0,
					  NULL, REQUEST_SOURCE, 1620);
		return true;
	}
	if (m_draftFolderId != -4 && m_draftFolderId == 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA4, 0,
					  NULL, REQUEST_SOURCE, 1630);
		return true;
	}
	if ((m_sentFolderId == m_trashFolderId && m_sentFolderId != -100) ||
	    (m_trashFolderId == m_draftFolderId && m_trashFolderId != -100) ||
	    (m_draftFolderId == m_sentFolderId && m_draftFolderId != -100)) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106ABF, 0,
					  NULL, REQUEST_SOURCE, 1641);
		return true;
	}
	if (m_sentFolderId == -1 || m_trashFolderId == -1 || m_draftFolderId == -1 ||
	    m_sentFolderId == -3 || m_trashFolderId == -3 || m_draftFolderId == -3) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA5, 0,
					  NULL, REQUEST_SOURCE, 1651);
		return true;
	}
	return false;
}

bool RequestSpecialFolderChange::ChangeFolders(EventListener *listener)
{
	if (CheckFolderIds(listener))
		return false;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		if ((g_env.m_worker->m_listAccountId == m_accountId &&
		     g_env.m_worker->m_listFolderId == -4 && m_draftFolderId != -4) ||
		    (g_env.m_worker->m_listFolderId == -2 && m_sentFolderId != -2) ||
		    (g_env.m_worker->m_listFolderId == -5 && m_trashFolderId != -5)) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AC0, 0, NULL, REQUEST_SOURCE, 1689);
			return false;
		}
	}
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE,
					  1697);
		return false;
	}
	if (!WaitAccountIdle(db.operator->(), listener, m_accountId))
		return false;

	IbisAutoPtr<EmailFolder> trashFolder(new EmailFolder());
	if (m_trashFolderId != -5) {
		if (m_trashFolderId != -100) {
			int ret = GetTargetFolder(db.operator->(), trashFolder.Get(), m_trashFolderId);
			if (ret < 0) {
				SetAccountProcessStatus(m_accountId, 10);
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 1715);
				return false;
			}
		} else {
			trashFolder->folderId = -100;
		}
	}
	IbisAutoPtr<EmailFolder> draftFolder(new EmailFolder());
	if (m_draftFolderId != -4) {
		if (m_draftFolderId != -100) {
			int ret = GetTargetFolder(db.operator->(), draftFolder.Get(), m_draftFolderId);
			if (ret < 0) {
				SetAccountProcessStatus(m_accountId, 10);
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 1729);
				return false;
			}
		} else {
			draftFolder->folderId = -100;
		}
	}

	if (m_sentFolderId != -2) {
		if (!db.Get()->BeginTransaction()) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 1741);
			return false;
		}
		m_specialFolderId = -2;
		m_folderId = m_sentFolderId;
		if (!ChangeSpecialFolder(db.operator->(), listener, false)) {
			db.Get()->RollbackTransaction();
			return false;
		}
		if (!db.Get()->CommitTransaction()) {
			int error = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), error, 0,
						  NULL, REQUEST_SOURCE, 1758);
			return false;
		}
	}
	if (m_trashFolderId != -5) {
		if (!db.Get()->BeginTransaction()) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 1767);
			return false;
		}
		m_specialFolderId = -5;
		if (trashFolder->folderId != -100) {
			int ret = GetFolderIdByPath(db.operator->(),
						    trashFolder->folderPath ?
							    trashFolder->folderPath->GetString() :
							    NULL,
						    &m_folderId);
			if (ret < 0) {
				db.Get()->RollbackTransaction();
				SetAccountProcessStatus(m_accountId, 10);
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 1778);
				return false;
			}
		} else {
			m_folderId = -100;
		}
		if (!ChangeSpecialFolder(db.operator->(), listener, false)) {
			db.Get()->RollbackTransaction();
			return false;
		}
		if (!db.Get()->CommitTransaction()) {
			int error = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), error, 0,
						  NULL, REQUEST_SOURCE, 1796);
			return false;
		}
	}
	if (m_draftFolderId != -4) {
		if (!db.Get()->BeginTransaction()) {
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 1805);
			return false;
		}
		m_specialFolderId = -4;
		if (draftFolder->folderId != -100) {
			int ret = GetFolderIdByPath(db.operator->(),
						    draftFolder->folderPath ?
							    draftFolder->folderPath->GetString() :
							    NULL,
						    &m_folderId);
			if (ret < 0) {
				db.Get()->RollbackTransaction();
				SetAccountProcessStatus(m_accountId, 10);
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 1816);
				return false;
			}
		} else {
			m_folderId = -100;
		}
		if (!ChangeSpecialFolder(db.operator->(), listener, false)) {
			db.Get()->RollbackTransaction();
			return false;
		}
		if (!db.Get()->CommitTransaction()) {
			int error = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			SetAccountProcessStatus(m_accountId, 10);
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), error, 0,
						  NULL, REQUEST_SOURCE, 1834);
			return false;
		}
	}
	SetAccountProcessStatus(m_accountId, 10);
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestSpecialFolderChange::Execute(EventListener *listener)
{
	SetAccountProcessStatus(m_accountId, 10);
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (m_multipleFolders)
		return ChangeFolders(listener);
	return ChangeFolder(listener);
}

bool RequestSpecialFolderChange::CheckParameter(EventListener *listener)
{
	return false;
}
