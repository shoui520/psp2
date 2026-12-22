/* A transaction of the message middleware. */
#include <stddef.h>
#include <scetypes.h>
#include <sqlite3.h>
#include "mw_sqlite.h"

namespace msgmw {

SqliteTransaction::SqliteTransaction(const IntrusivePtr<SqliteDb> &db, int flags)
	: m_db(db), m_rollback(false)
{
	if (m_db.Get() != NULL) {
		if (flags & JOURNAL_MEMORY)
			m_db->Execute("PRAGMA journal_mode = MEMORY;");
		else if (flags & JOURNAL_OFF)
			m_db->Execute("PRAGMA journal_mode = OFF;");
		m_db->Execute("BEGIN TRANSACTION;");
	}
}

SqliteTransaction::~SqliteTransaction()
{
	if (m_db.Get() != NULL) {
		const char *sql = "END TRANSACTION;";

		if (m_rollback)
			sql = "ROLLBACK TRANSACTION;";
		m_db->Execute(sql);
		m_db->Execute("PRAGMA journal_mode = DELETE;");
	}
}

void SqliteTransaction::SetRollback()
{
	m_rollback = true;
}

}
