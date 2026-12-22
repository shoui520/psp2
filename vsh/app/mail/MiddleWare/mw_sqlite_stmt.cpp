/* A prepared statement of the message middleware. */
#include <stddef.h>
#include <scetypes.h>
#include <sqlite3.h>
#include "mw_sqlite.h"

namespace msgmw {

SqliteStmt::SqliteStmt(sqlite3_stmt *stmt) : m_stmt(stmt)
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
	IntrusivePtr<SqliteResult> result;

	if (m_stmt != NULL) {
		switch (sqlite3_step(m_stmt)) {
		case SQLITE_ROW:
			result = IntrusivePtr<SqliteResult>(new SqliteResult(this, m_stmt, false));
			break;
		case SQLITE_DONE:
			result = IntrusivePtr<SqliteResult>(new SqliteResult(this, m_stmt, true));
			break;
		}
	}
	return result;
}

int SqliteStmt::Reset()
{
	int err = SQLITE_ERROR;

	if (m_stmt != NULL)
		err = sqlite3_reset(m_stmt);
	return err;
}

int SqliteStmt::BindInt64(int index, SceInt64 value)
{
	return sqlite3_bind_int64(m_stmt, index + 1, value);
}

int SqliteStmt::BindText(int index, const char *text, bool copy)
{
	return sqlite3_bind_text(m_stmt, index + 1, text, -1,
				 copy ? SQLITE_TRANSIENT : SQLITE_STATIC);
}

int SqliteStmt::BindBlob(int index, const void *data, int size, bool copy)
{
	return sqlite3_bind_blob(m_stmt, index + 1, data, size,
				 copy ? SQLITE_TRANSIENT : SQLITE_STATIC);
}

int SqliteStmt::BindNull(int index)
{
	return sqlite3_bind_null(m_stmt, index + 1);
}

}
