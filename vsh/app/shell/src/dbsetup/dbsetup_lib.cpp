/*
 * dbsetup_lib.cpp: content database setup and schema validation library
 * (SceDbsl_, 0x8135F470..0x81360149).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <kernel/threadmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/appmgr.h>
#include <framework.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <buffer/buffer.h>
#include <datetime/datetime.h>
#include <sqlite3.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include "../../db_check.h"
#include "dbsetup_internal.h"


/* paf::File results the copy tells apart in its trace */
#define SCE_PAF_ERROR_FILE_NO_DEVICE	-2135994332	/* 0x80AF5024 */
#define SCE_PAF_ERROR_FILE_NO_ACCESS	-2135994331	/* 0x80AF5025 */

#define DBSL_COPY_BUFFER_SIZE		0x4000U
#define DBSL_BUSY_TIMEOUT_MSEC		20000
#define DBSL_PATH_SIZE			0x81U
#define DBSL_CORRUPT_PATH_SIZE		138

/* an error's trace: where it happened, then what; both are the dummy print in this build */
#define DBSL_ERROR_PRINT()			\
	do {					\
		sce_paf_printf_dummy();		\
		sce_paf_printf_dummy();		\
	} while (0)

/* 0x8135F470: read PRAGMA user_version from an SQLite database file */
static int dbSetupReadUserVersion(const char *dbPath, unsigned int *outVersion)
{
	const char *sql = "PRAGMA user_version";
	sqlite3 *db = NULL;
	char *errMsg = NULL;
	int rc = sqlite3_open_v2(dbPath, &db, SQLITE_OPEN_READWRITE, NULL);
	if (rc != SQLITE_OK) {
		DBSL_ERROR_PRINT();
	} else {
		sqlite3_busy_timeout(db, DBSL_BUSY_TIMEOUT_MSEC);
		rc = sqlite3_exec(db, sql, dbSetupUserVersionCallback, outVersion, &errMsg);
		if (rc != SQLITE_OK) {
			DBSL_ERROR_PRINT();
			sqlite3_free(errMsg);
		}
	}
	sqlite3_close(db);

	if (rc == SQLITE_BUSY) {
		rc = DBSL_ERR_DB_BUSY;
		DBSL_ERROR_PRINT();
	} else if (rc == SQLITE_CORRUPT || rc == SQLITE_CANTOPEN || rc == SQLITE_FORMAT ||
		   rc == SQLITE_NOTADB) {
		rc = DBSL_ERR_DB_CORRUPT;
		DBSL_ERROR_PRINT();
	} else if (rc != SQLITE_OK) {
		rc = DBSL_ERR_SQLITE_OTHER;
		DBSL_ERROR_PRINT();
	}
	return rc;
}

/* 0x8135F53E: copy initial template database into place via .tmp and seed tbl_config */
static int dbSetupCopyTemplateDb(const char *dstPath, const char *srcPath,
				 int dbId, int fileMode)
{
	paf::LocalFile srcFile;
	paf::LocalFile dstFile;
	paf::LocalFileStat statBuf;

	int err = paf::LocalFile::Getstat(srcPath, &statBuf);
	if (err != 0)
		return err;

	paf::common::SharedPtr<paf::MallocBuffer> copyBuf;

	copyBuf = paf::MallocBuffer::Allocate(DBSL_COPY_BUFFER_SIZE);
	if (copyBuf.get() == NULL) {
		sce_paf_printf_dummy();
		return SCE_ERROR_ERRNO_ENOMEM;
	}

	paf::LocalFile::OpenArg openArg;
	openArg.file_type = paf::File::Type_Local;
	openArg.filename = srcPath;
	openArg.flag = SCE_O_RDONLY;
	openArg.mode = statBuf.st_mode;
	err = srcFile.Open(&openArg);
	if (err != 0) {
		sce_paf_printf_dummy();
		return err;
	}

	paf::string tmpPath = paf::string(dstPath) + ".tmp";

	openArg.filename = tmpPath.c_str();
	openArg.flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
	openArg.mode = (uint32_t)fileMode;
	err = dstFile.Open(&openArg);
	if (err != 0) {
		sce_paf_printf_dummy();
		if (err == SCE_PAF_ERROR_FILE_NO_ACCESS)
			sce_paf_printf_dummy();
		else if (err == SCE_PAF_ERROR_FILE_NO_DEVICE)
			sce_paf_printf_dummy();
		return err;
	}

	while (!srcFile.IsEof()) {
		err = srcFile.Read(copyBuf->GetAddr(), copyBuf->GetSize());
		if (err < 0) {
			sce_paf_printf_dummy();
			srcFile.Close();
			dstFile.Close();
			return err;
		}
		err = dstFile.Write(copyBuf->GetAddr(), (size_t)err);
		if (err < 0) {
			sce_paf_printf_dummy();
			srcFile.Close();
			dstFile.Close();
			return err;
		}
	}

	srcFile.Close();
	dstFile.Close();
	paf::LocalFile::RenameFile(tmpPath.c_str(), dstPath);

	if (dbId == 1 || dbId == 2 || dbId == 3) {
		DBSL_ERROR_PRINT();

		int existingVal = 0;
		dbutil::Connection conn;

		int opened = conn.Open(paf::string(dstPath), SQLITE_OPEN_READWRITE);

		if (opened == 0) {
			conn.Begin(DBUTIL_TRANSACTION_DEFERRED);
			if (dbConfigGetInt(&conn, 0, &existingVal) == DBCONFIG_ERR_NOT_FOUND) {
				int initVal = -1;
				if (dbId == 2) {
					initVal = 1;
				} else if (dbId == 1 || dbId == 3) {
					paf::Framework *fw = paf::Framework::Instance();
					if (fw != NULL)
						initVal = (int)fw->GetLocale();
				}
				dbConfigSetInt(&conn, 0, initVal);
			}
			conn.Commit();
		}
	}

	return 0;
}

