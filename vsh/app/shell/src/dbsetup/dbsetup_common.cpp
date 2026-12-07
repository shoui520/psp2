/*
 * dbsetup_common.cpp: what the database setup library's checker works with: the known
 * databases, their paths and the mutex that guards one (0x8136014A..0x813603D7).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <kernel/threadmgr.h>
#include <appmgr/appmgr.h>
#include "dbsetup_internal.h"

#define DBSL_MUTEX_RETRY_COUNT		5
#define DBSL_MUTEX_TIMEOUT_USEC		1000000U
#define DBSL_MUTEX_ATTR			0x2080U
#define DBSL_DESCRIPTOR_COUNT		8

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

extern "C" {
extern SceUID sceKernelOpenMutex(const char *name);
extern int sceKernelCloseMutex(SceUID mutexId);
extern int sceAppMgrGetUserDirPath(int type, char *buf, SceSize size);
}

/* 0x8136014A: sqlite3_exec callback extracting PRAGMA user_version */
int dbSetupUserVersionCallback(void *userArg, int colCount, char **colValues, char **colNames)
{
	(void)colCount;
	unsigned int *outVersion = (unsigned int *)userArg;
	if (colNames[0] != NULL && colValues[0] != NULL &&
	    sce_paf_strcmp(colNames[0], "user_version") == 0) {
		*outVersion = (unsigned int)sce_paf_atoi(colValues[0]);
	}
	return 0;
}

/* the search both the checker and the path resolver make: the resolver has it inline */
static inline const DbSetupDescriptor *dbSetupSearchTable(int dbId)
{
	for (unsigned int i = 0; i < DBSL_DESCRIPTOR_COUNT; ++i) {
		if (s_dbSetupTable[i].id == dbId)
			return &s_dbSetupTable[i];
	}
	sce_paf_printf_dummy();
	return NULL;
}

/* 0x81360174: find descriptor entry by known database ID */
const DbSetupDescriptor *dbSetupFindDescriptor(int dbId)
{
	return dbSetupSearchTable(dbId);
}

/* 0x813601A8: resolve target filesystem path for a known database ID */
int dbSetupResolvePath(int dbId, char *outPath, SceSize outLen)
{
	const DbSetupDescriptor *desc = dbSetupSearchTable(dbId);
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

/* 0x8136024C */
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

		if (createRetries >= 0 && createRetries-- == 0) {
			sce_paf_printf_dummy();
			return DBSL_ERR_MUTEX_FAILED;
		}
	}

	for (;;) {
		SceUInt32 timeout = DBSL_MUTEX_TIMEOUT_USEC;
		if (sceKernelLockMutex(m_mutexId, 1, &timeout) >= 0)
			return 0;
		if (lockRetries >= 0 && lockRetries-- == 0) {
			sce_paf_printf_dummy();
			return DBSL_ERR_MUTEX_FAILED;
		}
	}
}

/* 0x81360366 */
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

/* 0x81360388 */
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
