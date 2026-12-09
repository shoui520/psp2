/*
 * UniqueId generator, FileStream, and SQLite wrapper classes for msg_api.
 */
#ifndef MSG_API_UTIL_H
#define MSG_API_UTIL_H

#include <stddef.h>
#include <scetypes.h>
#include <std/set>
#include "msg_api_types.h"
#include "msg_api_sync.h"

struct sqlite3;
struct sqlite3_stmt;
struct sqlite3_blob;

namespace msg_api {

/* Thread-safe unique task ID generator */
class UniqueId {
public:
	UniqueId();
	~UniqueId();

	bool IsValid() const;
	SceInt32 AllocId();
	void ReleaseId(SceInt32 id);

private:
	Mutex m_mutex;
	SceInt32 m_nextId;
	paf::set<SceInt32> m_activeIds;
};

/* Kernel file I/O stream (12 bytes) */
class FileStream : public IStream {
public:
	enum OpenMode {
		OPEN_READ       = 0,
		OPEN_WRITE_NEW  = 1,
		OPEN_WRITE_APP  = 2,
		OPEN_RDWR_NEW   = 3
	};

	FileStream();
	virtual ~FileStream();

	bool Open(const char *path, OpenMode mode);
	void Close();

	virtual SceInt32 Read(void *buf, SceSize size);
	virtual SceInt32 Write(const void *buf, SceSize size);
	virtual SceInt32 Seek(SceInt32 offset, SceInt32 whence);
	virtual SceInt32 GetSize();

	SceUID m_fd;
};

class SqliteStmt;

/* SQLite query result cursor (20 bytes) */
class SqliteResult : public RefObj {
public:
	SqliteResult(SqliteStmt *stmt, sqlite3_stmt *rawStmt, bool atEnd);
	virtual ~SqliteResult();

	bool Next();
	bool IsEnd() const { return m_atEnd; }

	SceInt32 GetColumnType(SceInt32 col);
	SceInt32 GetColumnInt(SceInt32 col);
	SceInt64 GetColumnInt64(SceInt32 col);
	const char *GetColumnText(SceInt32 col);

	IntrusivePtr<SqliteStmt> m_stmt;
	sqlite3_stmt *m_rawStmt;
	bool m_atEnd;
};

/* SQLite prepared statement wrapper (12 bytes) */
class SqliteStmt : public RefObj {
public:
	__attribute__((noinline)) SqliteStmt(sqlite3_stmt *stmt);
	virtual ~SqliteStmt();

	IntrusivePtr<SqliteResult> Execute();
	SceInt32 Reset();
	SceInt32 BindInt64(SceInt32 index, SceInt64 value);
	SceInt32 BindText(SceInt32 index, const char *text, bool copy);

	sqlite3_stmt *m_stmt;
};

/* SQLite incremental BLOB I/O stream (24 bytes) */
class SqliteBlobStream : public IStream {
public:
	__attribute__((noinline)) SqliteBlobStream(sqlite3_blob *blob, ISyncObject *lock);
	virtual ~SqliteBlobStream();

	virtual SceInt32 Read(void *buf, SceSize size);
	virtual SceInt32 Write(const void *buf, SceSize size);
	virtual SceInt32 Seek(SceInt32 offset, SceInt32 whence);
	virtual SceInt32 GetSize();

	sqlite3_blob *m_blob;
	ISyncObject *m_lock;
	SceInt64 m_pos;
};

/* SQLite database handle wrapper (12 bytes) */
class SqliteDb : public RefObj {
public:
	enum OpenFlags {
		DB_OPEN_READONLY = 0,
		DB_OPEN_RDWR     = 1
	};

	SqliteDb();
	virtual ~SqliteDb();

	SceInt32 Open(const char *path, SceInt32 flags);
	IntrusivePtr<SqliteStmt> Prepare(const char *sql);
	IntrusivePtr<SqliteBlobStream> OpenBlob(const char *dbName, const char *tableName,
						const char *colName, SceInt64 rowId,
						SceInt32 flags, ISyncObject *lock);
	SceInt32 GetErrCode();

	sqlite3 *m_db;
};

} /* namespace msg_api */

#endif
