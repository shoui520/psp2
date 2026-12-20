#include "RequestMessageDraft.h"
#include "PRXObjects.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/DraftMessage.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageBody.h"
#include "../Data/MessagePart.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/BufferedOutputStream.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileOutputStream.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include "../Utility/System.h"

RequestMessageDraft::RequestMessageDraft(int sequenceId)
	: RequestMessageReceiveBase(sequenceId, 1320, 1320)
{
	m_draftTo = NULL;
	m_draftCc = NULL;
	m_draftBcc = NULL;
	m_draftSubject = NULL;
	m_draftBody = NULL;
	m_draftAccountId = 0;
	m_draftMessageId = 0;
	m_draftOrigMessageId = 0;
	m_draftCharset = 0;
	m_draftEncoding = 0;
	m_draftPriority = 0;
	m_msgAccountId = 0;
	m_msgFolderId = 0;
	m_msgId = 0;
	m_msgReserved = 0;
	m_msgUid = NULL;
	m_msgIdHeader = NULL;
	m_from = NULL;
	m_origFrom = NULL;
	m_to = NULL;
	m_origTo = NULL;
	m_cc = NULL;
	m_origCc = NULL;
	m_bcc = NULL;
	m_origBcc = NULL;
	m_replyTo = NULL;
	m_origReplyTo = NULL;
	m_inReplyTo = NULL;
	m_references = NULL;
	m_subject = NULL;
	m_origSubject = NULL;
	m_sentDate = NULL;
	m_receiveDate = NULL;
	m_priority = 0;
	m_previewBody = NULL;
	m_attachmentCount = 0;
	m_flag = 0;
	m_downloadedFlag = 0;
	m_messageSize = 0;
	m_partAccountId = 0;
	m_partFolderId = 0;
	m_partMessageId = 0;
	m_partIndex = 0;
	m_partType = 0;
	m_partOriginalHeader = NULL;
	m_partMimeType = NULL;
	m_partCharset = NULL;
	m_partEncoding = NULL;
	m_partFileName = NULL;
	m_partCid = NULL;
	m_partSection = NULL;
	m_partFilePath = NULL;
	m_partDownloadedFlag = 0;
	m_messageDir = new StringBase();
}

void RequestMessageDraft::ClearParameter()
{
	if (m_draftTo != NULL) { delete m_draftTo; m_draftTo = NULL; }
	if (m_draftCc != NULL) { delete m_draftCc; m_draftCc = NULL; }
	if (m_draftBcc != NULL) { delete m_draftBcc; m_draftBcc = NULL; }
	if (m_draftSubject != NULL) { delete m_draftSubject; m_draftSubject = NULL; }
	if (m_draftBody != NULL) { delete m_draftBody; m_draftBody = NULL; }
	if (m_msgUid != NULL) { delete m_msgUid; m_msgUid = NULL; }
	if (m_msgIdHeader != NULL) { delete m_msgIdHeader; m_msgIdHeader = NULL; }
	if (m_from != NULL) { delete m_from; m_from = NULL; }
	if (m_origFrom != NULL) { delete m_origFrom; m_origFrom = NULL; }
	if (m_to != NULL) { delete m_to; m_to = NULL; }
	if (m_origTo != NULL) { delete m_origTo; m_origTo = NULL; }
	if (m_cc != NULL) { delete m_cc; m_cc = NULL; }
	if (m_origCc != NULL) { delete m_origCc; m_origCc = NULL; }
	if (m_bcc != NULL) { delete m_bcc; m_bcc = NULL; }
	if (m_origBcc != NULL) { delete m_origBcc; m_origBcc = NULL; }
	if (m_replyTo != NULL) { delete m_replyTo; m_replyTo = NULL; }
	if (m_origReplyTo != NULL) { delete m_origReplyTo; m_origReplyTo = NULL; }
	if (m_inReplyTo != NULL) { delete m_inReplyTo; m_inReplyTo = NULL; }
	if (m_references != NULL) { delete m_references; m_references = NULL; }
	if (m_subject != NULL) { delete m_subject; m_subject = NULL; }
	if (m_origSubject != NULL) { delete m_origSubject; m_origSubject = NULL; }
	if (m_sentDate != NULL) { delete m_sentDate; m_sentDate = NULL; }
	if (m_receiveDate != NULL) { delete m_receiveDate; m_receiveDate = NULL; }
	if (m_previewBody != NULL) { delete m_previewBody; m_previewBody = NULL; }
	if (m_partOriginalHeader != NULL) { delete m_partOriginalHeader; m_partOriginalHeader = NULL; }
	if (m_partMimeType != NULL) { delete m_partMimeType; m_partMimeType = NULL; }
	if (m_partCharset != NULL) { delete m_partCharset; m_partCharset = NULL; }
	if (m_partEncoding != NULL) { delete m_partEncoding; m_partEncoding = NULL; }
	if (m_partFileName != NULL) { delete m_partFileName; m_partFileName = NULL; }
	if (m_partCid != NULL) { delete m_partCid; m_partCid = NULL; }
	if (m_partSection != NULL) { delete m_partSection; m_partSection = NULL; }
	if (m_partFilePath != NULL) { delete m_partFilePath; m_partFilePath = NULL; }
	if (m_messageDir != NULL) { delete m_messageDir; m_messageDir = NULL; }
}

