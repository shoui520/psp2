/*
 * dbsetup.cpp: SceDbSetup user module (content database setup & schema check).
 * Sony path: vsh/app/common/src/dbsetup
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <kernel/threadmgr.h>
#include <kernel/iofilemgr.h>
#include <appmgr/appmgr.h>
#include <framework.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <buffer/buffer.h>
#include <datetime/datetime.h>
#include <sqlite3.h>
#include "../dbutil/connection.h"
#include "../dbutil/statement.h"

#define DBSL_ERR_INVALID_DB_ID		((int)0x80105D01)
#define DBSL_ERR_PATH_TOO_LONG		((int)0x80105D02)
#define DBSL_ERR_INVALID_PATH		((int)0x80105D03)
#define DBSL_ERR_MUTEX_FAILED		((int)0x80105D04)
#define DBSL_ERR_VERSION_MISMATCH	((int)0x80105D05)
#define DBSL_ERR_DB_BUSY		((int)0x80105D06)
#define DBSL_ERR_VERSION_NEWER		((int)0x80105DF0)
#define DBSL_ERR_DB_CORRUPT		((int)0x80105DF1)
#define DBSL_ERR_SQLITE_OTHER		((int)0x80105DF2)

#define DBCONFIG_ERR_INTERNAL		((int)0x80107600)
#define DBCONFIG_ERR_NOT_FOUND		((int)0x80107601)

#define DB_CHECK_OPTION_REMOVE			0x2ULL
#define DB_CHECK_OPTION_RESET_ON_VERSION	0x4ULL

#define DBSL_COPY_BUFFER_SIZE		0x4000U
#define DBSL_MUTEX_RETRY_COUNT		5
#define DBSL_MUTEX_TIMEOUT_USEC		1000000U
#define DBSL_MUTEX_ATTR			0x2080U
#define DBSL_BUSY_TIMEOUT_MSEC		20000
#define DBSL_DESCRIPTOR_COUNT		8

struct DbSetupParam {
	int id;
	const char *path;
	const char *initialPath;
	int copyFlags;
	int dirMode;
	int alignPad;
	SceUInt64 optionalParam;
	int optionalFlags;
	int tailPad;
	SceUInt64 option;
};

struct DbSetupResult {
	SceUInt64 status;
	unsigned int version;
};

struct DbSetupDescriptor {
	int id;
	int userDirType;
	const char *dbPath;
	const char *templatePath;
	int fileMode;
	int dirMode;
	unsigned int expectedVersion;
	int rebuildNotifyError;
};

extern "C" {
void *__dso_handle;
extern SceUID sceKernelOpenMutex(const char *name);
extern int sceKernelCloseMutex(SceUID mutexId);
extern int sceAppMgrGetUserDirPath(int type, char *buf, SceSize size);
}

/* 0x81002ce8: empty .init_array entry present in SceDbSetup */
static void __attribute__((constructor)) dbSetupStaticInit(void)
{
}

static const DbSetupDescriptor s_dbSetupTable[DBSL_DESCRIPTOR_COUNT] = {
	{ 1, 0, "ux0:/mms/music/AVContent.db",
	  "vs0:vsh/common/mms/db_template/AVContentMusic.db",
	  6, 262, 265U, DBSL_ERR_DB_CORRUPT },
	{ 2, 0, "ux0:/mms/photo/AVContent.db",
	  "vs0:vsh/common/mms/db_template/AVContentPhoto.db",
	  6, 262, 265U, DBSL_ERR_DB_CORRUPT },
	{ 3, 0, "ux0:/mms/video/AVContent.db",
	  "vs0:vsh/common/mms/db_template/AVContentVideo.db",
	  6, 262, 266U, DBSL_ERR_DB_CORRUPT },
	{ 4, 1, "/psnfriend/database/friends.db",
	  "vs0:vsh/common/mms/db_template/friends.db",
	  6, 262, 1U, 0 },
	{ 5, 0, "ur0:contacts/database/addressbook.db",
	  "vs0:vsh/common/mms/db_template/addressbook.db",
	  6, 262, 2U, 0 },
	{ 6, 1, "/psnmsg/messages.db",
	  "vs0:vsh/common/mms/db_template/messages.db",
	  6, 262, 32U, DBSL_ERR_DB_CORRUPT },
	{ 7, 1, "/grpmsg/database/grpmsgui.db",
	  "vs0:vsh/common/mms/db_template/grpmsgui.db",
	  6, 262, 1U, 0 },
	{ 8, 0, "ux0:/calendar/calendar.db",
	  "vs0:vsh/common/mms/db_template/calendar.db",
	  6, 262, 2U, 0 },
};