/* the name of the mark beside a damaged database */
static inline void dbSetupFormatCorruptPath(char *outBuf, SceSize outSize, const char *dbPath)
{
	sce_paf_memset(outBuf, 0, outSize);
	sce_paf_strncpy(outBuf, dbPath, outSize - 1);
	sce_paf_strncat(outBuf, "-corrupt", (outSize - 1) - sce_paf_strlen(outBuf));
}

/* what DbCheckOpen works on: a known database's descriptor, or the caller's paths */
static inline int dbSetupGetTarget(const DbCheckParam *param, char *dbPath, char *templatePath,
				   int *fileMode, int *dirMode, unsigned int *expectedVersion,
				   int *rebuildNotifyError, SceUInt64 *options)
{
	if (param->id != 0) {
		const DbSetupDescriptor *desc = dbSetupFindDescriptor(param->id);

		if (desc == NULL)
			return DBSL_ERR_INVALID_DB_ID;
		*fileMode = desc->fileMode;
		*dirMode = desc->dirMode;
		dbSetupResolvePath(param->id, dbPath, DBSL_PATH_SIZE);
		sce_paf_strncpy(templatePath, desc->templatePath, DBSL_PATH_SIZE);
		*expectedVersion = desc->expectedVersion;
		*rebuildNotifyError = desc->rebuildNotifyError;
	} else {
		if (param->path == NULL || param->initialPath == NULL) {
			sce_paf_printf_dummy();
			return DBSL_ERR_INVALID_PATH;
		}
		*fileMode = param->copyFlags;
		*dirMode = param->dirMode;
		sce_paf_strncpy(dbPath, param->path, DBSL_PATH_SIZE);
		sce_paf_strncpy(templatePath, param->initialPath, DBSL_PATH_SIZE);
		*expectedVersion = 0;
		*rebuildNotifyError = 0;
	}
	*options = param->option;
	return 0;
}

/* whether the database is there, unmarked and of the expected version */
static inline int dbSetupCheckVersion(const char *dbPath, unsigned int currentVersion,
				      unsigned int expectedVersion)
{
	if (!paf::LocalFile::Exists(dbPath))
		return SCE_ERROR_ERRNO_ENOENT;

	char corruptPath[DBSL_CORRUPT_PATH_SIZE];

	dbSetupFormatCorruptPath(corruptPath, sizeof(corruptPath), dbPath);
	if (paf::LocalFile::Exists(corruptPath)) {
		sce_paf_printf_dummy();
		return DBSL_ERR_DB_CORRUPT;
	}
	if (currentVersion < expectedVersion) {
		sce_paf_printf_dummy();
		return DBSL_ERR_VERSION_MISMATCH;
	}
	if (currentVersion != expectedVersion) {
		sce_paf_printf_dummy();
		return DBSL_ERR_VERSION_NEWER;
	}
	return 0;
}

/* SQLite's journal of a database that is removed goes with it */
static inline void dbSetupRemoveJournal(const char *dbPath)
{
	paf::string journalPath = paf::string(dbPath) + "-journal";

	paf::LocalFile::RemoveFile(journalPath.c_str());
}

/* a database made again is no longer marked as damaged */
static inline void dbSetupRemoveCorruptMark(const char *dbPath)
{
	char corruptPath[DBSL_CORRUPT_PATH_SIZE];

	dbSetupFormatCorruptPath(corruptPath, sizeof(corruptPath), dbPath);
	if (paf::LocalFile::Exists(corruptPath))
		paf::LocalFile::RemoveFile(corruptPath);
}

/* the folders a database lies in, made when they are not there */
static inline int dbSetupMakeFolders(const char *dbPath, int dirMode)
{
	if (sce_paf_strlen(dbPath) >= DBSL_PATH_SIZE - 1) {
		sce_paf_printf_dummy();
		return DBSL_ERR_PATH_TOO_LONG;
	}

	const char *lastSlash = sce_paf_strrchr(dbPath, '/');

	if (lastSlash != NULL) {
		char parentDir[DBSL_PATH_SIZE + 3];
		size_t parentLen = (size_t)(lastSlash - dbPath);

		sce_paf_memcpy(parentDir, dbPath, parentLen);
		parentDir[parentLen] = '\0';
		if (!paf::Dir::IsExist(parentDir)) {
			int err = paf::Dir::CreateRecursive(parentDir, (uint32_t)dirMode);

			if (err != 0) {
				sce_paf_printf_dummy();
				return err;
			}
		}
	}
	return 0;
}

