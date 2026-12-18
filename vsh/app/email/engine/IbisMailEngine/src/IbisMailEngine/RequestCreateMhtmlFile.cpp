#include "RequestCreateMhtmlFile.h"
#include "../Data/Message.h"
#include "../Data/MessagePart.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Encoder.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/BufferedOutputStream.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/FileOutputStream.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <libkernel/libkernel.h>
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestCreateMhtmlFile.cpp")

RequestCreateMhtmlFile::RequestCreateMhtmlFile(int sequenceId)
	: EventRequest(sequenceId, 1680, 1680)
{
	email_memset(m_boundary, 0, sizeof(m_boundary));
}

RequestCreateMhtmlFile::~RequestCreateMhtmlFile()
{
}

int RequestCreateMhtmlFile::RemoveMhtmlFile()
{
	StringBase *path = GetMhtmlPath(m_messageId);
	if (path == NULL)
		return 0x80106A04;
	IbisFile *file = new IbisFile(path->GetString(), false);
	if (file == NULL) {
		delete path;
		return 0x80106A04;
	}
	if (file->Exists())
		file->Delete();
	delete file;
	delete path;
	return 0;
}

__attribute__((noinline)) StringBase *RequestCreateMhtmlFile::GetPartFilePath(int partIndex)
{
	char dir[256];
	email_memset(dir, 0, sizeof(dir));
	emailFormatMessageDir(m_messageId, dir, sizeof(dir));
	StringBase *messageDir = new StringBase(g_env.m_workDir);
	if (messageDir == NULL)
		return NULL;
	messageDir->Append(dir, -1);
	StringBase *path = emailBuildMessagePartPath(messageDir, m_messageId, partIndex + 1);
	delete messageDir;
	return path;
}

int RequestCreateMhtmlFile::WritePartData(IbisOutputStream *out, int *written, int partIndex)
{
	char buffer[4096];
	StringBase *path = GetPartFilePath(partIndex);
	if (path == NULL)
		return 0x80106A04;
	BufferedInputStream *in = new BufferedInputStream(
		new FileInputStream(new IbisFile(path->GetString(), false), false), 0, true);
	while (true) {
		int length = in->Read(buffer, 0, sizeof(buffer));
		if (length > 0) {
			int ret = out->Write(buffer, 0, length);
			if (ret < 0) {
				delete in;
				delete path;
				return ret;
			}
			*written += ret;
		} else {
			delete in;
			delete path;
			return 0;
		}
	}
}

int RequestCreateMhtmlFile::WriteMessageHeader(IbisOutputStream *out, int *written, bool multipart,
					       const char *from, const char *subject)
{
	int ret = out->Write("From: ", 0, email_strlen("From: "));
	if (ret < 0)
		return ret;
	*written += ret;
	ret = out->Write(from, 0, email_strlen(from));
	if (ret < 0)
		return ret;
	*written += ret;
	ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += ret;
	ret = out->Write("Subject: ", 0, email_strlen("Subject: "));
	if (ret < 0)
		return ret;
	*written += ret;
	ret = out->Write(subject, 0, email_strlen(subject));
	if (ret < 0)
		return ret;
	*written += ret;
	ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += ret;
	ret = out->Write("MIME-Version: 1.0\r\n", 0, email_strlen("MIME-Version: 1.0\r\n"));
	if (ret < 0)
		return ret;
	*written += ret;
	if (multipart) {
		ret = out->Write("Content-Type: multipart/related;\r\n", 0,
				 email_strlen("Content-Type: multipart/related;\r\n"));
		if (ret < 0)
			return ret;
		*written += ret;
		ret = out->Write("\ttype=\"text/html\";\r\n", 0, email_strlen("\ttype=\"text/html\";\r\n"));
		if (ret < 0)
			return ret;
		*written += ret;
		ret = out->Write("\tboundary=\"", 0, email_strlen("\tboundary=\""));
		if (ret < 0)
			return ret;
		*written += ret;
		ret = out->Write(m_boundary, 0, email_strlen(m_boundary));
		if (ret < 0)
			return ret;
		*written += ret;
		ret = out->Write("\"", 0, email_strlen("\""));
		if (ret < 0)
			return ret;
		*written += ret;
		ret = out->Write("\r\n\r\n", 0, email_strlen("\r\n\r\n"));
		if (ret < 0)
			return ret;
		*written += ret;
		ret = out->Write("This is a multi-part message in MIME format.\r\n", 0,
				 email_strlen("This is a multi-part message in MIME format.\r\n"));
		if (ret < 0)
			return ret;
		*written += ret;
	} else {
		ret = out->Write("Content-Type: text/html\r\n\r\n", 0,
				 email_strlen("Content-Type: text/html\r\n\r\n"));
		if (ret < 0)
			return ret;
		*written += ret;
	}
	return 0;
}

