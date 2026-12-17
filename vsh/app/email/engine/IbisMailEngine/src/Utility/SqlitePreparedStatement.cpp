#include "SqlitePreparedStatement.h"
#include "SqliteDatabase.h"
#include "SqliteResultSet.h"
#include "../Data/Connection.h"

SqlitePreparedStatement::SqlitePreparedStatement(SqliteDatabase *db, sqlite3_stmt *stmt, int lastRowId)
	: m_db(db), m_stmt(stmt), m_initRowId(lastRowId), m_closed(false)
{
}

void SqlitePreparedStatement::Close()
{
	if (m_stmt)
		email_sqlite3_finalize(m_stmt);
	m_stmt = NULL;
	m_initRowId = -1;
}

SqlitePreparedStatement::~SqlitePreparedStatement()
{
	Close();
}

int SqlitePreparedStatement::ExecuteUpdate()
{
	int rc = email_sqlite3_step(m_stmt);
	m_lastInsertRowId = email_sqlite3_last_insert_rowid(SqliteDatabase::GetRawDb());
	if (rc == SQLITE_DONE)
		return email_sqlite3_changes(SqliteDatabase::GetRawDb());
	return SqliteDatabase::ConvertError(rc);
}

int SqlitePreparedStatement::ExecuteQuery(SqliteResultSet **outResult)
{
	if (!outResult)
		return static_cast<int>(0x80106A03u);

	if (*outResult) {
		delete *outResult;
		*outResult = NULL;
	}

	*outResult = new SqliteResultSet(this);
	return 0;
}

int SqlitePreparedStatement::BindInt(const char *paramName, int value)
{
	int idx = email_sqlite3_bind_parameter_index(m_stmt, paramName);
	int rc = email_sqlite3_bind_int(m_stmt, idx, value);
	if (rc != 0)
		return SqliteDatabase::ConvertError(rc);
	return 0;
}

int SqlitePreparedStatement::BindText(const char *paramName, const char *value)
{
	int idx = email_sqlite3_bind_parameter_index(m_stmt, paramName);
	int rc = email_sqlite3_bind_text(m_stmt, idx, value, -1, -1);
	if (rc != 0)
		return SqliteDatabase::ConvertError(rc);
	return 0;
}

sqlite3_int64 SqlitePreparedStatement::GetLastInsertRowId() const
{
	return m_lastInsertRowId;
}
