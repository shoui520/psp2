#pragma once

#include "Object.h"
#include <sqlite3.h>

class SqliteDatabase;
class SqliteResultSet;

class SqlitePreparedStatement : public IbisObject {
public:
	SqlitePreparedStatement(SqliteDatabase *db, sqlite3_stmt *stmt, int lastRowId);
	virtual ~SqlitePreparedStatement();

	void Close();
	int ExecuteUpdate();
	int ExecuteQuery(SqliteResultSet **outResult);
	int BindInt(const char *paramName, int value);
	int BindText(const char *paramName, const char *value);
	sqlite3_int64 GetLastInsertRowId() const;

	sqlite3_stmt *GetStmt() const { return m_stmt; }

private:
	SqliteDatabase *m_db;
	sqlite3_stmt *m_stmt;
	int m_initRowId;
	sqlite3_int64 m_lastInsertRowId;
	bool m_closed;
};
