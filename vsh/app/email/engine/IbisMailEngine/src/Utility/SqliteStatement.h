#pragma once

#include "Object.h"
#include <sqlite3.h>

class SqliteStatement : public IbisObject {
public:
	explicit SqliteStatement(sqlite3 *db);
	virtual ~SqliteStatement();

	int ExecuteUpdate(const char *sql);

private:
	sqlite3 *m_db;
};
