/* A database of the message middleware. */
#include <stddef.h>
#include <scetypes.h>
#include <sqlite3.h>
#include "mw_sqlite.h"

namespace msgmw {

SqliteDb::SqliteDb() : m_db(NULL)
{
}

SqliteDb::~SqliteDb()
{
	if (m_db != NULL) {
		sqlite3_close(m_db);
		m_db = NULL;
	}
}

int SqliteDb::Open(const char *path, int mode)
{
	if (m_db != NULL)
		return SQLITE_ERROR;

	int flags = 0;

	switch (mode) {
	case OPEN_READ_ONLY:
		flags = 0x10000000 | SQLITE_OPEN_READONLY;
		break;
	case OPEN_READ_WRITE:
		flags = 0x10000000 | SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
		break;
	}

	sqlite3 *db;
	int err = sqlite3_open_v2(path, &db, flags, NULL);

	if (err == SQLITE_OK) {
		m_db = db;
		sqlite3_busy_timeout(m_db, 20000);
	}
	return err;
}

IntrusivePtr<SqliteStmt> SqliteDb::Prepare(const char *sql)
{
	IntrusivePtr<SqliteStmt> result;

	if (m_db != NULL) {
		sqlite3_stmt *stmt;

		if (sqlite3_prepare(m_db, sql, -1, &stmt, NULL) == SQLITE_OK)
			result = IntrusivePtr<SqliteStmt>(new SqliteStmt(stmt));
	}
	return result;
}

IntrusivePtr<SqliteResult> SqliteDb::Execute(const char *sql)
{
	IntrusivePtr<SqliteResult> result;

	if (m_db != NULL) {
		IntrusivePtr<SqliteStmt> stmt = Prepare(sql);

		if (stmt.Get() != NULL)
			result = stmt->Execute();
	}
	return result;
}

int SqliteDb::GetErrorCode()
{
	return sqlite3_errcode(m_db);
}

SceInt64 SqliteDb::GetLastInsertRowId()
{
	if (m_db != NULL)
		return sqlite3_last_insert_rowid(m_db);
	return 0;
}

}