RequestMessageDraft::~RequestMessageDraft()
{
	ClearParameter();
}

int RequestMessageDraft::GetMessageSizeById(SqliteDatabase *db, int messageId, int *outSize)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, g_sqlSelectMessageById);
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":MessageID", messageId);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	while (rs->Next(&err)) {
		IbisInteger *val = rs->GetInt(12, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete val;
			delete rs;
			delete stmt;
			return err;
		}
		*outSize = val->value;
		delete val;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestMessageDraft::GetMessageUid(SqliteDatabase *db, int accountId, int folderId,
				      int messageId, StringBase **outUid)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectMessageUids(0));
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	if (rs->Next(&err)) {
		StringBase *uid = rs->GetString(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete uid;
			delete rs;
			delete stmt;
			return err;
		}
		if (*outUid != NULL) {
			delete *outUid;
			*outUid = NULL;
		}
		*outUid = new StringBase(uid->GetString(), -1);
		if (*outUid == NULL)
			err = 0x80106A95;
		delete uid;
	} else {
		err = 0x80106A95;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestMessageDraft::GetFolderById(SqliteDatabase *db, int accountId, int folderId,
				      EmailFolder *folder)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectFolderById());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	if (rs->Next(&err)) {
		IbisInteger *colFolderId = rs->GetInt(0, &err);
		StringBase *colFolderUid = rs->GetString(1, &err);
		StringBase *colFolderName = rs->GetString(2, &err);
		IbisInteger *colParentId = rs->GetInt(3, &err);
		StringBase *colFolderPath = rs->GetString(4, &err);
		IbisInteger *colUnreadCount = rs->GetInt(5, &err);
		IbisInteger *colUnreadDisplay = rs->GetInt(6, &err);
		IbisInteger *colFlags = rs->GetInt(7, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete colFlags;
			delete colUnreadDisplay;
			delete colUnreadCount;
			delete colFolderPath;
			delete colParentId;
			delete colFolderName;
			delete colFolderUid;
			delete colFolderId;
			delete rs;
			delete stmt;
			return err;
		}
		folder->accountId = accountId;
		folder->folderId = colFolderId->value;
		if (folder->folderUid != NULL) {
			delete folder->folderUid;
			folder->folderUid = NULL;
		}
		folder->folderUid = new StringBase(colFolderUid->GetString(), colFolderUid->GetLength());
		if (folder->folderName != NULL) {
			delete folder->folderName;
			folder->folderName = NULL;
		}
		folder->folderName = new StringBase(colFolderName->GetString(), colFolderName->GetLength());
		folder->parentId = colParentId->value;
		if (folder->folderPath != NULL) {
			delete folder->folderPath;
			folder->folderPath = NULL;
		}
		folder->folderPath = new StringBase(colFolderPath->GetString(), colFolderPath->GetLength());
		folder->unreadCount = colUnreadCount->value;
		folder->unreadCountDisplayFlag = colUnreadDisplay->value;
		folder->flags = colFlags->value;
		delete colFlags;
		delete colUnreadDisplay;
		delete colUnreadCount;
		delete colFolderPath;
		delete colParentId;
		delete colFolderName;
		delete colFolderUid;
		delete colFolderId;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestMessageDraft::QueueDraftSyncTasks(SqliteDatabase *db, int sequenceId,
					    EmailAccount *oldAccount, int origMessageId,
					    EmailAccount *newAccount, int newMessageId)
{
	EmailFolder *newFolder = new EmailFolder();
	int err = GetFolderById(db, newAccount->accountId, -4, newFolder);
	if (err != 0) {
		delete newFolder;
		return err;
	}
	if (newFolder == NULL)
		return 0x80106A92;

	EmailFolder *oldFolder = new EmailFolder();
	err = GetFolderById(db, oldAccount->accountId, -4, oldFolder);
	if (err != 0) {
		delete oldFolder;
		delete newFolder;
		return err;
	}
	if (oldFolder == NULL) {
		delete newFolder;
		return 0x80106A92;
	}

	IbisAutoPtr<TaskRecord> newTask(new TaskRecord());
	err = GetTask(db, newMessageId, newTask.Get(), true);
	if (err != 0) {
		delete oldFolder;
		delete newFolder;
		return err;
	}

	IbisAutoPtr<TaskRecord> oldTask(new TaskRecord());
	err = GetTask(db, origMessageId, oldTask.Get(), true);
	if (err != 0) {
		delete oldFolder;
		delete newFolder;
		return err;
	}

	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	err = db->PrepareStatement(&stmt, SqlQuery::InsertTask(1));
	if (err < 0) {
		db->Unlock();
		delete stmt;
		delete oldFolder;
		delete newFolder;
		return err;
	}

	if (origMessageId != -1) {
		if (oldAccount->type == 0 && oldFolder->folderPath != NULL &&
		    !oldFolder->folderPath->IsEmpty()) {
			EmailMessage *origMsg = new EmailMessage();
			int msgErr = GetMessage(db, origMessageId, origMsg);
			if (msgErr < 0 && msgErr != (int)0x80106A95) {
				db->Unlock();
				delete origMsg;
				delete stmt;
				delete oldFolder;
				delete newFolder;
				return msgErr;
			}
			if (msgErr != (int)0x80106A95 && origMsg->sortOrder != 3) {
				stmt->BindInt(":AccountID", oldAccount->accountId);
				stmt->BindInt(":SequenceID", sequenceId);
				stmt->BindInt(":Type", 4);
				stmt->BindInt(":Process", 0);
				StringBase *folderIdStr = StringBase::ValueOf(oldFolder->folderId);
				stmt->BindText(":Prameter1", folderIdStr->GetString());
				stmt->BindText(":Prameter2",
					       oldFolder->folderPath != NULL ? oldFolder->folderPath->GetString() : NULL);
				stmt->BindText(":Prameter3",
					       oldFolder->folderUid != NULL ? oldFolder->folderUid->GetString() : NULL);
				stmt->BindText(":Prameter4", "");
				stmt->BindText(":Prameter5", "");
				stmt->BindText(":Prameter6", "");
				StringBase *origIdStr = StringBase::ValueOf(origMessageId);
				stmt->BindText(":Prameter7", origIdStr->GetString());
				StringBase *msgUid = NULL;
				GetMessageUid(db, oldAccount->accountId, oldFolder->folderId,
					      origMessageId, &msgUid);
				if (msgUid != NULL && msgUid->GetLength() > 0)
					stmt->BindText(":Prameter8", msgUid->GetString());
				else
					stmt->BindText(":Prameter8", "");
				int msgSize = 0;
				int szErr = GetMessageSizeById(db, newMessageId, &msgSize);
				if (szErr != 0) {
					stmt->Close();
					db->Unlock();
					delete msgUid;
					delete origIdStr;
					delete folderIdStr;
					delete origMsg;
					delete stmt;
					delete oldFolder;
					delete newFolder;
					return szErr;
				}
				StringBase *szStr = StringBase::ValueOf(msgSize);
				stmt->BindText(":Prameter9", szStr->GetString());
				stmt->BindText(":Prameter10", szStr->GetString());
				int upd = stmt->ExecuteUpdate();
				stmt->Close();
				if (upd < 0) {
					db->Unlock();
					delete szStr;
					delete msgUid;
					delete origIdStr;
					delete folderIdStr;
					delete origMsg;
					delete stmt;
					delete oldFolder;
					delete newFolder;
					return upd;
				}
				delete szStr;
				delete msgUid;
				delete origIdStr;
				delete folderIdStr;
			}
			delete origMsg;
		}
	}

	if (newAccount->type == 0 && newFolder->folderPath != NULL && !newFolder->folderPath->IsEmpty()) {
		err = db->PrepareStatement(&stmt, SqlQuery::InsertTask(1));
		if (err < 0) {
			db->Unlock();
			delete stmt;
			delete oldFolder;
			delete newFolder;
			return err;
		}
		stmt->BindInt(":AccountID", newAccount->accountId);
		stmt->BindInt(":SequenceID", sequenceId);
		stmt->BindInt(":Type", 5);
		stmt->BindInt(":Process", 0);
		stmt->BindText(":Prameter1", "");
		stmt->BindText(":Prameter2", "");
		stmt->BindText(":Prameter3", "");
		StringBase *newFolderIdStr = StringBase::ValueOf(newFolder->folderId);
		stmt->BindText(":Prameter4", newFolderIdStr->GetString());
		stmt->BindText(":Prameter5",
			       newFolder->folderPath != NULL ? newFolder->folderPath->GetString() : NULL);
		stmt->BindText(":Prameter6",
			       newFolder->folderUid != NULL ? newFolder->folderUid->GetString() : NULL);
		StringBase *newMsgIdStr = StringBase::ValueOf(newMessageId);
		stmt->BindText(":Prameter7", newMsgIdStr->GetString());
		stmt->BindText(":Prameter8", "");
		int msgSize = 0;
		int szErr = GetMessageSizeById(db, newMessageId, &msgSize);
		if (szErr != 0) {
			stmt->Close();
			db->Unlock();
			delete newMsgIdStr;
			delete newFolderIdStr;
			delete stmt;
			delete oldFolder;
			delete newFolder;
			return szErr;
		}
		StringBase *szStr = StringBase::ValueOf(msgSize);
		stmt->BindText(":Prameter9", szStr->GetString());
		stmt->BindText(":Prameter10", szStr->GetString());
		int upd = stmt->ExecuteUpdate();
		stmt->Close();
		if (upd < 0) {
			stmt->Close();
			db->Unlock();
			delete szStr;
			delete newMsgIdStr;
			delete newFolderIdStr;
			delete stmt;
			delete oldFolder;
			delete newFolder;
			return upd;
		}
		delete szStr;
		delete newMsgIdStr;
		delete newFolderIdStr;
	}

	db->Unlock();
	delete stmt;
	delete oldFolder;
	delete newFolder;
	return 0;
}

int RequestMessageDraft::UpdateMessageStatusList(SqliteDatabase *db, bool hasOrigMessage,
						IbisPointerVector<EmailMessagePartInfo> *notifications)
{
	IbisMutex *bufMutex = g_env.m_messageBufferMutex;
	if (bufMutex != NULL)
		bufMutex->Lock();

	EmailMessageStatus *newStatus = new EmailMessageStatus();
	EmailMessage *newMessage = new EmailMessage();
	int err = GetMessageStatusAndMessage(db, SceEmailEngine_C75ACB68(m_draft), newStatus, newMessage);
	if (err != 0) {
		delete newMessage;
		delete newStatus;
		if (bufMutex != NULL)
			bufMutex->Unlock();
		return err;
	}

	int newAccId = newStatus->accountId;
	int newFolderId = newStatus->folderId;
	int insertPos = g_env.m_worker->FindInsertPosition(newStatus);

	EmailMessageStatus *origStatus = new EmailMessageStatus();
	EmailMessage *origMessage = new EmailMessage();
	int origPos = -1;
	if (hasOrigMessage) {
		err = GetMessageStatusAndMessage(db, SceEmailEngine_B2EBD24A(m_draft), origStatus, origMessage);
		if (err != 0) {
			delete origMessage;
			delete origStatus;
			delete newMessage;
			delete newStatus;
			if (bufMutex != NULL)
				bufMutex->Unlock();
			return err;
		}
		origPos = g_env.m_worker->FindMessageStatus(origStatus);
	}

	if (insertPos >= 0) {
		EmailMessageStatus *toInsert = newStatus;
		newStatus = NULL;
		if (g_env.m_worker->InsertMessageStatus(toInsert, insertPos) != 0) {
			delete origMessage;
			delete origStatus;
			delete newMessage;
			if (bufMutex != NULL)
				bufMutex->Unlock();
			return -1;
		}
		int seq = ++g_env.m_worker->m_listVersion;
		EmailMessagePartInfo *info = new EmailMessagePartInfo();
		info->index = insertPos;
		info->updateType = 2;
		info->count = g_env.m_worker->GetMessageCount();
		info->version = seq;
		info->SetData(newMessage);
		newMessage = NULL;
		notifications->Add(info);

		if (hasOrigMessage && origPos >= 0) {
			origPos = -1;
			g_env.m_worker->RemoveMessageStatus(origStatus->accountId, origStatus->folderId,
							    origStatus->messageId, &origPos);
			if (origPos < 0) {
				delete origMessage;
				delete origStatus;
				if (bufMutex != NULL)
					bufMutex->Unlock();
				return -1;
			}
			int seq2 = ++g_env.m_worker->m_listVersion;
			EmailMessagePartInfo *remInfo = new EmailMessagePartInfo();
			remInfo->updateType = 3;
			remInfo->index = origPos;
			remInfo->count = g_env.m_worker->GetMessageCount();
			remInfo->version = seq2;
			remInfo->SetData(NULL);
			notifications->Add(remInfo);
		} else if (g_env.m_worker->GetMessageCount() > (int)g_env.m_maxMessageCount) {
			origPos = g_env.m_worker->RemoveLastMessageStatus(newAccId, newFolderId);
			if (origPos < 0) {
				delete origMessage;
				delete origStatus;
				if (bufMutex != NULL)
					bufMutex->Unlock();
				return -1;
			}
			int seq2 = ++g_env.m_worker->m_listVersion;
			EmailMessagePartInfo *remInfo = new EmailMessagePartInfo();
			remInfo->updateType = 3;
			remInfo->index = origPos;
			remInfo->count = g_env.m_worker->GetMessageCount();
			remInfo->version = seq2;
			remInfo->SetData(NULL);
			notifications->Add(remInfo);
		}
	} else if (hasOrigMessage && origPos >= 0) {
		origPos = -1;
		g_env.m_worker->RemoveMessageStatus(origStatus->accountId, origStatus->folderId,
						    origStatus->messageId, &origPos);
		if (origPos < 0) {
			delete origMessage;
			delete origStatus;
			delete newMessage;
			delete newStatus;
			if (bufMutex != NULL)
				bufMutex->Unlock();
			return -1;
		}
		int seq = ++g_env.m_worker->m_listVersion;
		EmailMessagePartInfo *remInfo = new EmailMessagePartInfo();
		remInfo->updateType = 3;
		remInfo->index = origPos;
		remInfo->count = g_env.m_worker->GetMessageCount();
		remInfo->version = seq;
		remInfo->SetData(NULL);
		notifications->Add(remInfo);
	}

	delete origMessage;
	delete origStatus;
	delete newMessage;
	delete newStatus;
	if (bufMutex != NULL)
		bufMutex->Unlock();
	return 0;
}

int RequestMessageDraft::ProcessBodyPart(EmailMessagePart *part,
					SceInt64 *outNewSize, SceInt64 *outOldSize, bool writeFile)
{
	int charsetId = 1;
	if (m_charsetType == 0) {
		charsetId = 1;
		if (part->charset != NULL) { delete part->charset; part->charset = NULL; }
		part->charset = new StringBase("UTF-8", -1);
		if (part->encoding != NULL) { delete part->encoding; part->encoding = NULL; }
		part->encoding = new StringBase("base64", -1);
	} else if (m_charsetType == 1) {
		charsetId = 5;
		if (part->charset != NULL) { delete part->charset; part->charset = NULL; }
		part->charset = new StringBase("ISO-2022-JP", -1);
		if (part->encoding != NULL) { delete part->encoding; part->encoding = NULL; }
		part->encoding = new StringBase("7bit", -1);
	} else if (m_charsetType == 2) {
		charsetId = 13;
		if (part->charset != NULL) { delete part->charset; part->charset = NULL; }
		part->charset = new StringBase("ISO-8859-1", -1);
		if (part->encoding != NULL) { delete part->encoding; part->encoding = NULL; }
		part->encoding = new StringBase("7bit", -1);
	}

	int bodyLen = SceEmailEngine_812E7ADA(SceEmailEngine_FB742FE1(m_draft));
	const char *bodyStr = SceEmailEngine_350598E0(SceEmailEngine_FB742FE1(m_draft));
	ByteArrayInputStream *inStream =
		new ByteArrayInputStream(const_cast<char *>(bodyStr), 0, bodyLen, false);
	int utf8Id = CharsetConverter::GetCharsetId("UTF-8");
	CharsetConverter *conv = new CharsetConverter(inStream, utf8Id);
	IbisInputStream *convStream = conv->GetInputStream(charsetId);
	if (convStream == NULL) {
		delete conv;
		delete inStream;
		return 0x80106A04;
	}

	MessageBody *body = NULL;
	switch (charsetId) {
	case 13:
		body = new MessageBody("ISO-8859-1");
		break;
	case 5:
		body = new MessageBody("ISO-2022-JP");
		break;
	case 1:
		body = new MessageBody("UTF-8");
		break;
	default:
		break;
	}

	char chunk[1024];
	int readRet;
	while (true) {
		readRet = convStream->Read(chunk, 0, sizeof(chunk));
		if (readRet <= 0)
			break;
		body->Append(chunk, readRet);
	}
	if (readRet < 0) {
		delete body;
		delete convStream;
		delete conv;
		delete inStream;
		return readRet;
	}

	IbisFile *file = new IbisFile(part->filePath->GetString(), false);
	int ret = 0;
	if (writeFile) {
		const char *text = body->GetText();
		int len = body->GetLength();
		file->Delete();
		BufferedOutputStream *outStream =
			new BufferedOutputStream(new FileOutputStream(file), true);
		int written = 0;
		while (written < len) {
			int w = outStream->Write(text, written, len - written);
			if (w <= 0) {
				ret = w;
				break;
			}
			written += w;
		}
		outStream->Close();
		delete outStream;
	} else {
		*outNewSize = body->GetLength();
		if (file->Exists())
			*outOldSize = (int)file->GetTotalSize();
		delete file;
	}
	delete body;
	delete convStream;
	delete conv;
	delete inStream;
	return ret;
}

int RequestMessageDraft::UpdateMessageSize(SqliteDatabase *db, SceInt64 size, int mode)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::UpdateMessageSize(mode));
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", SceEmailEngine_B629A66C(m_draft));
	stmt->BindInt(":MessageID", SceEmailEngine_C75ACB68(m_draft));
	stmt->BindInt(":MessageSize", (int)size);
	int upd = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	delete stmt;
	if (upd < 0)
		return upd;
	return 0;
}

