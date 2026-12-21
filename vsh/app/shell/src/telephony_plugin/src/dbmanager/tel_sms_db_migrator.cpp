/*
 * tel_sms_db_migrator.cpp: migrates legacy telephony SMS SQLite database into
 * the newly copied template database.
 * 3.650.011-CEX: 0x813E75C0..0x813E8983.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <file/localfile.h>
#include <dir/dir.h>
#include <buffer/buffer.h>
#include <dbutil/connection.h>
#include <dbutil/rowid_result.h>
#include <dbutil/record.h>
#include <dbutil/statement.h>
#include "tel_sms_dbmanager.h"

extern "C" void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);

namespace telephony {

namespace {

static const char *const kTemplateDbPath = "vs0:vsh/shell/telephony/telephony_sms.db";
static const char *const kImportDbAlias = "importdb";
static const size_t kCopyBufferSize = 0x8000u;

static const int kTelErrDbAllocFailed = -2146424831;   /* 0x80102801 */
static const int kTelErrDbNotFound = -2146424829;      /* 0x80102803 */
static const int kTelErrDbQueryFailed = -2146424814;   /* 0x80102812 */

static TelephonyResult findMappedId(const paf::vector<SceInt64> &oldIds,
				    SceInt64 oldId, SceInt64 *outNewId)
{
	for (size_t i = 0; i < oldIds.size(); ++i) {
		if (oldIds[i] == oldId) {
			*outNewId = static_cast<SceInt64>(i + 1);
			return TelephonyResult(TEL_OK);
		}
	}
	return TelephonyResult(kTelErrDbNotFound);
}

static TelephonyResult createParentDirectories(const paf::string &filePath)
{
	size_t bufLen = filePath.size() + 1;
	char *buf = new char[bufLen];
	if (buf == NULL)
		return TelephonyResult(kTelErrDbAllocFailed);

	const char *src = filePath.c_str();
	const char *cursor = src + 1;
	TelephonyResult res(TEL_OK);
	while (true) {
		const char *slash = sce_paf_strchr(cursor, '/');
		if (slash == NULL)
			break;
		size_t prefixLen = static_cast<size_t>(slash - src);
		sce_paf_strncpy(buf, src, prefixLen);
		buf[prefixLen] = '\0';
		int err = paf::Dir::Create(buf, 0x106u);
		if (err != 0 && err != -2147418095) { /* SCE_ERROR_ERRNO_EEXIST */
			res = TelephonyResult(err);
			break;
		}
		cursor = slash + 1;
	}
	delete[] buf;
	return res;
}

} /* anonymous namespace */

/* 0x813E75C0 */
TelSmsDbMigrator::TelSmsDbMigrator(const paf::string &oldDbPath,
				   const paf::string &newDbPath)
	: m_connection(NULL),
	  m_oldDbPath(oldDbPath),
	  m_newDbPath(newDbPath)
{
	m_tempDbPath = newDbPath + ".tmp";
}

TelSmsDbMigrator::~TelSmsDbMigrator()
{
}

/* 0x813E76A4 */
TelephonyResult TelSmsDbMigrator::RemoveFileIfExists(const paf::string &path)
{
	TelephonyResult res;
	const char *cpath = path.c_str();
	paf::LocalFileStat st;
	int err = paf::LocalFile::Getstat(cpath, &st);
	if (err != 0) {
		res.SetCode(err);
		return res;
	}

	err = paf::LocalFile::RemoveFile(cpath);
	if (err != 0) {
		res.SetCode(err);
		return res;
	}

	return res;
}

/* 0x813E7770 */
TelephonyResult TelSmsDbMigrator::DetachAndClose()
{
	TelephonyResult res;
	dbutil::Connection *conn = m_connection;
	if (conn == NULL)
		return res;

	int err;
	{
		paf::string alias(kImportDbAlias);
		err = conn->Detach(alias);
	}
	if (err != 0)
		res.SetCode(err);

	err = m_connection->Close();
	if (err != 0)
		res.SetCode(err);

	delete m_connection;
	m_connection = NULL;
	return res;
}