int RequestCreateMhtmlFile::WriteBoundary(IbisOutputStream *out, int *written, bool last)
{
	int ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += email_strlen("\r\n");
	ret = out->Write("--", 0, email_strlen("--"));
	if (ret < 0)
		return ret;
	*written += email_strlen("--");
	ret = out->Write(m_boundary, 0, email_strlen(m_boundary));
	if (ret < 0)
		return ret;
	*written += ret;
	if (last) {
		ret = out->Write("--", 0, email_strlen("--"));
		if (ret < 0)
			return ret;
		*written += email_strlen("--");
	}
	ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += email_strlen("\r\n");
	return 0;
}

int RequestCreateMhtmlFile::WritePartDataBase64(IbisOutputStream *out, int *written, int partIndex)
{
	IbisAutoPtr<StringBase> path(GetPartFilePath(partIndex));
	if (path.Get() == NULL)
		return 0x80106A04;
	BufferedInputStream *in = new BufferedInputStream(
		new FileInputStream(new IbisFile(path->GetString(), false), false), 0, true);
	Base64Encoder *encoder = new Base64Encoder(in);
	Base64EncodeInputStream *encoded = encoder->GetInputStream();
	if (in == NULL || encoder == NULL) {
		delete encoded;
		delete encoder;
		delete in;
		return 0x80106A04;
	}
	char *buffer = (char *)emailMemalign(64, 102400);
	int length;
	while ((length = encoded->ReadEncoded(buffer, 0, 102400, true)) > 0) {
		int ret = out->Write(buffer, 0, length);
		if (ret < 0) {
			emailFree(buffer);
			delete encoded;
			delete encoder;
			delete in;
			return ret;
		}
		*written += ret;
	}
	emailFree(buffer);
	delete encoded;
	delete encoder;
	delete in;
	return 0;
}