static __attribute__((noinline)) int dbConfigSetValue(dbutil::Connection *conn, int key,
						      const dbutil::Value *value);
static __attribute__((noinline)) int dbConfigSetInt(dbutil::Connection *conn, int key, int value);
static __attribute__((noinline)) int dbConfigGetValue(dbutil::Connection *conn, int key,
						      dbutil::Value *outValue);
static __attribute__((noinline)) int dbConfigGetInt(dbutil::Connection *conn, int key,
						    int *outValue);

/* 0x81000ce2 */
static int dbSetupUserVersionCallback(void *userArg, int colCount,
				      char **colValues, char **colNames)
{
	(void)colCount;
	unsigned int *outVersion = static_cast<unsigned int *>(userArg);
	if (colNames[0] != NULL && colValues[0] != NULL &&
	    sce_paf_strcmp(colNames[0], "user_version") == 0) {
		*outVersion = static_cast<unsigned int>(sce_paf_atoi(colValues[0]));
	}
	return 0;
}

/* 0x81000008 */
static __attribute__((noinline)) int dbSetupReadUserVersion(const char *dbPath,
							    unsigned int *outVersion)
{
	sqlite3 *db = NULL;
	char *errMsg = NULL;
	int rc = sqlite3_open_v2(dbPath, &db, SQLITE_OPEN_READWRITE, NULL);
	if (rc != SQLITE_OK) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	} else {
		sqlite3_busy_timeout(db, DBSL_BUSY_TIMEOUT_MSEC);
		rc = sqlite3_exec(db, "PRAGMA user_version",
				  dbSetupUserVersionCallback, outVersion, &errMsg);
		if (rc != SQLITE_OK) {
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			sqlite3_free(errMsg);
		}
	}
	sqlite3_close(db);

	if (rc == SQLITE_BUSY) {
		rc = DBSL_ERR_DB_BUSY;
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	} else if (rc == SQLITE_CORRUPT || rc == SQLITE_CANTOPEN ||
		   rc == SQLITE_FORMAT || rc == SQLITE_NOTADB) {
		rc = DBSL_ERR_DB_CORRUPT;
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	} else if (rc != SQLITE_OK) {
		rc = DBSL_ERR_SQLITE_OTHER;
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	}
	return rc;
}

