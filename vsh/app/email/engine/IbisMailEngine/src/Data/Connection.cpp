#include "Connection.h"

int email_sqlite3_open_v2(const char *path, sqlite3 **db, int flags, const char *vfs)
{
	return sqlite3_open_v2(path, db, flags, vfs);
}

int email_sqlite3_close(sqlite3 *db)
{
	return sqlite3_close(db);
}

sqlite3_stmt *email_sqlite3_next_stmt(sqlite3 *db, sqlite3_stmt *stmt)
{
	return sqlite3_next_stmt(db, stmt);
}

int email_sqlite3_finalize(sqlite3_stmt *stmt)
{
	return sqlite3_finalize(stmt);
}

int email_sqlite3_exec(sqlite3 *db, const char *sql, sqlite3_callback callback, void *arg, char **error)
{
	return sqlite3_exec(db, sql, callback, arg, error);
}

void email_sqlite3_free(void *memory)
{
	sqlite3_free(memory);
}

int email_sqlite3_prepare_v2(sqlite3 *db, const char *sql, int length, sqlite3_stmt **stmt, const char **tail)
{
	return sqlite3_prepare_v2(db, sql, length, stmt, tail);
}

sqlite3_int64 email_sqlite3_last_insert_rowid(sqlite3 *db)
{
	return sqlite3_last_insert_rowid(db);
}

int email_sqlite3_changes(sqlite3 *db)
{
	return sqlite3_changes(db);
}

int email_sqlite3_config(int option, int size, int count)
{
	return sqlite3_config(option, size, count);
}

int email_sqlite3_bind_parameter_index(sqlite3_stmt *stmt, const char *name)
{
	return sqlite3_bind_parameter_index(stmt, name);
}

int email_sqlite3_bind_int(sqlite3_stmt *stmt, int index, int value)
{
	return sqlite3_bind_int(stmt, index, value);
}

int email_sqlite3_bind_text(sqlite3_stmt *stmt, int index, const char *text, int length, int copy)
{
	if (!copy)
		return sqlite3_bind_text(stmt, index, text, length, SQLITE_STATIC);
	else
		return sqlite3_bind_text(stmt, index, text, length, SQLITE_TRANSIENT);
}

int email_sqlite3_step(sqlite3_stmt *stmt)
{
	return sqlite3_step(stmt);
}

int email_sqlite3_column_int(sqlite3_stmt *stmt, int column)
{
	return sqlite3_column_int(stmt, column);
}

const unsigned char *email_sqlite3_column_text(sqlite3_stmt *stmt, int column)
{
	return sqlite3_column_text(stmt, column);
}

int email_sqlite3_busy_timeout(sqlite3 *db, int milliseconds)
{
	return sqlite3_busy_timeout(db, milliseconds);
}

int email_sqlite3_create_function(sqlite3 *db, const char *name, int argc, int encoding, void *arg, EmailSqlFunction function, EmailSqlFunction step, EmailSqlFinal finalizer)
{
	return sqlite3_create_function(db, name, argc, encoding, arg, function, step, finalizer);
}

const unsigned char *email_sqlite3_value_text(sqlite3_value *value)
{
	return sqlite3_value_text(value);
}

const void *email_sqlite3_value_blob(sqlite3_value *value)
{
	return sqlite3_value_blob(value);
}

void email_sqlite3_result_error(sqlite3_context *context, const char *message, int length)
{
	sqlite3_result_error(context, message, length);
}

void email_sqlite3_result_error_code(sqlite3_context *context, int code)
{
	sqlite3_result_error_code(context, code);
}

void email_sqlite3_result_text(sqlite3_context *context, const char *text, int length, int copy)
{
	if (!copy)
		sqlite3_result_text(context, text, length, SQLITE_STATIC);
	else
		sqlite3_result_text(context, text, length, SQLITE_TRANSIENT);
}

void email_sqlite3_result_blob(sqlite3_context *context, const void *blob, int length, int copy)
{
	if (!copy)
		sqlite3_result_blob(context, blob, length, SQLITE_STATIC);
	else
		sqlite3_result_blob(context, blob, length, SQLITE_TRANSIENT);
}