int RequestMessageDraft::UpdateDraftParts(SqliteDatabase *db, EmailAccount *newAccount,
					 EmailMessage *message, EmailMessagePart *part,
					 int oldAccountId)
{
	(void)newAccount;
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::UpdateDraftPartWithCharset());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":NewAccountID", message->accountId);
	stmt->BindInt(":NewFolderID", message->folderId);
	stmt->BindText(":Charset", part->charset->GetString());
	stmt->BindText(":Encoding", part->encoding->GetString());
	stmt->BindInt(":DownloadedFlag", 1);
	stmt->BindInt(":StatusFlag", 3);
	stmt->BindInt(":OldAccountID", oldAccountId);
	stmt->BindInt(":OldFolderID", -4);
	stmt->BindInt(":MessageID", message->messageId);
	stmt->BindInt(":Type", 0);
	int upd = stmt->ExecuteUpdate();
	stmt->Close();
	if (upd < 0) {
		db->Unlock();
		delete stmt;
		return upd;
	}

	SqlitePreparedStatement *stmt2 = NULL;
	err = db->PrepareStatement(&stmt2, SqlQuery::UpdateDraftPartWithoutCharset());
	if (err < 0) {
		db->Unlock();
		delete stmt2;
		delete stmt;
		return err;
	}
	stmt2->BindInt(":NewAccountID", message->accountId);
	stmt2->BindInt(":NewFolderID", message->folderId);
	stmt2->BindInt(":DownloadedFlag", 1);
	stmt2->BindInt(":StatusFlag", 3);
	stmt2->BindInt(":OldAccountID", oldAccountId);
	stmt2->BindInt(":OldFolderID", -4);
	stmt2->BindInt(":MessageID", message->messageId);
	stmt2->BindInt(":Type", 2);
	int upd2 = stmt2->ExecuteUpdate();
	stmt2->Close();
	db->Unlock();
	delete stmt2;
	delete stmt;
	if (upd2 < 0)
		return upd2;
	return 0;
}