/* 0x810000d6 */
static __attribute__((noinline)) int dbSetupCopyTemplateDb(const char *dstPath,
							   const char *srcPath,
							   int dbId, int fileMode)
{
	paf::LocalFile srcFile;
	paf::LocalFile dstFile;
	paf::LocalFileStat statBuf;

	int err = paf::LocalFile::Getstat(srcPath, &statBuf);
	if (err != 0)
		return err;

	paf::common::SharedPtr<paf::MallocBuffer> copyBuf =
		paf::MallocBuffer::Allocate(DBSL_COPY_BUFFER_SIZE);
	if (copyBuf.get() == NULL) {
		sce_paf_printf_dummy();
		return SCE_ERROR_ERRNO_ENOMEM;
	}

	paf::LocalFile::OpenArg openArg;
	openArg.filename = srcPath;
	openArg.flag = SCE_O_RDONLY;
	openArg.mode = statBuf.st_mode;
	err = srcFile.Open(&openArg);
	if (err != 0) {
		sce_paf_printf_dummy();
		return err;
	}

	paf::string tmpPath(dstPath != NULL ? dstPath : "");
	tmpPath += ".tmp";

	openArg.filename = tmpPath.c_str();
	openArg.flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
	openArg.mode = static_cast<uint32_t>(fileMode);
	err = dstFile.Open(&openArg);
	if (err != 0) {
		sce_paf_printf_dummy();
		if (err == -2135994331)
			sce_paf_printf_dummy();
		else if (err == -2135994332)
			sce_paf_printf_dummy();
		return err;
	}

	while (!srcFile.IsEof()) {
		int32_t readBytes = srcFile.Read(copyBuf->GetAddr(), copyBuf->GetSize());
		if (readBytes < 0) {
			sce_paf_printf_dummy();
			srcFile.Close();
			dstFile.Close();
			return readBytes;
		}
		int32_t writtenBytes = dstFile.Write(copyBuf->GetAddr(),
						     static_cast<size_t>(readBytes));
		if (writtenBytes < 0) {
			sce_paf_printf_dummy();
			srcFile.Close();
			dstFile.Close();
			return writtenBytes;
		}
	}

	srcFile.Close();
	dstFile.Close();
	paf::LocalFile::RenameFile(tmpPath.c_str(), dstPath);

	if (dbId == 1 || dbId == 2 || dbId == 3) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		int existingVal = 0;
		dbutil::Connection conn;
		paf::string dbPathStr(dstPath != NULL ? dstPath : "");
		if (conn.Open(dbPathStr, SQLITE_OPEN_READWRITE) == 0) {
			conn.Begin(DBUTIL_TRANSACTION_DEFERRED);
			if (dbConfigGetInt(&conn, 0, &existingVal) == DBCONFIG_ERR_NOT_FOUND) {
				int initVal = -1;
				if (dbId == 2) {
					initVal = 1;
				} else if (dbId == 1 || dbId == 3) {
					paf::Framework *fw = paf::Framework::Instance();
					if (fw != NULL)
						initVal = static_cast<int>(fw->GetLocale());
				}
				dbConfigSetInt(&conn, 0, initVal);
			}
			conn.Commit();
		}
	}

	return 0;
}

/* 0x81000d0c */
static __attribute__((noinline)) const DbSetupDescriptor *dbSetupFindDescriptor(int dbId)
{
	for (unsigned int i = 0; i < DBSL_DESCRIPTOR_COUNT; ++i) {
		if (s_dbSetupTable[i].id == dbId)
			return &s_dbSetupTable[i];
	}
	sce_paf_printf_dummy();
	return NULL;
}

/* 0x81000d40 */
static __attribute__((noinline)) int dbSetupResolvePath(int dbId, char *outPath, SceSize outLen)
{
	const DbSetupDescriptor *desc = dbSetupFindDescriptor(dbId);
	if (desc == NULL) {
		sce_paf_printf_dummy();
		return DBSL_ERR_INVALID_DB_ID;
	}

	if (desc->userDirType != 0) {
		char userDir[32];
		sceAppMgrGetUserDirPath(desc->userDirType, userDir, sizeof(userDir));
		sce_paf_snprintf(outPath, outLen, "%s%s", userDir, desc->dbPath);
	} else {
		sce_paf_strncpy(outPath, desc->dbPath, outLen);
	}
	return 0;
}

class DbSetupScopedMutex {
public:
	__attribute__((noinline)) DbSetupScopedMutex(const char *dbPath, int *outError);
	__attribute__((noinline)) ~DbSetupScopedMutex();

private:
	__attribute__((noinline)) int Acquire(const char *dbPath);

	SceUID m_mutexId;
	unsigned int m_flags;
};

