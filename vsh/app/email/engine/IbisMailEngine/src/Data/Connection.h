#pragma once

#include <sqlite3.h>

typedef void (*EmailSqlFunction)(sqlite3_context *, int, sqlite3_value **);
typedef void (*EmailSqlFinal)(sqlite3_context *);

extern "C" {
int email_sqlite3_open_v2(const char *path, sqlite3 **db, int flags, const char *vfs);
int email_sqlite3_close(sqlite3 *db);
sqlite3_stmt *email_sqlite3_next_stmt(sqlite3 *db, sqlite3_stmt *stmt);
int email_sqlite3_finalize(sqlite3_stmt *stmt);
int email_sqlite3_exec(sqlite3 *db, const char *sql, sqlite3_callback callback, void *arg, char **error);
void email_sqlite3_free(void *memory);
int email_sqlite3_prepare_v2(sqlite3 *db, const char *sql, int length, sqlite3_stmt **stmt, const char **tail);
sqlite3_int64 email_sqlite3_last_insert_rowid(sqlite3 *db);
int email_sqlite3_changes(sqlite3 *db);
int email_sqlite3_config(int option, int size, int count);
int email_sqlite3_bind_parameter_index(sqlite3_stmt *stmt, const char *name);
int email_sqlite3_bind_int(sqlite3_stmt *stmt, int index, int value);
int email_sqlite3_bind_text(sqlite3_stmt *stmt, int index, const char *text, int length, int copy);
int email_sqlite3_step(sqlite3_stmt *stmt);
int email_sqlite3_column_int(sqlite3_stmt *stmt, int column);
const unsigned char *email_sqlite3_column_text(sqlite3_stmt *stmt, int column);
int email_sqlite3_busy_timeout(sqlite3 *db, int milliseconds);
int email_sqlite3_create_function(sqlite3 *db, const char *name, int argc, int encoding, void *arg, EmailSqlFunction function, EmailSqlFunction step, EmailSqlFinal finalizer);
const unsigned char *email_sqlite3_value_text(sqlite3_value *value);
const void *email_sqlite3_value_blob(sqlite3_value *value);
void email_sqlite3_result_error(sqlite3_context *context, const char *message, int length);
void email_sqlite3_result_error_code(sqlite3_context *context, int code);
void email_sqlite3_result_text(sqlite3_context *context, const char *text, int length, int copy);
void email_sqlite3_result_blob(sqlite3_context *context, const void *blob, int length, int copy);
}
