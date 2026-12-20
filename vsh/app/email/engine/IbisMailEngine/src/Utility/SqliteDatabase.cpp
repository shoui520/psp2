#include "SqliteDatabase.h"
#include "SqliteStatement.h"
#include "SqlitePreparedStatement.h"
#include "SqliteCredentialCrypto.h"
#include "EngineEnvironment.h"
#include "File.h"
#include "StringBase.h"
#include "../Data/Connection.h"

sqlite3 *SqliteDatabase::s_db = NULL;
IbisMutex *SqliteDatabase::s_mutex = NULL;
SqliteDatabase *SqliteDatabase::s_instance = NULL;
int SqliteDatabase::s_lastError = 0;

__attribute__((noinline)) void SqliteDatabase::Close()
{
	if (s_db) {
		if (email_sqlite3_close(s_db) != 0) {
			sqlite3_stmt *stmt = email_sqlite3_next_stmt(s_db, NULL);
			while (stmt) {
				sqlite3_stmt *next = email_sqlite3_next_stmt(s_db, stmt);
				email_sqlite3_finalize(stmt);
				stmt = next;
			}
			email_sqlite3_close(s_db);
		}
		s_db = NULL;
	}
	if (s_mutex) {
		delete s_mutex;
		s_mutex = NULL;
	}
}

__attribute__((noinline)) SqliteDatabase::SqliteDatabase(sqlite3 *db)
{
	if (!s_db)
		s_db = db;
	if (!s_mutex)
		s_mutex = new IbisMutex("SceEmailEngineDB");
	m_transactionDepth = 0;
	m_lockCount = 0;
	m_lastError = 0;
}

void SqliteDatabase::Flush()
{
}

SqliteDatabase::~SqliteDatabase()
{
}

int SqliteDatabase::ConvertError(int sqliteError)
{
	switch (sqliteError) {
	case 1: return static_cast<int>(0x80106A60u);
	case 2: return static_cast<int>(0x80106A61u);
	case 3: return static_cast<int>(0x80106A62u);
	case 4: return static_cast<int>(0x80106A63u);
	case 5: return static_cast<int>(0x80106A64u);
	case 6: return static_cast<int>(0x80106A65u);
	case 7: return static_cast<int>(0x80106A66u);
	case 8: return static_cast<int>(0x80106A67u);
	case 9: return static_cast<int>(0x80106A68u);
	case 10: return static_cast<int>(0x80106A69u);
	case 11: return static_cast<int>(0x80106A6Au);
	case 12: return static_cast<int>(0x80106A6Bu);
	case 13: return static_cast<int>(0x80106A6Cu);
	case 14: return static_cast<int>(0x80106A6Du);
	case 15: return static_cast<int>(0x80106A6Eu);
	case 16: return static_cast<int>(0x80106A6Fu);
	case 17: return static_cast<int>(0x80106A70u);
	case 18: return static_cast<int>(0x80106A71u);
	case 19: return static_cast<int>(0x80106A72u);
	case 20: return static_cast<int>(0x80106A73u);
	case 21: return static_cast<int>(0x80106A74u);
	case 22: return static_cast<int>(0x80106A75u);
	case 23: return static_cast<int>(0x80106A76u);
	case 24: return static_cast<int>(0x80106A77u);
	case 25: return static_cast<int>(0x80106A78u);
	case 26: return static_cast<int>(0x80106A79u);
	default: return 0;
	}
}

bool SqliteDatabase::BeginTransaction()
{
	if (!s_db) {
		m_lastError = static_cast<int>(0x80106A01u);
		return false;
	}
	if (!s_mutex) {
		m_lastError = static_cast<int>(0x80106A04u);
		return false;
	}
	s_mutex->Lock();
	++m_transactionDepth;

	bool ok = false;
	if (!s_db) {
		m_lastError = static_cast<int>(0x80106A01u);
	} else if (!s_mutex) {
		m_lastError = static_cast<int>(0x80106A04u);
	} else {
		char *errmsg = NULL;
		int rc = email_sqlite3_exec(s_db, "BEGIN EXCLUSIVE", NULL, NULL, &errmsg);
		m_lastError = ConvertError(rc);
		if (m_lastError != 0) {
			if (errmsg) {
				email_sqlite3_free(errmsg);
				errmsg = NULL;
			}
		} else {
			ok = true;
		}
	}

	if (!ok) {
		--m_transactionDepth;
		s_mutex->Unlock();
	}
	return ok;
}

bool SqliteDatabase::CommitTransaction()
{
	if (!s_db) {
		m_lastError = static_cast<int>(0x80106A01u);
		return false;
	}
	if (!s_mutex) {
		m_lastError = static_cast<int>(0x80106A04u);
		return false;
	}

	char *errmsg = NULL;
	int rc = email_sqlite3_exec(s_db, "COMMIT", NULL, NULL, &errmsg);
	m_lastError = ConvertError(rc);
	if (m_lastError != 0) {
		if (errmsg)
			email_sqlite3_free(errmsg);
		return false;
	}
	--m_transactionDepth;
	s_mutex->Unlock();
	return true;
}

