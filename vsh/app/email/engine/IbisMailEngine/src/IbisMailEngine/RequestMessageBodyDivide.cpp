#include "RequestMessageBodyDivide.h"
#include "../Data/MessageBody.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageBodyDivide.cpp")

RequestMessageBodyDivide::RequestMessageBodyDivide(int sequenceId)
	: EventRequest(sequenceId, 1214, 1214)
{
	m_accountId = 0;
	m_folderId = -6;
	m_messageId = 0;
	m_offset = 0;
	m_length = 0;
	m_mode = 0;
}

void RequestMessageBodyDivide::ClearParameter()
{
}

RequestMessageBodyDivide::~RequestMessageBodyDivide()
{
}

int RequestMessageBodyDivide::ReadMessageBody(MessageBody **outBody, const char *filePath,
					      const char *charset)
{
	int ret = 0;
	IbisAutoPtr<IbisFile> file(new IbisFile(filePath, false));
	if (file.Get() == NULL)
		return 0x80106A04;
	if (!file->Exists()) {
		ret = 0x80106A41;
		return ret;
	}
	IbisAutoPtr<IbisInputStream> fileStream(new FileInputStream(file.Get(), false));
	fileStream->Skip(m_offset);
	IbisInputStream *stream = new BufferedInputStream(fileStream.Release(), 0, true);
	if (stream == NULL)
		return 0x80106A04;
	char *buffer = new char[10240];
	int length = 10240;
	MessageBody *body = new MessageBody(charset);
	if (m_length < 10240)
		length = m_length;
	*outBody = body;
	int total = 0;
	for (;;) {
		int count = stream->Read(buffer, 0, length);
		if (count <= 0)
			break;
		(*outBody)->Append(buffer, count);
		total += count;
		length = m_length - total;
		if (length > 10240)
			length = 10240;
	}
	delete[] buffer;
	delete stream;
	return ret;
}

int RequestMessageBodyDivide::GetPartInfo(SqliteDatabase *db, StringBase **outFilePath,
					  StringBase **outCharset, int type)
{
	if (db == NULL)
		return 0x80106A04;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPartCharsetAndFilePathByTypeAlt());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":Type", type);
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
		*outCharset = rs->GetString(0, &ret);
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*outFilePath = rs->GetString(1, &ret);
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
	} else {
		ret = 0x80106AA0;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestMessageBodyDivide::Execute(EventListener *listener)
{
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 81);
		return false;
	}
	int type;
	switch (m_mode) {
	case 1:
		type = 0;
		break;
	case 2:
	case 3:
		type = 1;
		break;
	default:
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A01, 0, NULL, REQUEST_SOURCE, 96);
		return false;
	}
	IbisAutoPtr<StringBase> filePath;
	IbisAutoPtr<StringBase> charset;
	int ret = GetPartInfo(db.operator->(), filePath.GetAddress(), charset.GetAddress(), type);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 108);
		return false;
	}
	MessageBody *body = NULL;
	switch (m_mode) {
	case 1:
	case 2:
		ret = ReadMessageBody(&body, filePath->GetString(), charset->GetString());
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 120);
			return false;
		}
		break;
	case 3: {
		IbisAutoPtr<StringBase> mhtmlPath(GetMhtmlPath(m_messageId));
		if (mhtmlPath.Get() == NULL) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106A04, 0, NULL, REQUEST_SOURCE, 130);
			return false;
		}
		IbisAutoPtr<IbisFile> file(new IbisFile(mhtmlPath->GetString(), false));
		if (!file->Exists()) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106ABE, 0, NULL, REQUEST_SOURCE, 137);
			return false;
		}
		ret = ReadMessageBody(&body, mhtmlPath->GetString(), charset->GetString());
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 143);
			return false;
		}
		break;
	}
	default:
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A01, 0, NULL, REQUEST_SOURCE, 149);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), body);
	return true;
}

bool RequestMessageBodyDivide::CheckParameter(EventListener *listener)
{
	if (m_mode <= 0 || m_mode > 3)
		return true;
	return false;
}
