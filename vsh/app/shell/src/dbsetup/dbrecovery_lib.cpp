/*
 * dbrecovery_lib.cpp: the database check library's recovery markers and integrity check
 * (0x813603D8..0x81360887). The memory card's state and tbl_config are id_dat_manager.cpp's.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <kernel/iofilemgr.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include <sqlite3.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include "../../db_check.h"
#include "dbsetup_internal.h"

#define DBRECOVERY_ERR_INVALID_ARG	-2146411007	/* 0x80105E01 */
#define DBRECOVERY_ERR_PATH_TOO_LONG	-2146411006	/* 0x80105E02 */
#define DBRECOVERY_ERR_BAD_ERRFILE	-2146411002	/* 0x80105E06 */
/* sqlite3_open's results that mean the file cannot be read (names ours) */
#define DBRECOVERY_ERR_SQLITE_IO	-2146411024	/* 0x80105DF0 */

#define DBRECOVERY_ERRFILE_PATH		"ur0:shell/db/dbr.db-err"
#define DBRECOVERY_ERRFILE_MAGIC_MASK	0xFFFF0000U
#define DBRECOVERY_ERRFILE_MAGIC	0xCAFE0000U
#define DBRECOVERY_FLAG_RESET		0xCAFE0100U
#define DBRECOVERY_FLAG_CORRUPT		0xCAFE0200U

#define DBRECOVERY_CORRUPT_MAGIC	0xFEE10001U
#define DBRECOVERY_RESET_MAGIC		0xFEE10002U

/* 0x815C64B8: static mutex constructed at startup (0x81360854) */
static paf::thread::Mutex s_dbRecoveryIntegrityMutex("SceDbRecoveryCheckIntegrity", 0);


/* the check that runs: who is told how far it is, every so many of SQLite's steps */
#define DB_CHECK_PROGRESS_INTERVAL	100
#define DB_CHECK_PROGRESS_MAGIC		0xCAFEBABE
static const SceUInt32 s_dbCheckProgressMagic = DB_CHECK_PROGRESS_MAGIC;
static int s_dbCheckProgressInterval = DB_CHECK_PROGRESS_INTERVAL;
static DbCheckProgress *s_dbCheckProgress;

static int dbCheckOnIntegrityRow(void *arg, int columns, char **values, char **names);
static int dbCheckOnProgress(void *arg);