int RequestMessageDraft::FormatRecipients(EmailMessage *message, int fieldType)
{
	StringBase *display = new StringBase("", -1);
	StringBase *encoded = new StringBase("", -1);
	IbisPointerVector<ParsedAddress> *addrs = NULL;

	if (fieldType == 0) {
		StringBase *raw = new StringBase();
		raw->Append(SceEmailEngine_350598E0(SceEmailEngine_4429D098(m_draft)), -1);
		addrs = ParseAddressList(raw);
		delete raw;
	} else if (fieldType == 1) {
		StringBase *raw = new StringBase();
		raw->Append(SceEmailEngine_350598E0(SceEmailEngine_3B89D1F3(m_draft)), -1);
		addrs = ParseAddressList(raw);
		delete raw;
	} else if (fieldType == 2) {
		StringBase *raw = new StringBase();
		raw->Append(SceEmailEngine_350598E0(SceEmailEngine_43E6D761(m_draft)), -1);
		addrs = ParseAddressList(raw);
		delete raw;
	}

	int err = 0;
	for (int i = 0; i < addrs->GetCount(); ++i) {
		if (display->GetLength() != 0) {
			display->Append(", ", -1);
			encoded->Append(", ", -1);
		}
		ParsedAddress *item = addrs->GetAt(i);
		if (item->displayName != NULL && item->displayName->GetLength() > 0) {
			display->Append("\"", -1);
			display->Append(item->displayName);
			display->Append("\" ", -1);
			encoded->Append("\"", -1);
			StringBase *encWord =
				EncodeMimeHeaderWord(item->displayName->GetString(), m_charsetType, &err);
			if (err != 0) {
				delete encWord;
				delete addrs;
				delete encoded;
				delete display;
				return err;
			}
			encoded->Append(encWord);
			encoded->Append("\" ", -1);
			delete encWord;
		}
		if (item->address->GetLength() > 0) {
			display->Append("<", -1);
			display->Append(item->address);
			display->Append(">", -1);
			encoded->Append("<", -1);
			encoded->Append(item->address);
			encoded->Append(">", -1);
		}
	}

	if (fieldType == 0) {
		if (message->toAddress != NULL) { delete message->toAddress; message->toAddress = NULL; }
		message->toAddress = new StringBase(display->GetString(), -1);
		if (message->toName != NULL) { delete message->toName; message->toName = NULL; }
		message->toName = new StringBase(encoded->GetString(), -1);
	} else if (fieldType == 1) {
		if (message->ccAddress != NULL) { delete message->ccAddress; message->ccAddress = NULL; }
		message->ccAddress = new StringBase(display->GetString(), -1);
		if (message->ccName != NULL) { delete message->ccName; message->ccName = NULL; }
		message->ccName = new StringBase(encoded->GetString(), -1);
	} else if (fieldType == 2) {
		if (message->bccAddress != NULL) { delete message->bccAddress; message->bccAddress = NULL; }
		message->bccAddress = new StringBase(display->GetString(), -1);
		if (message->bccName != NULL) { delete message->bccName; message->bccName = NULL; }
		message->bccName = new StringBase(encoded->GetString(), -1);
	}

	delete addrs;
	delete encoded;
	delete display;
	return 0;
}

