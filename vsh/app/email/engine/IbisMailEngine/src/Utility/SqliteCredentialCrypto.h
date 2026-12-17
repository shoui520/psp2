#pragma once

#include <sqlite3.h>

class SqliteCredentialCrypto {
public:
	virtual ~SqliteCredentialCrypto();

	static SqliteCredentialCrypto *GetInstance();

	int RegisterFunctions(sqlite3 *db);

private:
	SqliteCredentialCrypto();

	static void EncryptCredential(sqlite3_context *ctx, int argc, sqlite3_value **argv);
	static void DecryptCredential(sqlite3_context *ctx, int argc, sqlite3_value **argv);

	bool m_initialized;
};
