#include "RequestMessageEditCancel.h"
#include "../Data/Message.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageEditCancel.cpp")

RequestMessageEditCancel::RequestMessageEditCancel(int sequenceId)
	: EventRequest(sequenceId, 1146, 1146)
{
	m_messageId = 0;
}

void RequestMessageEditCancel::ClearParameter()
{
}

RequestMessageEditCancel::~RequestMessageEditCancel()
{
}

int RequestMessageEditCancel::DeleteDraftMessage(SqliteDatabase *db, int accountId, int folderId,
						 int messageId)
{
	if (!db->BeginTransaction())
		return db->GetLastError();
	UpdateMessageStatusFlag(db, messageId, -1);
	UpdateMessagePartStatusFlag(db, messageId, -1);
	if (!db->CommitTransaction()) {
		int ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	if (!db->BeginTransaction())
		return db->GetLastError();
	int ret = DeleteMessagePartFiles(db, accountId, folderId, messageId);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	ret = DeleteMessagePart(db, accountId, folderId, messageId);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	ret = DeleteMessage(db, accountId, folderId, messageId);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

int RequestMessageEditCancel::GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message)
{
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
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(2, &ret));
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
		IbisAutoPtr<StringBase> subject(rs->GetString(17, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> sentDate(rs->GetString(19, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachmentCount(rs->GetInt(23, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> previewBody(rs->GetString(22, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(24, &ret));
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
		message->SetMessageId(messageId->value);
		message->SetUid(uid->GetString());
		message->SetFromAddress(from->GetString());
		message->SetToAddress(to->GetString());
		message->SetCcAddress(cc->GetString());
		message->SetBccAddress(bcc->GetString());
		message->SetReceivedDate(subject->GetString());
		message->SetReferences(sentDate->GetString());
		message->attachCount = attachmentCount->value;
		message->SetCharset(previewBody->GetString());
		message->flags = flag->value;
		switch (downloadedFlag->value) {
		case 1:
			message->receiveStatus = 1;
			break;
		case -1:
			message->receiveStatus = -1;
			break;
		case -3:
			message->receiveStatus = -3;
			break;
		}
	} else {
		ret = 0x80106A95;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestMessageEditCancel::Execute(EventListener *listener)
{
	int ret = 0;
	if (CheckParameter(listener))
		return false;
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 57);
		return false;
	}
	EmailMessage *message = new EmailMessage();
	ret = GetMessage(db.operator->(), m_messageId, message);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 66);
		delete message;
		return false;
	}
	if (!IsActiveAccount(db.operator->(), message->accountId, &ret)) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 72);
		delete message;
		return false;
	}
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 76);
		delete message;
		return false;
	}
	ret = DeleteDraftMessage(db.operator->(), message->accountId, message->folderId,
				 message->messageId);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 84);
		delete message;
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	delete message;
	return true;
}

bool RequestMessageEditCancel::CheckParameter(EventListener *listener)
{
	return false;
}
