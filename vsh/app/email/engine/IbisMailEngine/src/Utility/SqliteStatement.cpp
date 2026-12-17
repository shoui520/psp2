#include "SqliteStatement.h"
#include "SqliteDatabase.h"
#include "../Data/Connection.h"

SqliteStatement::SqliteStatement(sqlite3 *db)
	: m_db(db)
{
}

SqliteStatement::~SqliteStatement()
{
}

int SqliteStatement::ExecuteUpdate(const char *sql)
{
	if (!m_db)
		return 0;

	char *errmsg = NULL;
	int rc = email_sqlite3_exec(m_db, sql, NULL, NULL, &errmsg);
	if (rc != 0) {
		int err = SqliteDatabase::ConvertError(rc);
		if (errmsg)
			email_sqlite3_free(errmsg);
		return err;
	}
	return email_sqlite3_changes(m_db);
}