/* 0x81000de4 */
int DbSetupScopedMutex::Acquire(const char *dbPath)
{
	m_flags = 0;

	char mutexName[32];
	sce_paf_memset(mutexName, 0, sizeof(mutexName) - 1);
	sce_paf_strncpy(mutexName, "SceDbsl_", 30);

	const char *baseName = sce_paf_strrchr(dbPath, '/');
	const char *suffix = (baseName != NULL) ? (baseName + 1) : dbPath;
	sce_paf_strncat(mutexName, suffix, 30 - sce_paf_strlen("SceDbsl_"));

	int createRetries = DBSL_MUTEX_RETRY_COUNT;
	int lockRetries = DBSL_MUTEX_RETRY_COUNT;

	for (;;) {
		SceUID id = sceKernelOpenMutex(mutexName);
		m_mutexId = id;
		if (id >= 0)
			break;

		SceKernelMutexOptParam opt;
		opt.size = sizeof(opt);
		opt.ceilingPriority = 0;
		id = sceKernelCreateMutex(mutexName, DBSL_MUTEX_ATTR, 0, &opt);
		if (id >= 0) {
			m_mutexId = id;
			m_flags |= 1U;
			break;
		}

		if (createRetries <= 0) {
			sce_paf_printf_dummy();
			return DBSL_ERR_MUTEX_FAILED;
		}
		--createRetries;
	}

	for (;;) {
		SceUInt32 timeout = DBSL_MUTEX_TIMEOUT_USEC;
		if (sceKernelLockMutex(m_mutexId, 1, &timeout) >= 0)
			return 0;
		if (lockRetries <= 0) {
			sce_paf_printf_dummy();
			return DBSL_ERR_MUTEX_FAILED;
		}
		--lockRetries;
	}
}

/* 0x81000efe */
DbSetupScopedMutex::DbSetupScopedMutex(const char *dbPath, int *outError)
{
	int err = Acquire(dbPath);
	if (err != 0) {
		sce_paf_printf_dummy();
		*outError = err;
	} else {
		*outError = 0;
	}
}

/* 0x81000f20 */
DbSetupScopedMutex::~DbSetupScopedMutex()
{
	if (m_mutexId >= 0) {
		if (sceKernelUnlockMutex(m_mutexId, 1) < 0)
			sce_paf_printf_dummy();
		if ((m_flags & 1U) != 0) {
			if (sceKernelDeleteMutex(m_mutexId) < 0)
				sce_paf_printf_dummy();
			m_flags &= ~1U;
		} else {
			if (sceKernelCloseMutex(m_mutexId) < 0)
				sce_paf_printf_dummy();
		}
		m_mutexId = -1;
	}
}

/* 0x81000f72 */
static int dbConfigSetValue(dbutil::Connection *conn, int key, const dbutil::Value *value)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::string sql("REPLACE INTO tbl_config VALUES(?, ?)");
	int err = conn->Prepare(sql, &stmt);
	int result;
	if (err != 0) {
		result = DBCONFIG_ERR_INTERNAL;
	} else {
		dbutil::Value keyVal = { SQLITE_INTEGER, 0, NULL, { 0 } };
		keyVal.data.integer = key;
		result = stmt->Bind(1, &keyVal, false);
		if (result == 0) {
			if (stmt->Bind(2, value, false) == 0) {
				result = stmt->Step(1);
				if (result == 1)
					result = 0;
			} else {
				result = DBCONFIG_ERR_INTERNAL;
			}
		}
	}
	return result;
}

/* 0x81001058 */
static int dbConfigSetInt(dbutil::Connection *conn, int key, int value)
{
	dbutil::Value intVal = { SQLITE_INTEGER, 0, NULL, { 0 } };
	intVal.data.integer = value;
	return dbConfigSetValue(conn, key, &intVal);
}

/* 0x81001098 */
static int dbConfigGetValue(dbutil::Connection *conn, int key, dbutil::Value *outValue)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::string sql("SELECT val FROM tbl_config WHERE ikey=?");
	int err = conn->Prepare(sql, &stmt);
	int result;
	if (err != 0) {
		result = DBCONFIG_ERR_INTERNAL;
	} else {
		dbutil::Value keyVal = { SQLITE_INTEGER, 0, NULL, { 0 } };
		keyVal.data.integer = key;
		result = stmt->Bind(1, &keyVal, false);
		if (result == 0) {
			result = stmt->Step(1);
			if (result == 0)
				result = stmt->GetValue(0, outValue);
			else if (result == 1)
				result = DBCONFIG_ERR_NOT_FOUND;
		}
	}
	return result;
}