int RequestMessageDraft::UpdateDraftMessage(SqliteDatabase *db, EmailAccount *newAccount,
					   EmailMessage *message, int oldAccountId)
{
	message->accountId = SceEmailEngine_B629A66C(m_draft);
	message->folderId = -4;

	StringBase *fromDisplay = new StringBase("", -1);
	fromDisplay->Append("\"", -1);
	fromDisplay->Append(newAccount->name->GetString(), -1);
	fromDisplay->Append("\" <", -1);
	fromDisplay->Append(newAccount->address->GetString(), -1);
	fromDisplay->Append(">", -1);
	if (message->fromAddress != NULL) { delete message->fromAddress; message->fromAddress = NULL; }
	message->fromAddress = new StringBase(fromDisplay->GetString(), -1);

	int err = 0;
	StringBase *fromEncoded = new StringBase("", -1);
	if (newAccount->name->IsEmpty()) {
		fromEncoded->Append("<", -1);
	} else {
		StringBase *encName =
			EncodeMimeHeaderWord(newAccount->name->GetString(), m_charsetType, &err);
		if (err != 0) {
			delete encName;
			delete fromEncoded;
			delete fromDisplay;
			return err;
		}
		fromEncoded->Append("\"", -1);
		fromEncoded->Append(encName->GetString(), -1);
		fromEncoded->Append("\" <", -1);
		delete encName;
	}
	fromEncoded->Append(newAccount->address->GetString(), -1);
	fromEncoded->Append(">", -1);
	if (message->fromName != NULL) { delete message->fromName; message->fromName = NULL; }
	message->fromName = new StringBase(fromEncoded->GetString(), -1);

	FormatRecipients(message, 0);
	FormatRecipients(message, 1);
	FormatRecipients(message, 2);

	const char *subjText = SceEmailEngine_350598E0(SceEmailEngine_482CB854(m_draft));
	if (message->receivedDate != NULL) { delete message->receivedDate; message->receivedDate = NULL; }
	message->receivedDate = new StringBase(subjText, -1);

	StringBase *encSubj = new StringBase();
	if (SceEmailEngine_812E7ADA(SceEmailEngine_482CB854(m_draft)) > 0) {
		StringBase *w = EncodeMimeHeaderWord(
			SceEmailEngine_350598E0(SceEmailEngine_482CB854(m_draft)),
			m_charsetType, &err);
		encSubj->Append(w);
		if (err != 0) {
			delete w;
			delete encSubj;
			delete fromEncoded;
			delete fromDisplay;
			return err;
		}
		delete w;
	}
	if (message->inReplyTo != NULL) { delete message->inReplyTo; message->inReplyTo = NULL; }
	message->inReplyTo = new StringBase(encSubj->GetString(), -1);

	StringBase *nowDate = GetCurrentDateString();
	message->sortDate = 0;
	message->sortOrder = 3;

	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	err = db->PrepareStatement(&stmt, SqlQuery::UpdateDraftMessageList());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		delete nowDate;
		delete encSubj;
		delete fromEncoded;
		delete fromDisplay;
		return err;
	}

	stmt->BindInt(":NewAccountID", message->accountId);
	stmt->BindInt(":NewFolderID", message->folderId);
	stmt->BindText(":MessageUID", NULL);
	stmt->BindText(":From", message->fromAddress != NULL ? message->fromAddress->GetString() : NULL);
	stmt->BindText(":OriginalFrom", message->fromName != NULL ? message->fromName->GetString() : NULL);
	stmt->BindText(":To", message->toAddress != NULL ? message->toAddress->GetString() : NULL);
	stmt->BindText(":OriginalTo", message->toName != NULL ? message->toName->GetString() : NULL);
	stmt->BindText(":Cc", message->ccAddress != NULL ? message->ccAddress->GetString() : NULL);
	stmt->BindText(":OriginalCc", message->ccName != NULL ? message->ccName->GetString() : NULL);
	stmt->BindText(":Bcc", message->bccAddress != NULL ? message->bccAddress->GetString() : NULL);
	stmt->BindText(":OriginalBcc", message->bccName != NULL ? message->bccName->GetString() : NULL);
	stmt->BindText(":Subject", message->receivedDate != NULL ? message->receivedDate->GetString() : NULL);
	stmt->BindText(":OriginalSubject", message->inReplyTo != NULL ? message->inReplyTo->GetString() : NULL);
	stmt->BindText(":SentDate", nowDate->GetString());
	stmt->BindText(":ReceiveDate", nowDate->GetString());
	stmt->BindText(":PreviewBody", message->charset != NULL ? message->charset->GetString() : NULL);
	stmt->BindInt(":DownloadedFlag", 1);
	stmt->BindInt(":StatusFlag", 3);
	stmt->BindInt(":OldAccountID", oldAccountId);
	stmt->BindInt(":OldFolderID", -4);
	stmt->BindInt(":MessageID", message->messageId);
	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	delete stmt;
	delete nowDate;
	delete encSubj;
	delete fromEncoded;
	delete fromDisplay;
	if (err < 0)
		return err;
	return 0;
}

