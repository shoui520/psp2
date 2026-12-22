/* The SQLite classes of the message middleware. */
#ifndef MAIL_MIDDLEWARE_MW_SQLITE_H
#define MAIL_MIDDLEWARE_MW_SQLITE_H

#include <stddef.h>
#include <scetypes.h>
#include <sqlite3.h>
#include <std/string>
#include "mw_types.h"

namespace msgmw {

class SqliteResult;

/* a prepared statement; the parameters are counted from 0 */
class SqliteStmt : public RefObj {
public:
	explicit SqliteStmt(sqlite3_stmt *stmt);
	virtual ~SqliteStmt();

	/* the first step, or no result when that fails */
	IntrusivePtr<SqliteResult> Execute();
	int Reset();
	int BindInt64(int index, SceInt64 value);
	int BindText(int index, const char *text, bool copy);
	/* the statement gets a copy */
	int BindString(int index, paf::string text) { return BindText(index, text.c_str(), true); }
	int BindBlob(int index, const void *data, int size, bool copy);
	int BindNull(int index);

	sqlite3_stmt *m_stmt;		/* +0x08 */
};

/* the rows a statement gives; the columns are counted from 0 */
class SqliteResult : public RefObj {
public:
	SqliteResult(SqliteStmt *owner, sqlite3_stmt *stmt, bool end);
	virtual ~SqliteResult();

	bool Next();
	int GetInt(int column);
	SceInt64 GetInt64(int column);
	const char *GetText(int column);

	bool IsEnd() const { return m_end; }

	SqliteStmt *m_owner;		/* +0x08 */
	sqlite3_stmt *m_stmt;		/* +0x0C */
	bool m_end;			/* +0x10 */
};

class SqliteDb : public RefObj {
public:
	enum {
		OPEN_READ_ONLY	= 0,
		OPEN_READ_WRITE	= 1
	};

	SqliteDb();
	virtual ~SqliteDb();

	int Open(const char *path, int mode);
	IntrusivePtr<SqliteStmt> Prepare(const char *sql);
	IntrusivePtr<SqliteResult> Execute(const char *sql);
	int GetErrorCode();
	SceInt64 GetLastInsertRowId();

	sqlite3 *m_db;			/* +0x08 */
};

/* a transaction that ends with the scope: rolled back after SetRollback() */
class SqliteTransaction {
public:
	enum {
		JOURNAL_MEMORY	= 1,
		JOURNAL_OFF	= 2
	};

	SqliteTransaction(IntrusivePtr<SqliteDb> db, int flags);
	~SqliteTransaction();

	void SetRollback();

private:
	IntrusivePtr<SqliteDb> m_db;	/* +0x00 */
	bool m_rollback;		/* +0x04 */
};

}

#endif
