#include "RequestMessageBodyLine.h"
#include "../Data/MessageBody.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageBodyLine.cpp")

#define CHARSET_UNKNOWN 0
#define CHARSET_UTF8 1
#define READ_BUFFER_SIZE 1024

RequestMessageBodyLine::RequestMessageBodyLine(int sequenceId)
	: EventRequest(sequenceId, 1215, 1215)
{
	m_accountId = 0;
	m_folderId = -6;
	m_messageId = 0;
	m_offset = 0;
	m_length = 0;
	m_charset = NULL;
	m_filePath = NULL;
}

void RequestMessageBodyLine::ClearParameter()
{
	if (m_charset) {
		delete m_charset;
		m_charset = NULL;
	}
	if (m_filePath) {
		delete m_filePath;
		m_filePath = NULL;
	}
}

RequestMessageBodyLine::~RequestMessageBodyLine()
{
	ClearParameter();
}

int RequestMessageBodyLine::GetPartInfo()
{
	SqliteDatabaseRef db;
	if (db.operator->() == NULL)
		return SqliteDatabase::GetInitializeError();
	db.Get()->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db.Get()->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPartCharsetAndFilePathByType());
	if (ret < 0) {
		db.Get()->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":Type", 0);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db.Get()->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db.Get()->Unlock();
		return 0;
	}
	if (rs->Next(&ret)) {
		ret = 0;
		IbisAutoPtr<StringBase> charset(rs->GetString(0, &ret));
		IbisAutoPtr<StringBase> filePath(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db.Get()->Unlock();
			return ret;
		}
		m_charset = charset->ToUpperCase();
		m_filePath = filePath.Release();
	} else {
		ret = 0x80106AA0;
	}
	if (ret != 0) {
		stmt->Close();
		db.Get()->Unlock();
		return ret;
	}
	stmt->Close();
	db.Get()->Unlock();
	return 0;
}

bool RequestMessageBodyLine::Execute(EventListener *listener)
{
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	int ret;
	StringBase *filePath = m_filePath;
	if (filePath == NULL) {
		ret = GetPartInfo();
		filePath = m_filePath;
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 91);
			return false;
		}
	}
	StringBase *charset = m_charset;
	if (charset == NULL) {
		ret = GetPartInfo();
		charset = m_charset;
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 97);
			return false;
		}
	}
	if (CharsetConverter::GetCharsetId(charset) == CHARSET_UNKNOWN) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB6, 0, NULL, REQUEST_SOURCE, 106);
		return false;
	}

	IbisFile *file = new IbisFile(filePath->GetString(), false);
	if (!file->Exists()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A41, 0, NULL, REQUEST_SOURCE, 113);
		delete file;
		return false;
	}
	FileInputStream *fileStream = new FileInputStream(file, false);
	fileStream->SetReadLimit(m_offset + m_length);
	IbisInputStream *stream = new BufferedInputStream(fileStream, 0, true);
	IbisInputStream *bufferedStream = stream;
	CharsetConverter *converter;
	int charsetId = CharsetConverter::GetCharsetId(charset);
	if (charsetId == CHARSET_UNKNOWN || charsetId == CHARSET_UTF8) {
		bufferedStream = NULL;
		converter = NULL;
	} else {
		converter = new CharsetConverter(bufferedStream, charsetId);
		stream = converter->GetInputStream(CHARSET_UTF8);
	}
	if (stream == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A04, 0, NULL, REQUEST_SOURCE, 144);
		delete converter;
		delete bufferedStream;
		delete file;
		return false;
	}
	ret = stream->Skip(m_offset);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 152);
		delete stream;
		delete converter;
		delete bufferedStream;
		delete file;
		return false;
	}
	MessageBody *body = new MessageBody(charset->GetString());
	body->Append("", 0);
	char buffer[READ_BUFFER_SIZE];
	int readLen;
	do {
		readLen = stream->Read(buffer, 0, sizeof(buffer));
		if (readLen > 0)
			body->Append(buffer, readLen);
	} while (readLen > 0);
	if (readLen < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  readLen, 0, NULL, REQUEST_SOURCE, 166);
		delete stream;
		delete converter;
		delete bufferedStream;
		delete file;
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), body);
	delete stream;
	delete converter;
	delete bufferedStream;
	delete file;
	return true;
}

bool RequestMessageBodyLine::CheckParameter(EventListener *listener)
{
	return false;
}
