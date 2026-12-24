/*
 * Implementation of msg_api allocator hooks, UniqueId, FileStream, and
 * SQLite wrapper classes.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/stdlib.h>
#include <sqlite3.h>
#include "msg_api_util.h"

namespace msg_api {

void *(*g_allocFn)(size_t) = sce_paf_malloc;
void *(*g_reallocFn)(void *, size_t) = sce_paf_realloc;
void (*g_freeFn)(void *) = sce_paf_free;

void *Alloc(SceSize size)
{
	return g_allocFn(size);
}

void *Realloc(void *ptr, SceSize size)
{
	return g_reallocFn(ptr, size);
}

void Free(void *ptr)
{
	g_freeFn(ptr);
}

UniqueId::UniqueId()
	: m_nextId(1)
{
	m_mutex.Create("SceMsgApiUniqueId");
}

UniqueId::~UniqueId()
{
	m_mutex.Destroy();
}

bool UniqueId::IsValid() const
{
	return m_mutex.IsCreated();
}

SceInt32 UniqueId::AllocId()
{
	ScopedLock lock(&m_mutex);
	SceInt32 id;
	do {
		id = m_nextId++;
	} while (m_activeIds.find(id) != m_activeIds.end());
	m_activeIds.insert(id);
	return id;
}

void UniqueId::ReleaseId(SceInt32 id)
{
	ScopedLock lock(&m_mutex);
	m_activeIds.erase(id);
}

FileStream::FileStream()
	: m_fd(-1)
{
}

FileStream::~FileStream()
{
	Close();
}

void FileStream::Close()
{
	if (m_fd != -1) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
}

bool FileStream::Open(const char *path, OpenMode mode)
{
	switch (mode) {
	case OPEN_READ:
		m_fd = sceIoOpen(path, 0x10001, 0x100);
		break;
	case OPEN_WRITE_NEW:
		m_fd = sceIoOpen(path, 0x10602, 0x187);
		break;
	case OPEN_WRITE_APP:
		m_fd = sceIoOpen(path, 0x10202, 0x187);
		break;
	case OPEN_RDWR_NEW:
		m_fd = sceIoOpen(path, 0x10603, 0x187);
		break;
	default:
		break;
	}
	if (m_fd >= 0)
		return true;
	m_fd = -1;
	return false;
}

SceInt32 FileStream::Read(void *buf, SceSize size)
{
	if (m_fd == -1)
		return -3;
	return sceIoRead(m_fd, buf, size);
}

SceInt32 FileStream::Write(const void *buf, SceSize size)
{
	if (m_fd == -1)
		return -3;
	return sceIoWrite(m_fd, buf, size);
}

SceInt32 FileStream::Seek(SceInt32 offset, SceInt32 whence)
{
	if (m_fd == -1)
		return -3;
	switch (whence) {
	case 0:
		return sceIoLseek(m_fd, offset, SCE_SEEK_SET);
	case 1:
		return sceIoLseek(m_fd, offset, SCE_SEEK_CUR);
	case 2:
		return sceIoLseek(m_fd, offset, SCE_SEEK_END);
	default:
		return -1;
	}
}

SceInt32 FileStream::GetSize()
{
	SceInt32 cur = Seek(0, 1);
	SceInt32 end = Seek(0, 2);
	Seek(cur, 0);
	return end;
}

SqliteStmt::SqliteStmt(sqlite3_stmt *stmt)
	: m_stmt(stmt)
{
}

SqliteStmt::~SqliteStmt()
{
	if (m_stmt != NULL) {
		sqlite3_finalize(m_stmt);
		m_stmt = NULL;
	}
}

IntrusivePtr<SqliteResult> SqliteStmt::Execute()
{
	IntrusivePtr<SqliteResult> out;
	if (m_stmt != NULL) {
		switch (sqlite3_step(m_stmt)) {
		case SQLITE_ROW:
			out = IntrusivePtr<SqliteResult>(new SqliteResult(this, m_stmt, false));
			break;
		case SQLITE_DONE:
			out = IntrusivePtr<SqliteResult>(new SqliteResult(this, m_stmt, true));
			break;
		default:
			break;
		}
	}
	return out;
}

SceInt32 SqliteStmt::Reset()
{
	if (m_stmt != NULL)
		return sqlite3_reset(m_stmt);
	return SQLITE_ERROR;
}

SceInt32 SqliteStmt::BindInt64(SceInt32 index, SceInt64 value)
{
	return sqlite3_bind_int64(m_stmt, index + 1, value);
}

SceInt32 SqliteStmt::BindText(SceInt32 index, const char *text, bool copy)
{
	return sqlite3_bind_text(m_stmt, index + 1, text, -1,
				 copy ? SQLITE_TRANSIENT : SQLITE_STATIC);
}

SqliteDb::SqliteDb()
	: m_db(NULL)
{
}

SqliteDb::~SqliteDb()
{
	if (m_db != NULL) {
		sqlite3_close(m_db);
		m_db = NULL;
	}
}

SceInt32 SqliteDb::Open(const char *path, SceInt32 flags)
{
	if (m_db != NULL)
		return SQLITE_ERROR;

	int sqliteFlags = 0;
	switch (flags) {
	case DB_OPEN_READONLY:
		sqliteFlags = 0x10000001;
		break;
	case DB_OPEN_RDWR:
		sqliteFlags = 0x10000006;
		break;
	default:
		break;
	}

	sqlite3 *db;
	int rc = sqlite3_open_v2(path, &db, sqliteFlags, NULL);
	if (rc == SQLITE_OK) {
		m_db = db;
		sqlite3_busy_timeout(m_db, 20000);
	}
	return rc;
}

IntrusivePtr<SqliteStmt> SqliteDb::Prepare(const char *sql)
{
	IntrusivePtr<SqliteStmt> out;
	if (m_db != NULL) {
		sqlite3_stmt *stmt;
		if (sqlite3_prepare(m_db, sql, -1, &stmt, NULL) == SQLITE_OK)
			out = IntrusivePtr<SqliteStmt>(new SqliteStmt(stmt));
	}
	return out;
}

IntrusivePtr<SqliteBlobStream> SqliteDb::OpenBlob(const char *dbName, const char *tableName,
						  const char *colName, SceInt64 rowId,
						  SceInt32 flags, ISyncObject *lock)
{
	IntrusivePtr<SqliteBlobStream> out;
	if (m_db != NULL) {
		sqlite3_blob *blob;
		if (sqlite3_blob_open(m_db, dbName, tableName, colName, rowId, flags, &blob) == SQLITE_OK)
			out = IntrusivePtr<SqliteBlobStream>(new SqliteBlobStream(blob, lock));
	}
	return out;
}

SceInt32 SqliteDb::GetErrCode()
{
	return sqlite3_errcode(m_db);
}

__attribute__((noinline))
SqliteResult::SqliteResult(SqliteStmt *stmt, sqlite3_stmt *rawStmt, bool atEnd)
	: m_stmt(atEnd ? NULL : stmt)
	, m_rawStmt(rawStmt)
	, m_atEnd(atEnd)
{
}

SqliteResult::~SqliteResult()
{
}

bool SqliteResult::Next()
{
	if (m_atEnd)
		return false;

	switch (sqlite3_step(m_rawStmt)) {
	case SQLITE_ROW:
		return true;
	case SQLITE_DONE:
		m_atEnd = true;
		m_stmt = NULL;
		break;
	default:
		break;
	}
	return false;
}

SceInt32 SqliteResult::GetColumnType(SceInt32 col)
{
	return sqlite3_column_type(m_rawStmt, col);
}

SceInt32 SqliteResult::GetColumnInt(SceInt32 col)
{
	return sqlite3_column_int(m_rawStmt, col);
}

SceInt64 SqliteResult::GetColumnInt64(SceInt32 col)
{
	return sqlite3_column_int64(m_rawStmt, col);
}

const char *SqliteResult::GetColumnText(SceInt32 col)
{
	return reinterpret_cast<const char *>(sqlite3_column_text(m_rawStmt, col));
}

SqliteBlobStream::SqliteBlobStream(sqlite3_blob *blob, ISyncObject *lock)
	: m_blob(blob)
	, m_lock(lock)
	, m_pos(0)
{
	if (m_lock != NULL)
		m_lock->Wait(NULL);
}

SqliteBlobStream::~SqliteBlobStream()
{
	if (m_blob != NULL)
		sqlite3_blob_close(m_blob);
	if (m_lock != NULL)
		m_lock->Signal();
}

SceInt32 SqliteBlobStream::Read(void *buf, SceSize size)
{
	SceInt32 readSize = size;
	if (GetSize() - m_pos < size)
		readSize = GetSize() - m_pos;
	if (sqlite3_blob_read(m_blob, buf, readSize, m_pos) != SQLITE_OK)
		return -7;
	m_pos += readSize;
	return readSize;
}

SceInt32 SqliteBlobStream::Write(const void *buf, SceSize size)
{
	if (sqlite3_blob_write(m_blob, buf, static_cast<int>(size), static_cast<int>(m_pos)) != SQLITE_OK)
		return -7;
	m_pos += size;
	return static_cast<SceInt32>(size);
}

SceInt32 SqliteBlobStream::Seek(SceInt32 offset, SceInt32 whence)
{
	(void)whence;
	/* Sony selects the mode with the offset, not with whence */
	switch (offset) {
	case 0:
		m_pos = offset;
		break;
	case 1: {
		m_pos += offset;
		SceInt32 size = GetSize();
		if (m_pos < 0)
			m_pos = 0;
		else if (m_pos > size)
			m_pos = size;
		break;
	}
	case 2:
		m_pos = GetSize() + ((offset < 0) ? offset : 0);
		break;
	default:
		break;
	}
	return m_pos;
}

SceInt32 SqliteBlobStream::GetSize()
{
	return sqlite3_blob_bytes(m_blob);
}

} /* namespace msg_api */
