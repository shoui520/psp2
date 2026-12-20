#pragma once

#include "Object.h"
#include "Mutex.h"
#include <sqlite3.h>

class SqliteStatement;
class SqlitePreparedStatement;

class SqliteDatabase : public IbisObject {
public:
	explicit SqliteDatabase(sqlite3 *db);
	virtual ~SqliteDatabase();

	static int ConvertError(int sqliteError);
	static void Close();
	static int Initialize();
	static void Finalize();
	static SqliteDatabase *GetInstance();
	static sqlite3 *GetRawDb() { return s_db; }
	static int GetInitializeError() { return s_lastError; }
	int GetLastError() const { return m_lastError; }

	bool BeginTransaction();
	bool CommitTransaction();
	bool RollbackTransaction();
	void Lock();
	void Unlock();
	void Flush();
	SqliteStatement *CreateStatement();
	int PrepareStatement(SqlitePreparedStatement **outStmt, const char *sql);

private:
	static sqlite3 *s_db;
	static IbisMutex *s_mutex;
	static SqliteDatabase *s_instance;
	static int s_lastError;

	int m_transactionDepth;
	int m_lockCount;
	int m_lastError;
};

class SqliteDatabaseRef {
public:
	SqliteDatabaseRef();
	~SqliteDatabaseRef();

	SqliteDatabase *operator->();
	SqliteDatabase *Get();

private:
	SqliteDatabase *m_db;
};
