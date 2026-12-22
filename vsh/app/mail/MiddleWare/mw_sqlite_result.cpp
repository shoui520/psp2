/* The rows a statement of the message middleware gives. */
#include <stddef.h>
#include <scetypes.h>
#include <sqlite3.h>
#include "mw_sqlite.h"

namespace msgmw {

SqliteResult::SqliteResult(SqliteStmt *owner, sqlite3_stmt *stmt, bool end)
	: m_stmt(stmt), m_end(end)
{
	if (!end) {
		m_owner = owner;
		m_owner->AddRef();
	} else {
		m_owner = NULL;
	}
}

SqliteResult::~SqliteResult()
{
	if (m_owner != NULL)
		m_owner->Release();
}

bool SqliteResult::Next()
{
	if (m_end)
		return false;
	switch (sqlite3_step(m_stmt)) {
	case SQLITE_ROW:
		return true;
	case SQLITE_DONE:
		m_end = true;
		m_owner->Release();
		m_owner = NULL;
		break;
	}
	return false;
}

int SqliteResult::GetInt(int column)
{
	return sqlite3_column_int(m_stmt, column);
}

SceInt64 SqliteResult::GetInt64(int column)
{
	return sqlite3_column_int64(m_stmt, column);
}

const char *SqliteResult::GetText(int column)
{
	return (const char *)sqlite3_column_text(m_stmt, column);
}

}