int RequestMessageDraft::GetBodyPartPath(SqliteDatabase *db, EmailMessagePart *part)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectPartFilePathByFolderAndType());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":FolderID", -4);
	stmt->BindInt(":MessageID", SceEmailEngine_C75ACB68(m_draft));
	stmt->BindInt(":Type", 0);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	part->messageId = -1;
	if (rs->Next(&err)) {
		IbisInteger *msgId = rs->GetInt(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete msgId;
			delete rs;
			delete stmt;
			return err;
		}
		part->messageId = msgId->value;
		StringBase *path = rs->GetString(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete path;
			delete msgId;
			delete rs;
			delete stmt;
			return err;
		}
		if (part->filePath != NULL) {
			delete part->filePath;
			part->filePath = NULL;
		}
		part->filePath = new StringBase(path->GetString(), -1);
		delete path;
		delete msgId;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestMessageDraft::GetMessageAccountId(SqliteDatabase *db, int messageId, int *outAccountId)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, g_sqlSelectMessageById);
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":MessageID", messageId);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0;
	}
	while (rs->Next(&err)) {
		IbisInteger *val = rs->GetInt(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete val;
			delete rs;
			delete stmt;
			return err;
		}
		*outAccountId = val->value;
		delete val;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestMessageDraft::GetAccountInfo(SqliteDatabase *db, int accountId, EmailAccount *account)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectAccountDetail());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	account->accountId = accountId;
	if (rs->Next(&err)) {
		IbisInteger *enabled = rs->GetInt(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete enabled;
			delete rs;
			delete stmt;
			return err;
		}
		account->enable = enabled->value;
		IbisInteger *proto = rs->GetInt(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete proto;
			delete enabled;
			delete rs;
			delete stmt;
			return err;
		}
		account->type = proto->value;
		StringBase *name = rs->GetString(2, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete name;
			delete proto;
			delete enabled;
			delete rs;
			delete stmt;
			return err;
		}
		if (account->name != NULL) { delete account->name; account->name = NULL; }
		account->name = new StringBase(name->GetString(), -1);
		StringBase *addr = rs->GetString(3, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete addr;
			delete name;
			delete proto;
			delete enabled;
			delete rs;
			delete stmt;
			return err;
		}
		if (account->address != NULL) { delete account->address; account->address = NULL; }
		account->address = new StringBase(addr->GetString(), -1);
		delete addr;
		delete name;
		delete proto;
		delete enabled;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestMessageDraft::GetDraftMessageInfo(SqliteDatabase *db, EmailMessage *message,
					    int *outOldAccountId)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectMessageSizeByFolderAndId());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":FolderID", -4);
	stmt->BindInt(":MessageID", SceEmailEngine_C75ACB68(m_draft));
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	message->SetMessageId(-1);
	if (rs->Next(&err)) {
		IbisInteger *accId = rs->GetInt(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete accId;
			delete rs;
			delete stmt;
			return err;
		}
		*outOldAccountId = accId->value;
		IbisInteger *msgId = rs->GetInt(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete msgId;
			delete accId;
			delete rs;
			delete stmt;
			return err;
		}
		message->SetMessageId(msgId->value);
		IbisInteger *msgSize = rs->GetInt(2, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete msgSize;
			delete msgId;
			delete accId;
			delete rs;
			delete stmt;
			return err;
		}
		message->sortDate = msgSize->value;
		delete msgSize;
		delete msgId;
		delete accId;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

bool RequestMessageDraft::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 218);
		}
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 224);
		}
		return false;
	}

	EmailAccount *newAccount = new EmailAccount();
	int err = GetAccountInfo(db.operator->(), SceEmailEngine_B629A66C(m_draft), newAccount);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 233);
		}
		delete newAccount;
		return false;
	}
	if (newAccount->enable != 1) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 238);
		}
		delete newAccount;
		return false;
	}
	bool ready = false;
	err = IsInboxReady(db.operator->(), newAccount, &ready);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 246);
		}
		delete newAccount;
		return false;
	}
	if (!ready) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB9, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 251);
		}
		delete newAccount;
		return false;
	}

	EmailMessage *message = new EmailMessage();
	int oldAccountId = -1;
	err = GetDraftMessageInfo(db.operator->(), message, &oldAccountId);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 248);
		}
		delete message;
		delete newAccount;
		return false;
	}
	if (message->messageId == -1) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A95, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 253);
		}
		delete message;
		delete newAccount;
		return false;
	}

	EmailAccount *oldAccount = new EmailAccount();
	err = GetAccountInfo(db.operator->(), oldAccountId, oldAccount);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 262);
		}
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}
	if (oldAccount->enable != 1) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 267);
		}
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	bool hasOrigMessage = false;
	if (SceEmailEngine_B2EBD24A(m_draft) != -1) {
		int origAccId = -1;
		err = GetMessageAccountId(db.operator->(), SceEmailEngine_B2EBD24A(m_draft), &origAccId);
		if (err != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 279);
			}
			delete oldAccount;
			delete message;
			delete newAccount;
			return false;
		}
		if (oldAccount->accountId != origAccId) {
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106A91, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 285);
			}
			delete oldAccount;
			delete message;
			delete newAccount;
			return false;
		}
		hasOrigMessage = true;
	}

	EmailMessagePart *part = new EmailMessagePart();
	err = GetBodyPartPath(db.operator->(), part);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 296);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}
	if (part->messageId == -1) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AA0, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 301);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	SceInt64 newBodySize = 0;
	SceInt64 oldBodySize = 0;
	SceInt64 curMsgSize = message->sortDate;
	err = ProcessBodyPart(part, &newBodySize, &oldBodySize, false);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 315);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	SceInt64 totalSize = curMsgSize + newBodySize - oldBodySize;
	if ((SceInt64)g_env.m_maxAttachmentSize < totalSize) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB7, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 323);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	err = UpdateDraftMessage(db.operator->(), newAccount, message, oldAccount->accountId);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 332);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	err = UpdateDraftParts(db.operator->(), newAccount, message, part, oldAccount->accountId);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 340);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	err = UpdateMessageSize(db.operator->(), totalSize, 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 350);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	err = ProcessBodyPart(part, &newBodySize, &oldBodySize, true);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 358);
		}
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	IbisPointerVector<EmailMessagePartInfo> *notifications =
		new IbisPointerVector<EmailMessagePartInfo>(false, true);
	err = UpdateMessageStatusList(db.operator->(), hasOrigMessage, notifications);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 367);
		}
		delete notifications;
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	int seqId = GetSequenceId();
	err = QueueDraftSyncTasks(db.operator->(), seqId, oldAccount,
				  SceEmailEngine_B2EBD24A(m_draft), newAccount, message->messageId);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 377);
		}
		delete notifications;
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	if (hasOrigMessage) {
		if (DeleteMessageRecord(db.operator->(), oldAccountId, -4,
					SceEmailEngine_B2EBD24A(m_draft), NULL, 0, NULL) != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106A95, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 388);
			}
			delete notifications;
			delete part;
			delete oldAccount;
			delete message;
			delete newAccount;
			return false;
		}
	}

	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 413);
		}
		delete notifications;
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	err = DeleteMessagesBeyondOffset(db.operator->(), SceEmailEngine_B629A66C(m_draft), -4,
					 g_env.m_maxMessageCount);
	if (err < 0) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 421);
		}
		delete notifications;
		delete part;
		delete oldAccount;
		delete message;
		delete newAccount;
		return false;
	}

	if (notifications->GetCount() <= 0) {
		if (listener != NULL)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	} else {
		IbisList *list = new IbisList(reinterpret_cast<IbisVector *>(notifications));
		notifications = NULL;
		if (listener != NULL)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), list);
		else
			delete list;
	}

	g_env.m_worker->GetTaskThread()->SetSequenceId(seqId);
	g_env.m_worker->GetTaskThread()->Start();

	delete notifications;
	delete part;
	delete oldAccount;
	delete message;
	delete newAccount;
	return true;
}

bool RequestMessageDraft::CheckParameter(EventListener *listener)
{
	if (m_charsetType >= 0 && m_charsetType <= 2)
		return false;
	if (listener != NULL) {
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, 8, NULL,
				  EMAIL_ENGINE_SOURCE("RequestMessageDraft.cpp"), 441);
	}
	return true;
}