int RequestCreateMhtmlFile::WritePartHeader(IbisOutputStream *out, int *written,
					    EmailMessagePart *part, bool inlinePart)
{
	int ret = out->Write("Content-Type: ", 0, email_strlen("Content-Type: "));
	if (ret < 0)
		return ret;
	*written += email_strlen("Content-Type: ");
	IbisAutoPtr<StringBase> contentType(new StringBase(part->contentType->GetString(), -1));
	IbisAutoPtr<StringBase> lowerContentType(contentType->ToLowerCase());
	ret = out->Write(lowerContentType->GetString(), 0, lowerContentType->GetLength());
	if (ret < 0)
		return ret;
	*written += email_strlen(part->contentType->GetString());
	if (part->charset->GetString() != NULL && email_strcmp("", part->charset->GetString()) != 0) {
		ret = out->Write("; charset=", 0, email_strlen("; charset="));
		if (ret < 0)
			return ret;
		*written += email_strlen("; charset=");
		ret = out->Write(part->charset->GetString(), 0, email_strlen(part->charset->GetString()));
		if (ret < 0)
			return ret;
		*written += email_strlen(part->charset->GetString());
	} else {
		ret = out->Write(";", 0, email_strlen(";"));
		if (ret < 0)
			return ret;
		*written += email_strlen(";");
	}
	ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += email_strlen("\r\n");
	if (part->fileName->GetString() != NULL && email_strcmp("", part->fileName->GetString()) != 0) {
		ret = out->Write("\tname=\"", 0, email_strlen("\tname=\""));
		if (ret < 0)
			return ret;
		*written += email_strlen("\tname=\"");
		ret = out->Write(part->fileName->GetString(), 0, email_strlen(part->fileName->GetString()));
		if (ret < 0)
			return ret;
		*written += email_strlen(part->fileName->GetString());
		ret = out->Write("\"", 0, email_strlen("\""));
		if (ret < 0)
			return ret;
		*written += email_strlen("\"");
		ret = out->Write("\r\n", 0, email_strlen("\r\n"));
		if (ret < 0)
			return ret;
		*written += email_strlen("\r\n");
	}
	ret = out->Write("Content-Transfer-Encoding: ", 0, email_strlen("Content-Transfer-Encoding: "));
	if (ret < 0)
		return ret;
	*written += email_strlen("Content-Transfer-Encoding: ");
	if (inlinePart) {
		ret = out->Write(part->encoding->GetString(), 0, email_strlen(part->encoding->GetString()));
		if (ret < 0)
			return ret;
		*written += email_strlen(part->encoding->GetString());
	} else {
		ret = out->Write("binary", 0, email_strlen("binary"));
		if (ret < 0)
			return ret;
		*written += email_strlen("binary");
	}
	ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += email_strlen("\r\n");
	if (inlinePart) {
		ret = out->Write("Content-Location: cid:", 0, email_strlen("Content-Location: cid:"));
		if (ret < 0)
			return ret;
		*written += email_strlen("Content-Location: cid:");
		IbisAutoPtr<StringBase> contentId(new StringBase(part->contentId->GetString(), -1));
		IbisAutoPtr<StringBase> location;
		if (contentId->StartsWith("<") && contentId->EndsWith(">"))
			location.Reset(contentId->Substring(1, contentId->GetLength() - 1));
		else
			location.Reset(new StringBase(contentId->GetString(), -1));
		ret = out->Write(location->GetString(), 0, location->GetLength());
		if (ret < 0)
			return ret;
		*written += email_strlen(part->contentId->GetString());
		ret = out->Write("\r\n", 0, email_strlen("\r\n"));
		if (ret < 0)
			return ret;
		*written += email_strlen("\r\n");
		ret = out->Write("Content-Disposition: inline;", 0, email_strlen("Content-Disposition: inline;"));
		if (ret < 0)
			return ret;
		*written += email_strlen("Content-Disposition: inline;");
		ret = out->Write("\r\n", 0, email_strlen("\r\n"));
		if (ret < 0)
			return ret;
		*written += email_strlen("\r\n");
		ret = out->Write("\tfilename=\"", 0, email_strlen("\tfilename=\""));
		if (ret < 0)
			return ret;
		*written += email_strlen("\tfilename=\"");
		ret = out->Write(part->fileName->GetString(), 0, email_strlen(part->fileName->GetString()));
		if (ret < 0)
			return ret;
		*written += email_strlen(part->fileName->GetString());
		ret = out->Write("\"", 0, email_strlen("\""));
		if (ret < 0)
			return ret;
		*written += email_strlen("\"");
		ret = out->Write("\r\n", 0, email_strlen("\r\n"));
		if (ret < 0)
			return ret;
		*written += email_strlen("\r\n");
	}
	ret = out->Write("\r\n", 0, email_strlen("\r\n"));
	if (ret < 0)
		return ret;
	*written += email_strlen("\r\n");
	return 0;
}