/* the database made from its initial image, with the folders it lies in */
static inline int dbSetupCreate(const char *dbPath, const char *templatePath, int dbId,
				int fileMode, int dirMode)
{
	int err = dbSetupMakeFolders(dbPath, dirMode);

	if (err != 0)
		return err;

	err = dbSetupCopyTemplateDb(dbPath, templatePath, dbId, fileMode);
	if (err != 0)
		return err;
	return 0;
}

/* the device the database lies on written out: 0, or -1 when it could not be */
static inline int dbSetupSyncDevice(const char *dbPath)
{
	const char *deviceEnd = sce_paf_strrchr(dbPath, '/');

	if (deviceEnd != NULL || (deviceEnd = sce_paf_strchr(dbPath, ':')) != NULL) {
		size_t deviceLen = (size_t)(deviceEnd - dbPath);

		if (deviceLen < DBSL_PATH_SIZE - 1) {
			paf::string devicePath;

			devicePath.assign(dbPath, deviceLen);
			if (sceIoSync(devicePath.c_str(), 0) != 0)
				return -1;
			return 0;
		}
	}
	return 0;
}

/* 0x8135FB5C: verify or recreate a managed content database */
int DbCheckOpen(const DbCheckParam *param, DbCheckResult *result)
{
	int err = 0;
	unsigned int expectedVersion = 0;
	unsigned int currentVersion = 0;
	char templatePath[DBSL_PATH_SIZE + 3];
	char dbPath[DBSL_PATH_SIZE + 3];
	int fileMode = 0;
	SceUInt64 options = 0;
	int dirMode = 0;
	int rebuildNotifyError = 0;

	if (result != NULL) {
		result->status = 0;
		result->version = 0;
	}

	err = dbSetupGetTarget(param, dbPath, templatePath, &fileMode, &dirMode,
			       &expectedVersion, &rebuildNotifyError, &options);
	if (err != 0) {
		DBSL_ERROR_PRINT();
		return err;
	}
	sce_paf_printf_dummy();

	DbSetupScopedMutex guard(dbPath, &err);

	if (err != 0) {
		DBSL_ERROR_PRINT();
		return err;
	}

	bool dbExists = paf::LocalFile::Exists(dbPath);
	int needRecreate = 0;

	if (dbExists) {
		if (result != NULL)
			result->status |= 2U;
		if ((options & DB_CHECK_OPTION_REMOVE) != 0)
			needRecreate = 1;
	}

	if (needRecreate == 0) {
		if (dbExists) {
			err = dbSetupReadUserVersion(dbPath, &currentVersion);
			if (err == DBSL_ERR_DB_BUSY) {
				DBSL_ERROR_PRINT();
				return err;
			}
			if (err != 0) {
				if ((options & DB_CHECK_OPTION_RESET_ON_VERSION) == 0 &&
				    (options & DB_CHECK_OPTION_REMOVE) == 0)
					return err;
				needRecreate = 1;
			} else if (result != NULL) {
				result->version = currentVersion;
			}
		}

		if (expectedVersion == 0) {
			err = dbSetupReadUserVersion(templatePath, &expectedVersion);
			if (err != 0) {
				DBSL_ERROR_PRINT();
				return err;
			}
		}

		if (needRecreate != 1) {
			err = dbSetupCheckVersion(dbPath, currentVersion, expectedVersion);
			if ((err == DBSL_ERR_DB_CORRUPT || err == DBSL_ERR_VERSION_NEWER) &&
			    (options & DB_CHECK_OPTION_RESET_ON_VERSION) == 0 &&
			    (options & DB_CHECK_OPTION_REMOVE) == 0) {
				if (result != NULL)
					result->version = currentVersion;
				DBSL_ERROR_PRINT();
				return err;
			}
			if (err == DBSL_ERR_VERSION_MISMATCH) {
				if (result != NULL)
					result->version = currentVersion;
				return err;
			}
			if (err != 0)
				needRecreate = 1;
		}
	}

	if (needRecreate != 0) {
		if (dbExists) {
			err = paf::LocalFile::RemoveFile(dbPath);
			if (err != 0) {
				DBSL_ERROR_PRINT();
				return err;
			}
		}

		dbSetupRemoveJournal(dbPath);
		if (rebuildNotifyError == 0)
			dbSetupRemoveCorruptMark(dbPath);

		err = dbSetupCreate(dbPath, templatePath, param->id, fileMode, dirMode);
		if (err != 0) {
			DBSL_ERROR_PRINT();
			return err;
		}
		if (result != NULL)
			result->status |= 1U;
		dbSetupSyncDevice(dbPath);
		if (result != NULL) {
			err = dbSetupReadUserVersion(dbPath, &result->version);
			if (err != 0) {
				DBSL_ERROR_PRINT();
				return err;
			}
		}
	}

	if ((options & DB_CHECK_OPTION_REMOVE) == 0 &&
	    result != NULL && result->status == 3U) {
		return rebuildNotifyError;
	}
	return 0;
}
