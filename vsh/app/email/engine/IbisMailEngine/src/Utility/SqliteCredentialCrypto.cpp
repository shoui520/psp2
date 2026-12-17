#include "SqliteCredentialCrypto.h"
#include "SqliteCrypto.h"
#include "SqliteDatabase.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Data/Connection.h"

SqliteCredentialCrypto::SqliteCredentialCrypto()
	: m_initialized(false)
{
}

SqliteCredentialCrypto::~SqliteCredentialCrypto()
{
}

SqliteCredentialCrypto *SqliteCredentialCrypto::GetInstance()
{
	static SqliteCredentialCrypto s_instance;
	return &s_instance;
}

int SqliteCredentialCrypto::RegisterFunctions(sqlite3 *db)
{
	if (m_initialized)
		return 0;

	int err = email_sqlite3_create_function(db, "encrypt_credential", 2, SQLITE_UTF8,
						NULL, EncryptCredential, NULL, NULL);
	if (err != 0)
		err = SqliteDatabase::ConvertError(err);
	if (err < 0)
		return err;

	err = email_sqlite3_create_function(db, "decrypt_credential", 2, SQLITE_UTF8,
					    NULL, DecryptCredential, NULL, NULL);
	if (err != 0)
		err = SqliteDatabase::ConvertError(err);
	return err;
}

void SqliteCredentialCrypto::EncryptCredential(sqlite3_context *ctx, int, sqlite3_value **argv)
{
	SceAesContext aesCtx;
	email_memset(&aesCtx, 0, sizeof(aesCtx));

	const char *plain = reinterpret_cast<const char *>(email_sqlite3_value_text(argv[0]));
	const char *salt = reinterpret_cast<const char *>(email_sqlite3_value_text(argv[1]));

	char keyIn[16];
	char keyOut[16];
	char plainBuf[256];
	char cipherBuf[256];
	email_memset(keyIn, 0, sizeof(keyIn));
	email_memset(keyOut, 0, sizeof(keyOut));
	email_memset(plainBuf, 0, sizeof(plainBuf));
	email_memset(cipherBuf, 0, sizeof(cipherBuf));

	if (email_strlen(salt) < 16)
		email_memcpy(keyIn, salt, email_strlen(salt));
	else
		email_memcpy(keyIn, salt, 16);

	SqliteCrypto *crypto = SqliteCrypto::GetInstance();
	int err = crypto->Encrypt(crypto->GetMasterContext(), 16, keyIn, 16, keyOut);
	if (err < 0) {
		email_sqlite3_result_error(ctx, "key generation failed", -1);
		email_sqlite3_result_error_code(ctx, err);
		return;
	}

	if (email_strlen(plain) > 256) {
		email_sqlite3_result_error(ctx, "illegal argument", -1);
		email_sqlite3_result_error_code(ctx, static_cast<int>(0x80106A03u));
		return;
	}

	email_memcpy(plainBuf, plain, email_strlen(plain));
	err = SqliteCrypto::GetInstance()->ScheduleKey(&aesCtx, keyOut);
	if (err < 0) {
		email_sqlite3_result_error(ctx, "schedule key failed", -1);
		email_sqlite3_result_error_code(ctx, err);
		return;
	}

	err = SqliteCrypto::GetInstance()->Encrypt(&aesCtx, 256, plainBuf, 256, cipherBuf);
	if (err < 0) {
		email_sqlite3_result_error(ctx, "encryption failed", -1);
		email_sqlite3_result_error_code(ctx, err);
		return;
	}

	email_sqlite3_result_blob(ctx, cipherBuf, 256, -1);
}

void SqliteCredentialCrypto::DecryptCredential(sqlite3_context *ctx, int, sqlite3_value **argv)
{
	SceAesContext aesCtx;
	email_memset(&aesCtx, 0, sizeof(aesCtx));

	const void *cipher = email_sqlite3_value_blob(argv[0]);
	const char *salt = reinterpret_cast<const char *>(email_sqlite3_value_text(argv[1]));

	char keyIn[16];
	char keyOut[16];
	char cipherBuf[256];
	char plainBuf[256];
	email_memset(keyIn, 0, sizeof(keyIn));
	email_memset(keyOut, 0, sizeof(keyOut));
	email_memset(cipherBuf, 0, sizeof(cipherBuf));
	email_memset(plainBuf, 0, sizeof(plainBuf));

	if (email_strlen(salt) < 16)
		email_memcpy(keyIn, salt, email_strlen(salt));
	else
		email_memcpy(keyIn, salt, 16);

	SqliteCrypto *crypto = SqliteCrypto::GetInstance();
	int err = crypto->Encrypt(crypto->GetMasterContext(), 16, keyIn, 16, keyOut);
	if (err < 0) {
		email_sqlite3_result_error(ctx, "key encryption failed", -1);
		email_sqlite3_result_error_code(ctx, err);
		return;
	}

	err = SqliteCrypto::GetInstance()->ScheduleKey(&aesCtx, keyOut);
	if (err < 0) {
		email_sqlite3_result_error(ctx, "schedule key failed", -1);
		email_sqlite3_result_error_code(ctx, err);
		return;
	}

	email_memcpy(cipherBuf, cipher, 256);
	err = SqliteCrypto::GetInstance()->Decrypt(&aesCtx, 256, cipherBuf, 256, plainBuf);
	if (err < 0) {
		email_sqlite3_result_error(ctx, "decryption failed", -1);
		email_sqlite3_result_error_code(ctx, err);
		return;
	}

	email_sqlite3_result_text(ctx, plainBuf, -1, -1);
}