/* 0x813E781A */
TelephonyResult TelSmsDbMigrator::MigrateHistoryTable(
	const paf::vector<SceInt64> &oldMsgIds,
	const paf::vector<SceInt64> &oldPeerIds)
{
	paf::string selectSql = telFormatString(
		"SELECT HistoryID, MessageID, PeerID, Status, CreatedTime, LastUpdateTime FROM %s.SmsHistoryTbl;",
		kImportDbAlias);

	dbutil::RowidResult result;
	int err = m_connection->Execute(selectSql, 0, NULL, &result, NULL, NULL);
	if (err != 0)
		return TelephonyResult(err);

	for (int i = 0; i < result.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> record;
		paf::string cols("HistoryID, MessageID, PeerID, Status, CreatedTime, LastUpdateTime ");
		result.OpenRecord(i, cols, &record);

		dbutil::Value valHistId, valMsgId, valPeerId, valStatus, valCreated, valUpdated;
		record->GetValue(0, &valHistId);
		record->GetValue(1, &valMsgId);
		record->GetValue(2, &valPeerId);
		record->GetValue(3, &valStatus);
		record->GetValue(4, &valCreated);
		record->GetValue(5, &valUpdated);

		SceInt64 newMsgId = 0;
		if (findMappedId(oldMsgIds, valMsgId.data.integer, &newMsgId).GetCode() != 0)
			continue;

		SceInt64 newPeerId = 0;
		if (findMappedId(oldPeerIds, valPeerId.data.integer, &newPeerId).GetCode() != 0)
			continue;

		paf::string insertSql = telFormatString(
			"INSERT INTO SmsHistoryTbl(MessageID, PeerID, Status, CreatedTime, LastUpdateTime )VALUES(%llu, %llu, %llu, '%s', '%s');",
			static_cast<unsigned long long>(newMsgId),
			static_cast<unsigned long long>(newPeerId),
			static_cast<unsigned long long>(valStatus.data.integer),
			valCreated.data.text,
			valUpdated.data.text);

		if (m_connection->Execute(insertSql, 0, NULL, NULL, NULL, NULL) != 0)
			return TelephonyResult(kTelErrDbQueryFailed);
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813E7BAA */
TelephonyResult TelSmsDbMigrator::MigrateMessageTable(
	paf::vector<SceInt64> *outOldMsgIds)
{
	paf::string selectSql = telFormatString(
		"SELECT MessageID, MessageKind, MessageType, strftime('%%Y-%%m-%%d %%H:%%M:%%f', HistoryTime, 'localtime'), CreatedTime, LastUpdateTime, Message, DeliverTime FROM %s.SmsMessageTbl;",
		kImportDbAlias);

	dbutil::RowidResult result;
	int err = m_connection->Execute(selectSql, 0, NULL, &result, NULL, NULL);
	if (err != 0)
		return TelephonyResult(err);

	for (int i = 0; i < result.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> record;
		paf::string cols(
			"MessageID, MessageKind, MessageType, strftime('%Y-%m-%d %H:%M:%f', HistoryTime, 'localtime'), CreatedTime, LastUpdateTime, Message, DeliverTime ");
		result.OpenRecord(i, cols, &record);

		dbutil::Value vals[8];
		for (int c = 0; c < 8; ++c)
			record->GetValue(c, &vals[c]);

		paf::string insertSql = telFormatString(
			"INSERT INTO SmsMessageTbl(MessageKind, MessageType, HistoryTime, CreatedTime, LastUpdateTime, Message, DeliverTime )VALUES(?, ?, julianday(?), ?, ?, ?, ?);");

		dbutil::RefPtr<dbutil::Statement> stmt;
		if (m_connection->Prepare(insertSql, &stmt) != 0)
			return TelephonyResult(kTelErrDbQueryFailed);

		for (int bindIdx = 1; bindIdx <= 7; ++bindIdx) {
			if (stmt->Bind(bindIdx, &vals[bindIdx], false) != 0) {
				stmt->Finalize();
				return TelephonyResult(kTelErrDbQueryFailed);
			}
		}

		if (stmt->Step(1) < 2u) {
			outOldMsgIds->push_back(vals[0].data.integer);
		}
		stmt->Finalize();
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813E7EAA */
TelephonyResult TelSmsDbMigrator::MigratePeerTable(
	paf::vector<SceInt64> *outOldPeerIds)
{
	paf::string selectSql = telFormatString(
		"SELECT PeerID, PhoneNumber, CreatedTime, LastUpdateTime FROM %s.PeerTbl;",
		kImportDbAlias);

	dbutil::RowidResult result;
	int err = m_connection->Execute(selectSql, 0, NULL, &result, NULL, NULL);
	if (err != 0)
		return TelephonyResult(err);

	for (int i = 0; i < result.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> record;
		paf::string cols("PeerID, PhoneNumber, CreatedTime, LastUpdateTime ");
		result.OpenRecord(i, cols, &record);

		dbutil::Value valPeerId, valPhone, valCreated, valUpdated;
		record->GetValue(0, &valPeerId);
		record->GetValue(1, &valPhone);
		record->GetValue(2, &valCreated);
		record->GetValue(3, &valUpdated);

		paf::string insertSql = telFormatString(
			"INSERT INTO PeerTbl(PhoneNumber, CreatedTime, LastUpdateTime )VALUES('%s', '%s', '%s');",
			valPhone.data.text,
			valCreated.data.text,
			valUpdated.data.text);

		if (m_connection->Execute(insertSql, 0, NULL, NULL, NULL, NULL) != 0)
			return TelephonyResult(kTelErrDbQueryFailed);

		outOldPeerIds->push_back(valPeerId.data.integer);
	}
	return TelephonyResult(TEL_OK);
}

/* 0x813E80CC */
TelephonyResult TelSmsDbMigrator::OpenAndAttach(const paf::string &targetPath,
						const paf::string &importPath)
{
	TelephonyResult res;
	void *connMem = _ZnwjPN3paf6memory13HeapAllocatorE(sizeof(dbutil::Connection), telGetAllocator());
	m_connection = connMem ? new (connMem) dbutil::Connection() : NULL;
	if (m_connection == NULL) {
		res.SetCode(kTelErrDbAllocFailed);
		return res;
	}

	int err = m_connection->Open(targetPath, 0x10000002);
	if (err != 0) {
		delete m_connection;
		m_connection = NULL;
		res.SetCode(err);
		return res;
	}

	err = m_connection->SetBusyTimeout(10000);
	if (err != 0) {
		m_connection->Close();
		delete m_connection;
		m_connection = NULL;
		res.SetCode(err);
		return res;
	}

	paf::string pragmaSql("PRAGMA journal_mode=OFF;");
	err = m_connection->Execute(pragmaSql, 0, NULL, NULL, NULL, NULL);
	if (err != 0) {
		m_connection->Close();
		delete m_connection;
		m_connection = NULL;
		res.SetCode(err);
		return res;
	}

	paf::string attachAlias(kImportDbAlias);
	err = m_connection->Attach(importPath, attachAlias);
	if (err != 0) {
		m_connection->Close();
		delete m_connection;
		m_connection = NULL;
		res.SetCode(err);
		return res;
	}
	return res;
}

/* 0x813E8292 */
TelephonyResult TelSmsDbMigrator::ImportDatabase(const paf::string &oldPath,
						 const paf::string &tempPath)
{
	TelephonyResult res = OpenAndAttach(tempPath, oldPath);
	if (res.GetCode() != 0)
		return res;

	int err = m_connection->Begin(0);
	if (err != 0) {
		DetachAndClose();
		return TelephonyResult(err);
	}

	paf::vector<SceInt64> oldPeerIds;
	paf::vector<SceInt64> oldMsgIds;

	res = MigratePeerTable(&oldPeerIds);
	if (res.GetCode() == 0)
		res = MigrateMessageTable(&oldMsgIds);
	if (res.GetCode() == 0)
		res = MigrateHistoryTable(oldMsgIds, oldPeerIds);

	if (res.GetCode() != 0) {
		m_connection->Rollback();
		DetachAndClose();
		return res;
	}

	err = m_connection->Commit();
	DetachAndClose();
	if (err != 0)
		return TelephonyResult(err);

	return TelephonyResult(TEL_OK);
}

/* 0x813E84A0 */
TelephonyResult TelSmsDbMigrator::CopyFile(const paf::string &srcPath,
					   const paf::string &dstPath)
{
	TelephonyResult res;
	paf::LocalFile srcFile;
	paf::LocalFile dstFile;
	paf::LocalFileStat st;

	int err = paf::LocalFile::Getstat(srcPath.c_str(), &st);
	if (err != 0)
		return TelephonyResult(err);

	paf::common::SharedPtr<paf::MallocBuffer> buffer =
		paf::MallocBuffer::Allocate(kCopyBufferSize);
	if (buffer.get() == NULL)
		return TelephonyResult(kTelErrDbAllocFailed);

	paf::LocalFile::OpenArg openArg;
	openArg.filename = srcPath.c_str();
	openArg.flag = 1;
	openArg.mode = st.st_mode;
	err = srcFile.Open(&openArg);
	if (err != 0)
		return TelephonyResult(err);

	openArg.filename = dstPath.c_str();
	openArg.flag = 1539;
	openArg.mode = 262;
	err = dstFile.Open(&openArg);
	if (err != 0) {
		srcFile.Close();
		return TelephonyResult(err);
	}

	SceOff remaining = srcFile.GetFileSize();
	while (remaining > 0) {
		size_t chunk = (remaining > static_cast<SceOff>(kCopyBufferSize))
			? kCopyBufferSize
			: static_cast<size_t>(remaining);
		int bytesRead = srcFile.Read(buffer->GetAddr(), chunk);
		if (bytesRead == 0)
			break;
		if (bytesRead < 0) {
			res = TelephonyResult(bytesRead);
			break;
		}
		int bytesWritten = dstFile.Write(buffer->GetAddr(), static_cast<size_t>(bytesRead));
		if (bytesWritten < 0) {
			res = TelephonyResult(bytesWritten);
			break;
		}
		remaining -= bytesRead;
	}

	srcFile.Close();
	dstFile.Close();
	return res;
}

/* 0x813E873A */
TelephonyResult TelSmsDbMigrator::MigrateIfNeeded()
{
	TelephonyResult res;
	if (paf::LocalFile::Exists(m_newDbPath.c_str()))
		return res;

	createParentDirectories(m_newDbPath);
	RemoveFileIfExists(m_tempDbPath);

	paf::string templatePath(kTemplateDbPath);
	res = CopyFile(templatePath, m_tempDbPath);
	if (res.GetCode() == 0 && paf::LocalFile::Exists(m_oldDbPath.c_str()))
		res = ImportDatabase(m_oldDbPath, m_tempDbPath);

	if (res.GetCode() != 0) {
		RemoveFileIfExists(m_tempDbPath);
		return res;
	}

	int err = paf::LocalFile::RenameFile(m_tempDbPath.c_str(), m_newDbPath.c_str());
	if (err != 0)
		res.SetCode(err);

	return res;
}

} /* namespace telephony */