/* 0x813603D8 */
int DbCheckNeedsRecovery(int *needsRecovery)
{
	if (needsRecovery == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;

	*needsRecovery = 0;
	if (dbRecoveryCheckIntegrity() != 0) {
		*needsRecovery = 1;
		return 0;
	}

	unsigned int errorFlags = 0;
	int err = dbRecoveryReadErrorFile(&errorFlags);
	if (err == 0 && errorFlags != 0) {
		*needsRecovery = 1;
		return 0;
	}
	return err;
}

/* 0x81360432 */
int DbCheckGetMemoryCardStatus(void)
{
	return dbRecoveryClassifyMemoryCardState();
}

/* 0x8136043C */
DBRECOVERY_LOCAL int dbRecoveryReadErrorFile(unsigned int *outFlags)
{
	*outFlags = 0;
	if (!paf::LocalFile::Exists(DBRECOVERY_ERRFILE_PATH))
		return 0;

	paf::LocalFile file;
	paf::LocalFile::OpenArg openArg;
	unsigned int storedFlags = 0;

	openArg.file_type = paf::File::Type_Local;
	openArg.filename = DBRECOVERY_ERRFILE_PATH;
	openArg.flag = SCE_O_RDONLY;
	int err = file.Open(&openArg);
	if (err != 0)
		return err;

	int32_t bytesRead = file.Read(&storedFlags, sizeof(storedFlags));
	file.Close();
	if (bytesRead >= (int32_t)sizeof(storedFlags) &&
	    (storedFlags & DBRECOVERY_ERRFILE_MAGIC_MASK) == DBRECOVERY_ERRFILE_MAGIC) {
		*outFlags = storedFlags;
		return 0;
	}

	paf::LocalFile::RemoveFile(DBRECOVERY_ERRFILE_PATH);
	return DBRECOVERY_ERR_BAD_ERRFILE;
}

/* the error file is done with (the recovery plugin's, 0x81004CB6 there) */
DBRECOVERY_LOCAL int dbRecoveryRemoveErrorFile(void)
{
	return paf::LocalFile::RemoveFile(DBRECOVERY_ERRFILE_PATH);
}

/* what sqlite3_open or the check's statement failed with, as a database's state */
static void dbCheckClassifySqliteError(int err, int *outState)
{
	if (outState == NULL)
		return;
	if ((err & 0xFF) == SQLITE_IOERR) {
		*outState = DB_CHECK_STATE_CORRUPT;
		return;
	}
	switch (err) {
	case SQLITE_OK:
		*outState = DB_CHECK_STATE_OK;
		break;
	case SQLITE_CORRUPT:
	case SQLITE_CANTOPEN:
	case SQLITE_EMPTY:
	case SQLITE_FORMAT:
	case SQLITE_NOTADB:
		*outState = DB_CHECK_STATE_CORRUPT;
		break;
	case DBRECOVERY_ERR_SQLITE_IO:
	case DBRECOVERY_ERR_SQLITE_IO + 1:
		*outState = DB_CHECK_STATE_CORRUPT;
		break;
	default:
		*outState = DB_CHECK_STATE_UNKNOWN;
		break;
	}
}

/* has SQLite check the database, one check at a time in the process */
static void dbCheckRunIntegrityCheck(const char *path, int *outState, DbCheckProgress *progress)
{
	sqlite3 *db;
	bool ok = false;
	char *message = NULL;

	s_dbRecoveryIntegrityMutex.Lock();
	*outState = DB_CHECK_STATE_UNKNOWN;

	int err = sqlite3_open(path, &db);

	if (err != 0) {
		dbCheckClassifySqliteError(err, outState);
		s_dbRecoveryIntegrityMutex.Unlock();
		return;
	}

	sqlite3 *opened = db;

	if (progress != NULL && progress->callback != NULL) {
		s_dbCheckProgress = progress;
		progress->steps = 0;
		s_dbCheckProgressInterval = progress->interval != 0 ? progress->interval
								   : DB_CHECK_PROGRESS_INTERVAL;
		sqlite3_progress_handler(db, s_dbCheckProgressInterval, dbCheckOnProgress,
					 (void *)&s_dbCheckProgressMagic);
	}
	err = sqlite3_exec(db, "PRAGMA integrity_check(1)", dbCheckOnIntegrityRow, &ok, &message);
	if (ok == true && err == 0)
		*outState = DB_CHECK_STATE_OK;
	else if (!ok)
		*outState = DB_CHECK_STATE_CORRUPT;
	else
		dbCheckClassifySqliteError(err, outState);
	if (err != 0)
		sqlite3_free(message);
	if (opened != NULL)
		sqlite3_close(opened);
	s_dbRecoveryIntegrityMutex.Unlock();
}

/* checks the database at the path: its state, DB_CHECK_STATE_UNKNOWN when it was not checked */
int DbCheckIntegrityByPath(const char *path, int *outState, DbCheckProgress *progress)
{
	if (outState == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	*outState = DB_CHECK_STATE_UNKNOWN;
	if (path == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	if (sce_paf_strlen(path) > 0x80U)
		return DBRECOVERY_ERR_PATH_TOO_LONG;
	if (progress != NULL) {
		progress->steps = -1;
		progress->total = -1;
	}

	paf::LocalFileStat stat;
	int err = paf::LocalFile::Getstat(path, &stat);

	if (err != 0)
		return err;
	dbCheckRunIntegrityCheck(path, outState, progress);
	return 0;
}

/* whether the database at the path is marked, and as what: damaged, or to be reset */
int DbCheckGetCorruptByPath(const char *path, int *outMarked, int *outCorrupt, int *outReset)
{
	paf::LocalFileStat stat;

	if (path == NULL || outMarked == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	*outMarked = 0;
	if (outCorrupt != NULL)
		*outCorrupt = 0;
	if (outReset != NULL)
		*outReset = 0;
	if (sce_paf_strlen(path) > 0x80U)
		return DBRECOVERY_ERR_PATH_TOO_LONG;

	char markerPath[138];
	sce_paf_memset(markerPath, 0, sizeof(markerPath));
	sce_paf_strncpy(markerPath, path, sizeof(markerPath) - 1);
	size_t curLen = sce_paf_strlen(markerPath);
	sce_paf_strncat(markerPath, "-corrupt", (sizeof(markerPath) - 1) - curLen);

	if (!paf::LocalFile::Exists(markerPath))
		return 0;
	*outMarked = 1;
	if (outCorrupt == NULL && outReset == NULL)
		return 0;

	paf::LocalFile file;
	paf::LocalFile::OpenArg openArg;
	openArg.file_type = paf::File::Type_Local;
	openArg.filename = markerPath;
	openArg.flag = SCE_O_RDONLY;
	unsigned int magic = 0;
	int err = file.Open(&openArg);
	if (err != 0)
		return err;

	int32_t bytesRead = file.Read(&magic, sizeof(magic));
	if (bytesRead < 0) {
		file.Close();
		return bytesRead;
	}
	file.Close();
	if (magic == DBRECOVERY_CORRUPT_MAGIC) {
		if (outCorrupt != NULL)
			*outCorrupt = 1;
	} else if (magic == DBRECOVERY_RESET_MAGIC && outReset != NULL) {
		*outReset = 1;
	}
	return 0;
}

/* the database at the path is marked no longer */
int DbCheckRemoveCorruptByPath(const char *path)
{
	paf::LocalFileStat stat;

	if (path == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	if (sce_paf_strlen(path) > 0x80U)
		return DBRECOVERY_ERR_PATH_TOO_LONG;

	char markerPath[138];
	sce_paf_memset(markerPath, 0, sizeof(markerPath));
	sce_paf_strncpy(markerPath, path, sizeof(markerPath) - 1);
	size_t curLen = sce_paf_strlen(markerPath);
	sce_paf_strncat(markerPath, "-corrupt", (sizeof(markerPath) - 1) - curLen);

	if (paf::LocalFile::Exists(markerPath))
		return paf::LocalFile::RemoveFile(markerPath);
	return 0;
}

/* a row of the check's result: the database is sound when it is the one row "ok" */
static int dbCheckOnIntegrityRow(void *arg, int columns, char **values, char **names)
{
	char *outOk = (char *)arg;

	*outOk = false;
	if (names[0] != NULL && values[0] != NULL &&
	    sce_paf_strcmp("integrity_check", names[0]) == 0 &&
	    sce_paf_strcmp("ok", values[0]) == 0)
		*outOk = true;
	return 0;
}

/* SQLite went on by the interval: the caller is told, and stops the check with nonzero */
static int dbCheckOnProgress(void *arg)
{
	if (*(const SceUInt32 *)arg != DB_CHECK_PROGRESS_MAGIC)
		return 0;

	DbCheckProgress *progress = s_dbCheckProgress;
	int (*callback)(void *) = progress->callback;

	progress->steps += s_dbCheckProgressInterval;
	if (callback != NULL)
		return callback(progress->arg);
	return 0;
}

/* 0x813604FE */
static int dbRecoverySetErrorFlags(unsigned int flags)
{
	unsigned int currentFlags = 0;
	paf::LocalFile file;
	paf::LocalFile::OpenArg openArg;
	openArg.file_type = paf::File::Type_Local;
	openArg.filename = DBRECOVERY_ERRFILE_PATH;
	openArg.flag = SCE_O_RDWR | SCE_O_CREAT;
	openArg.mode = 262;

	int err = file.Open(&openArg);
	if (err != 0)
		return err;

	file.Read(&currentFlags, sizeof(currentFlags));
	currentFlags |= flags;
	file.Seek(0, SCE_SEEK_SET);
	int32_t written = file.Write(&currentFlags, sizeof(currentFlags));
	file.Close();
	return written;
}

/* 0x8136059A */
static int dbRecoveryWriteCorruptMarker(const char *dbPath, int writeMagic)
{
	paf::LocalFile file;
	if (dbPath == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	if (sce_paf_strlen(dbPath) > 0x80U)
		return DBRECOVERY_ERR_PATH_TOO_LONG;

	char markerPath[138];
	sce_paf_memset(markerPath, 0, sizeof(markerPath));
	sce_paf_strncpy(markerPath, dbPath, sizeof(markerPath) - 1);
	size_t curLen = sce_paf_strlen(markerPath);
	sce_paf_strncat(markerPath, "-corrupt", (sizeof(markerPath) - 1) - curLen);

	paf::LocalFile::OpenArg openArg;
	openArg.file_type = paf::File::Type_Local;
	openArg.filename = markerPath;
	openArg.flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
	openArg.mode = 262;
	int err = file.Open(&openArg);
	if (err != 0)
		return err;

	if (writeMagic != 0) {
		unsigned int magic = DBRECOVERY_CORRUPT_MAGIC;
		int32_t written = file.Write(&magic, sizeof(magic));
		if (written < 0)
			return written;
	}

	file.Close();
	return 0;
}

/* 0x81360682 */
static int dbRecoveryWriteResetMarker(const char *dbPath)
{
	paf::LocalFile file;
	if (dbPath == NULL)
		return DBRECOVERY_ERR_INVALID_ARG;
	if (sce_paf_strlen(dbPath) > 0x80U)
		return DBRECOVERY_ERR_PATH_TOO_LONG;

	char markerPath[138];
	sce_paf_memset(markerPath, 0, sizeof(markerPath));
	sce_paf_strncpy(markerPath, dbPath, sizeof(markerPath) - 1);
	size_t curLen = sce_paf_strlen(markerPath);
	sce_paf_strncat(markerPath, "-corrupt", (sizeof(markerPath) - 1) - curLen);

	paf::LocalFile::OpenArg openArg;
	openArg.file_type = paf::File::Type_Local;
	openArg.filename = markerPath;
	openArg.flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
	openArg.mode = 262;
	int err = file.Open(&openArg);
	if (err != 0)
		return err;

	unsigned int magic = DBRECOVERY_RESET_MAGIC;
	int32_t written = file.Write(&magic, sizeof(magic));
	if (written < 0)
		return written;

	file.Close();
	return 0;
}

/* 0x81360766 */
int DbCheckReset(int id)
{
	char dbPath[132];
	sce_paf_memset(dbPath, 0, 0x81U);
	int err = dbSetupResolvePath(id, dbPath, 0x81U);
	if (err != 0)
		return err;

	err = dbRecoveryWriteResetMarker(dbPath);
	if (err >= 0) {
		dbRecoverySetErrorFlags(DBRECOVERY_FLAG_RESET);
		return 0;
	}
	return err;
}

/* 0x813607BE */
int DbCheckSetCorruptByPath(const char *path, int writeMagic)
{
	int err = dbRecoveryWriteCorruptMarker(path, writeMagic);
	if (err >= 0) {
		dbRecoverySetErrorFlags(DBRECOVERY_FLAG_CORRUPT);
		return 0;
	}
	return err;
}

/* 0x813607DA */
int DbCheckSetCorrupt(int id, int corrupt)
{
	char dbPath[132];
	sce_paf_memset(dbPath, 0, 0x81U);
	int err = dbSetupResolvePath(id, dbPath, 0x81U);
	if (err != 0)
		return err;

	err = dbRecoveryWriteCorruptMarker(dbPath, corrupt);
	if (err >= 0) {
		dbRecoverySetErrorFlags(DBRECOVERY_FLAG_CORRUPT);
		return 0;
	}
	return err;
}

/* 0x81360836 */
int DbCheckClearCorruptByPath(const char *path)
{
	int err = dbRecoveryWriteCorruptMarker(path, 0);
	if (err >= 0) {
		dbRecoverySetErrorFlags(DBRECOVERY_FLAG_CORRUPT);
		return 0;
	}
	return err;
}