/* 0x8100117a */
static int dbConfigGetInt(dbutil::Connection *conn, int key, int *outValue)
{
	dbutil::Value val;
	int err = dbConfigGetValue(conn, key, &val);
	if (err == 0) {
		if (val.type == SQLITE_INTEGER)
			*outValue = static_cast<int>(val.data.integer);
		else
			return DBCONFIG_ERR_INTERNAL;
	}
	return err;
}

static inline void dbSetupFormatCorruptPath(char *outBuf, SceSize outSize, const char *dbPath)
{
	sce_paf_memset(outBuf, 0, outSize);
	sce_paf_strncpy(outBuf, dbPath, outSize - 1);
	size_t curLen = sce_paf_strlen(outBuf);
	sce_paf_strncat(outBuf, "-corrupt", (outSize - 1) - curLen);
}

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

/* 0x810006f4 */
int SceDbSetup_C148251E(const DbSetupParam *param, DbSetupResult *result)
{
	char dbPath[132];
	char templatePath[132];
	int fileMode = 0;
	int dirMode = 0;
	unsigned int expectedVersion = 0;
	int rebuildNotifyError = 0;
	SceUInt64 options = 0;
	int err = 0;

	if (result != NULL) {
		result->status = 0;
		result->version = 0;
	}

	if (param->id != 0) {
		const DbSetupDescriptor *desc = dbSetupFindDescriptor(param->id);
		if (desc == NULL) {
			err = DBSL_ERR_INVALID_DB_ID;
		} else {
			fileMode = desc->fileMode;
			dirMode = desc->dirMode;
			dbSetupResolvePath(param->id, dbPath, 0x81U);
			sce_paf_strncpy(templatePath, desc->templatePath, 0x81U);
			expectedVersion = desc->expectedVersion;
			rebuildNotifyError = desc->rebuildNotifyError;
			options = param->option;
		}
	} else {
		if (param->path == NULL || param->initialPath == NULL) {
			sce_paf_printf_dummy();
			err = DBSL_ERR_INVALID_PATH;
		} else {
			fileMode = param->copyFlags;
			dirMode = param->dirMode;
			sce_paf_strncpy(dbPath, param->path, 0x81U);
			sce_paf_strncpy(templatePath, param->initialPath, 0x81U);
			expectedVersion = 0;
			rebuildNotifyError = 0;
			options = param->option;
		}
	}

	if (err != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return err;
	}

	sce_paf_printf_dummy();
	DbSetupScopedMutex guard(dbPath, &err);
	if (err != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return err;
	}

	bool dbExists = paf::LocalFile::Exists(dbPath);
	if (dbExists && result != NULL)
		result->status |= 2U;

	bool needRecreate = false;
	unsigned int currentVersion = 0;

	if (dbExists && (options & DB_CHECK_OPTION_REMOVE) != 0) {
		needRecreate = true;
	} else {
		bool versionReadFailed = false;
		if (dbExists) {
			err = dbSetupReadUserVersion(dbPath, &currentVersion);
			if (err == DBSL_ERR_DB_BUSY) {
				sce_paf_printf_dummy();
				sce_paf_printf_dummy();
				return err;
			}
			if (err != 0) {
				if ((options & (DB_CHECK_OPTION_RESET_ON_VERSION |
						DB_CHECK_OPTION_REMOVE)) == 0) {
					return err;
				}
				versionReadFailed = true;
			} else if (result != NULL) {
				result->version = currentVersion;
			}
		}

		if (expectedVersion == 0) {
			err = dbSetupReadUserVersion(templatePath, &expectedVersion);
			if (err != 0) {
				sce_paf_printf_dummy();
				sce_paf_printf_dummy();
				return err;
			}
		}

		if (versionReadFailed) {
			needRecreate = true;
		} else {
			int checkErr = 0;
			if (!paf::LocalFile::Exists(dbPath)) {
				checkErr = SCE_ERROR_ERRNO_ENOENT;
			} else {
				char corruptPath[138];
				dbSetupFormatCorruptPath(corruptPath, sizeof(corruptPath), dbPath);
				if (paf::LocalFile::Exists(corruptPath)) {
					sce_paf_printf_dummy();
					checkErr = DBSL_ERR_DB_CORRUPT;
				} else if (currentVersion < expectedVersion) {
					sce_paf_printf_dummy();
					checkErr = DBSL_ERR_VERSION_MISMATCH;
				} else if (currentVersion > expectedVersion) {
					sce_paf_printf_dummy();
					checkErr = DBSL_ERR_VERSION_NEWER;
				} else {
					checkErr = 0;
				}
			}

			err = checkErr;
			if (checkErr == DBSL_ERR_VERSION_MISMATCH) {
				if (result != NULL)
					result->version = currentVersion;
				return checkErr;
			}
			if (checkErr == DBSL_ERR_VERSION_NEWER || checkErr == DBSL_ERR_DB_CORRUPT) {
				if ((options & (DB_CHECK_OPTION_RESET_ON_VERSION |
						DB_CHECK_OPTION_REMOVE)) == 0) {
					if (result != NULL)
						result->version = currentVersion;
					sce_paf_printf_dummy();
					sce_paf_printf_dummy();
					return checkErr;
				}
				needRecreate = true;
			} else if (checkErr != 0) {
				needRecreate = true;
			}
		}
	}

	if (needRecreate) {
		if (dbExists) {
			err = paf::LocalFile::RemoveFile(dbPath);
			if (err != 0) {
				sce_paf_printf_dummy();
				sce_paf_printf_dummy();
				return err;
			}
		}

		paf::string journalPath(dbPath);
		journalPath += "-journal";
		paf::LocalFile::RemoveFile(journalPath.c_str());

		if (rebuildNotifyError == 0) {
			char corruptPath[138];
			dbSetupFormatCorruptPath(corruptPath, sizeof(corruptPath), dbPath);
			if (paf::LocalFile::Exists(corruptPath))
				paf::LocalFile::RemoveFile(corruptPath);
		}

		if (sce_paf_strlen(dbPath) >= 0x80U) {
			sce_paf_printf_dummy();
			err = DBSL_ERR_PATH_TOO_LONG;
		} else {
			const char *lastSlash = sce_paf_strrchr(dbPath, '/');
			if (lastSlash != NULL) {
				char parentDir[132];
				size_t parentLen = static_cast<size_t>(lastSlash - dbPath);
				sce_paf_memcpy(parentDir, dbPath, parentLen);
				parentDir[parentLen] = '\0';
				if (!paf::Dir::IsExist(parentDir)) {
					err = paf::Dir::CreateRecursive(parentDir,
									static_cast<uint32_t>(dirMode));
					if (err != 0)
						sce_paf_printf_dummy();
				}
			}
			if (err == 0)
				err = dbSetupCopyTemplateDb(dbPath, templatePath, param->id, fileMode);
		}

		if (err == 0) {
			if (result != NULL)
				result->status |= 1U;

			const char *syncEnd = sce_paf_strrchr(dbPath, '/');
			if (syncEnd == NULL)
				syncEnd = sce_paf_strchr(dbPath, ':');
			if (syncEnd != NULL) {
				size_t devLen = static_cast<size_t>(syncEnd - dbPath);
				if (devLen < 0x80U) {
					paf::string devicePath(dbPath, devLen);
					sceIoSync(devicePath.c_str(), 0);
				}
			}

			if (result != NULL)
				err = dbSetupReadUserVersion(dbPath, &result->version);
		}

		if (err != 0) {
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			return err;
		}
	}

	if ((options & DB_CHECK_OPTION_REMOVE) == 0 &&
	    result != NULL && result->status == 3U) {
		return rebuildNotifyError;
	}
	return 0;
}

} /* extern "C" */