bool SqliteDatabase::RollbackTransaction()
{
	if (!s_db) {
		m_lastError = static_cast<int>(0x80106A01u);
		return false;
	}
	if (!s_mutex) {
		m_lastError = static_cast<int>(0x80106A04u);
		return false;
	}

	char *errmsg = NULL;
	--m_transactionDepth;
	int rc = email_sqlite3_exec(s_db, "ROLLBACK", NULL, NULL, &errmsg);
	m_lastError = ConvertError(rc);
	if (m_lastError != 0) {
		if (errmsg) {
			email_sqlite3_free(errmsg);
			errmsg = NULL;
		}
		s_mutex->Unlock();
		return false;
	}
	s_mutex->Unlock();
	return true;
}

void SqliteDatabase::Lock()
{
	s_mutex->Lock();
	++m_lockCount;
}

void SqliteDatabase::Unlock()
{
	--m_lockCount;
	s_mutex->Unlock();
}

SqliteStatement *SqliteDatabase::CreateStatement()
{
	if (!s_db) {
		m_lastError = static_cast<int>(0x80106A01u);
		return NULL;
	}
	if (!s_mutex) {
		m_lastError = static_cast<int>(0x80106A04u);
		return NULL;
	}
	return new SqliteStatement(s_db);
}

int SqliteDatabase::PrepareStatement(SqlitePreparedStatement **outStmt, const char *sql)
{
	sqlite3_stmt *stmt = NULL;
	if (!s_db) {
		m_lastError = static_cast<int>(0x80106A01u);
		return m_lastError;
	}
	if (!s_mutex) {
		m_lastError = static_cast<int>(0x80106A04u);
		return m_lastError;
	}

	int rc = email_sqlite3_prepare_v2(s_db, sql, -1, &stmt, NULL);
	if (rc != 0) {
		m_lastError = ConvertError(rc);
		return m_lastError;
	}

	SqlitePreparedStatement *prepared = new SqlitePreparedStatement(
		this, stmt, static_cast<int>(email_sqlite3_last_insert_rowid(s_db)));
	if (*outStmt)
		delete *outStmt;
	*outStmt = prepared;
	if (!prepared) {
		m_lastError = static_cast<int>(0x80106A04u);
		return m_lastError;
	}
	return 0;
}

SqliteDatabaseRef::SqliteDatabaseRef()
{
	m_db = SqliteDatabase::GetInstance();
}

SqliteDatabaseRef::~SqliteDatabaseRef()
{
}

SqliteDatabase *SqliteDatabaseRef::operator->()
{
	return m_db;
}

SqliteDatabase *SqliteDatabaseRef::Get()
{
	return m_db;
}

int SqliteDatabase::Initialize()
{
	if (s_instance)
		return 0;

	StringBase *path = new StringBase(g_env.m_workDir);
	path->Append("message/mail.db");

	IbisFile *file = new IbisFile(path->GetString(), false);
	IbisFile *parent = file->GetParentFile();
	if (parent->GetPathString()->GetString() && !parent->Exists() && !parent->Mkdirs()) {
		int err = parent->GetLastError();
		s_lastError = err;
		if (parent)
			delete parent;
		if (file)
			delete file;
		if (path)
			delete path;
		return err;
	}

	sqlite3 *db = NULL;
	int rc = email_sqlite3_open_v2(path->GetString(), &db,
				       SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | 0x10000000, NULL);
	if (rc != 0) {
		int err = ConvertError(rc);
		s_lastError = err;
		if (parent)
			delete parent;
		if (file)
			delete file;
		if (path)
			delete path;
		return err;
	}

	char *errmsg = NULL;
	rc = email_sqlite3_exec(db,
				"pragma encoding = utf8; pragma auto_vacuum = 1; pragma journal_mode = MEMORY;",
				NULL, NULL, &errmsg);
	if (rc != 0) {
		s_lastError = ConvertError(rc);
		email_sqlite3_close(db);
		int err = s_lastError;
		if (parent)
			delete parent;
		if (file)
			delete file;
		if (path)
			delete path;
		return err;
	}

	rc = email_sqlite3_busy_timeout(db, g_env.m_socketTimeout);
	if (rc != 0) {
		s_lastError = ConvertError(rc);
		email_sqlite3_close(db);
		int err = s_lastError;
		if (parent)
			delete parent;
		if (file)
			delete file;
		if (path)
			delete path;
		return err;
	}

	int err = SqliteCredentialCrypto::GetInstance()->RegisterFunctions(db);
	if (err < 0) {
		email_sqlite3_close(db);
		if (parent)
			delete parent;
		if (file)
			delete file;
		if (path)
			delete path;
		return err;
	}

	s_instance = new SqliteDatabase(db);
	s_lastError = 0;
	if (parent)
		delete parent;
	if (file)
		delete file;
	if (path)
		delete path;
	return 0;
}

void SqliteDatabase::Finalize()
{
	if (s_instance) {
		Close();
		if (s_instance) {
			delete s_instance;
			s_instance = NULL;
		}
	}
}

__attribute__((noinline)) SqliteDatabase *SqliteDatabase::GetInstance()
{
	return s_instance;
}
