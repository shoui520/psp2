#pragma once

#include "Object.h"
#include "Integer.h"
#include "StringBase.h"

class SqlitePreparedStatement;

class SqliteResultSet : public IbisObject {
public:
	explicit SqliteResultSet(SqlitePreparedStatement *stmt);
	virtual ~SqliteResultSet();

	bool Next(int *outError);
	IbisInteger *GetInt(int column, int *outError);
	StringBase *GetString(int column, int *outError);

private:
	SqlitePreparedStatement *m_stmt;
	int m_rowCount;
};
