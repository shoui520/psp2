#include "SqliteResultSet.h"
#include "SqlitePreparedStatement.h"
#include "SqliteDatabase.h"
#include "../Data/Connection.h"

SqliteResultSet::SqliteResultSet(SqlitePreparedStatement *stmt)
	: m_stmt(stmt), m_rowCount(0)
{
}

SqliteResultSet::~SqliteResultSet()
{
	m_stmt = NULL;
	m_rowCount = 0;
}

bool SqliteResultSet::Next(int *outError)
{
	if (!m_stmt) {
		*outError = static_cast<int>(0x80106A03u);
		return false;
	}

	int rc = email_sqlite3_step(m_stmt->GetStmt());
	if (rc == SQLITE_DONE) {
		*outError = 0;
		return false;
	}
	if (rc == SQLITE_ROW) {
		++m_rowCount;
		*outError = 0;
		return true;
	}
	*outError = SqliteDatabase::ConvertError(rc);
	return false;
}

IbisInteger *SqliteResultSet::GetInt(int column, int *outError)
{
	if (!outError)
		return NULL;
	if (!m_stmt) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	if (*outError != 0)
		return NULL;

	*outError = 0;
	return new IbisInteger(email_sqlite3_column_int(m_stmt->GetStmt(), column));
}

StringBase *SqliteResultSet::GetString(int column, int *outError)
{
	if (!outError)
		return NULL;
	if (!m_stmt) {
		*outError = static_cast<int>(0x80106A03u);
		return NULL;
	}
	if (*outError != 0)
		return NULL;

	*outError = 0;
	return new StringBase(reinterpret_cast<const char *>(email_sqlite3_column_text(m_stmt->GetStmt(), column)));
}