int RequestCreateMhtmlFile::GetMessagePartList(SqliteDatabase *db, int accountId, int folderId,
					       int messageId, IbisPointerVector<EmailMessagePart> *parts)
{
	int ret;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageParts(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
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
		IbisAutoPtr<IbisInteger> partAccountId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> partFolderId(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> partMessageId(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> partIndex(rs->GetInt(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> type(rs->GetInt(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> contentType(rs->GetString(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> charset(rs->GetString(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> encoding(rs->GetString(8, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> fileName(rs->GetString(9, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> contentId(rs->GetString(10, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> section(rs->GetString(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> filePath(rs->GetString(12, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(13, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		EmailMessagePart *part = new EmailMessagePart();
		part->accountId = partAccountId->value;
		part->folderId = partFolderId->value;
		part->messageId = partMessageId->value;
		part->partId = partIndex->value;
		part->type = type->value;
		part->SetContentType(contentType->GetString());
		part->SetCharset(charset->GetString());
		part->SetEncoding(encoding->GetString());
		part->SetFileName(fileName->GetString());
		part->SetContentId(contentId->GetString());
		part->SetFilePath(filePath->GetString());
		switch (downloadedFlag->value) {
		case 1:
			part->downloadStatus = 1;
			break;
		case -1:
			part->downloadStatus = -1;
			break;
		case -2:
			part->downloadStatus = -2;
			break;
		case -3:
			part->downloadStatus = -3;
			break;
		default:
			part->downloadStatus = 0;
			break;
		}
		parts->Add(part);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestCreateMhtmlFile::CreateMhtmlFile(SqliteDatabase *db, const char *from, const char *subject,
					    const char *sentDate)
{
	IbisAutoPtr<IbisPointerVector<EmailMessagePart> > parts(
		new IbisPointerVector<EmailMessagePart>(false, true));
	int ret = GetMessagePartList(db, m_accountId, m_folderId, m_messageId, parts.Get());
	if (ret != 0)
		return ret;
	if (parts->GetCount() == 0)
		return 0x80106AA0;

	int htmlIndex = -1;
	for (int i = 0; i < parts->GetCount(); ++i) {
		if (parts->GetAt(i)->type == 1) {
			htmlIndex = i;
			break;
		}
	}
	if (htmlIndex < 0)
		return 0x80106AA0;

	IbisAutoPtr<IbisPointerVector<IbisInteger> > inlineParts(new IbisPointerVector<IbisInteger>(false, true));
	for (int i = 0; i < parts->GetCount(); ++i) {
		if (parts->GetAt(i)->type == 2 && parts->GetAt(i)->contentId->GetString() != NULL &&
		    email_strcmp(parts->GetAt(i)->contentId->GetString(), "") != 0)
			inlineParts->Add(new IbisInteger(i));
	}

	IbisAutoPtr<StringBase> path(GetMhtmlPath(m_messageId));
	IbisAutoPtr<IbisFile> file(new IbisFile(path->GetString(), false));
	if (file->Exists()) {
		ret = SetMessageFlag(db, m_accountId, m_folderId, m_messageId, false);
		file->Delete();
		if (ret < 0)
			return ret;
	}
	IbisAutoPtr<BufferedOutputStream> out(
		new BufferedOutputStream(new FileOutputStream(new IbisFile(path->GetString(), false)), true));
	int written = 0;
	if (inlineParts->GetCount() > 0) {
		ret = WriteMessageHeader(out.Get(), &written, true, from, subject);
		if (ret < 0)
			return ret;
		ret = WriteBoundary(out.Get(), &written, false);
		if (ret < 0)
			return ret;
		ret = WritePartHeader(out.Get(), &written, parts->GetAt(htmlIndex), false);
		if (ret < 0)
			return ret;
		ret = WritePartData(out.Get(), &written, htmlIndex);
		if (ret < 0)
			return ret;
		ret = WriteBoundary(out.Get(), &written, false);
		if (ret < 0)
			return ret;
		bool incomplete = false;
		for (int i = 0; i < inlineParts->GetCount(); ++i) {
			EmailMessagePart *part = parts->GetAt(inlineParts->GetAt(i)->value);
			int partRet = WritePartHeader(out.Get(), &written, part, true);
			if (partRet < 0)
				return partRet;
			if (part->downloadStatus == 1) {
				partRet = WritePartDataBase64(out.Get(), &written, inlineParts->GetAt(i)->value);
				if (partRet < 0)
					return partRet;
			} else {
				incomplete = true;
			}
			ret = WriteBoundary(out.Get(), &written, i + 1 == inlineParts->GetCount());
			if (ret < 0)
				return ret;
		}
		if (!incomplete)
			ret = SetMessageFlag(db, m_accountId, m_folderId, m_messageId, true);
		return ret;
	}
	ret = WriteMessageHeader(out.Get(), &written, false, from, subject);
	if (ret < 0)
		return ret;
	ret = WritePartData(out.Get(), &written, htmlIndex);
	if (ret < 0)
		return ret;
	return SetMessageFlag(db, m_accountId, m_folderId, m_messageId, true);
}

int RequestCreateMhtmlFile::GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageById);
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
		IbisAutoPtr<StringBase> from(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> to(rs->GetString(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> cc(rs->GetString(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> bcc(rs->GetString(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> subject(rs->GetString(8, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> sentDate(rs->GetString(9, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachmentCount(rs->GetInt(10, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> previewBody(rs->GetString(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(12, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(13, &ret));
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

int RequestCreateMhtmlFile::CreateBoundary()
{
	StringBase *boundary = new StringBase();
	char hash[21];
	email_memset(hash, 0, sizeof(hash));
	IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");
	if (md5 == NULL) {
		delete boundary;
		return 0x80106A04;
	}
	StringBase *date = GetCurrentDateString();
	md5->Update(date);
	int digestLength = md5->GetDigestLength();
	char *digest = (char *)emailMalloc(digestLength);
	if (digest == NULL) {
		delete date;
		delete md5;
		delete boundary;
		return 0x80106A04;
	}
	email_memset(digest, 0, sizeof(digest));
	char *hex = (char *)emailMalloc(digestLength * 2 + 1);
	if (hex == NULL) {
		emailFree(digest);
		delete date;
		delete md5;
		delete boundary;
		return 0x80106A04;
	}
	email_memset(hex, 0, digestLength * 2 + 1);
	int ret = md5->Digest(digest, 0, digestLength);
	if (ret != 0) {
		emailFree(hex);
		emailFree(digest);
		delete date;
		delete md5;
		delete boundary;
		return ret;
	}
	int hexResult = IbisMessageDigest::ToHexString((const unsigned char *)digest, digestLength, hex, 0,
						       digestLength * 2 + 1);
	if (hexResult < 0) {
		emailFree(hex);
		emailFree(digest);
		delete date;
		delete md5;
		delete boundary;
		return hexResult;
	}
	sceClibSnprintf(hash, sizeof(hash), "%s", hex);
	hash[20] = '\0';
	boundary->Append("______PS_VITA_EMAIL_APP_MHTML_BOUNDARY_", -1);
	boundary->Append(hash, -1);
	boundary->Append("______", -1);
	emailFree(hex);
	emailFree(digest);
	sceClibSnprintf(m_boundary, sizeof(m_boundary), "%s", boundary->GetString());
	m_boundary[sizeof(m_boundary) - 1] = '\0';
	delete date;
	delete md5;
	delete boundary;
	return hexResult;
}

bool RequestCreateMhtmlFile::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;
	int ret = CreateBoundary();
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 66);
		return false;
	}
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 73);
		return false;
	}
	EmailMessage *message = new EmailMessage();
	ret = GetMessage(db.operator->(), m_messageId, message);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 81);
		delete message;
		return false;
	}
	ret = CreateMhtmlFile(db.operator->(),
			      message->fromAddress ? message->fromAddress->GetString() : NULL,
			      message->receivedDate ? message->receivedDate->GetString() : NULL,
			      message->references ? message->references->GetString() : NULL);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 88);
		RemoveMhtmlFile();
		delete message;
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	delete message;
	return true;
}

bool RequestCreateMhtmlFile::CheckParameter(EventListener *listener)
{
	return false;
}
