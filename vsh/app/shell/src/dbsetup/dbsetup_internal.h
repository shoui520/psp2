/*
 * dbsetup_internal.h: internal interface shared between dbsetup_lib,
 * dbrecovery_lib, and id_dat (0x8135F470..0x81362107).
 */
#ifndef SHELL_DBSETUP_INTERNAL_H
#define SHELL_DBSETUP_INTERNAL_H

#include <scetypes.h>
#include <std/string>
#include "../../console_info/console_info.h"
#include "../np/manager/np_manager_core.h"

namespace dbutil {
class Connection;
struct Value;
}

#define DBCONFIG_ERR_INTERNAL		-2146404864	/* 0x80107600 */
#define DBCONFIG_ERR_NOT_FOUND		-2146404863	/* 0x80107601 */

#define DBSL_ERR_INVALID_DB_ID		-2146411263	/* 0x80105D01 */
#define DBSL_ERR_PATH_TOO_LONG		-2146411262	/* 0x80105D02 */
#define DBSL_ERR_INVALID_PATH		-2146411261	/* 0x80105D03 */
#define DBSL_ERR_MUTEX_FAILED		-2146411260	/* 0x80105D04 */
#define DBSL_ERR_VERSION_MISMATCH	-2146411259	/* 0x80105D05 */
#define DBSL_ERR_DB_BUSY		-2146411258	/* 0x80105D06 */
#define DBSL_ERR_VERSION_NEWER		-2146411024	/* 0x80105DF0 */
#define DBSL_ERR_DB_CORRUPT		-2146411023	/* 0x80105DF1 */
#define DBSL_ERR_SQLITE_OTHER		-2146411022	/* 0x80105DF2 */

/* dbsetup_common.cpp: a known database */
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

/* sqlite3_exec's callback that takes PRAGMA user_version (0x8136014A) */
int dbSetupUserVersionCallback(void *userArg, int colCount, char **colValues, char **colNames);
/* the descriptor of a known database, NULL for an unknown ID (0x81360174) */
const DbSetupDescriptor *dbSetupFindDescriptor(int dbId);
/* the path of a known database (0x813601A8) */
int dbSetupResolvePath(int dbId, char *outPath, SceSize outLen);

/* Named kernel mutex guard for SceDbsl_<basename> (0x8136024C..0x81360388) */
class DbSetupScopedMutex {
public:
	DbSetupScopedMutex(const char *dbPath, int *outError);
	~DbSetupScopedMutex();

private:
	int Acquire(const char *dbPath);

	SceUID m_mutexId;
	unsigned int m_flags;
};

/* tbl_config helpers in dbrecovery_lib.cpp (0x81361196..0x813613E3) */
int dbConfigCreateTable(dbutil::Connection *conn);
int dbConfigSetValue(dbutil::Connection *conn, int key, const dbutil::Value *value);
int dbConfigSetInt(dbutil::Connection *conn, int key, int value);
int dbConfigSetString(dbutil::Connection *conn, int key, const paf::string *value);
int dbConfigGetValue(dbutil::Connection *conn, int key, dbutil::Value *outValue);
int dbConfigGetInt(dbutil::Connection *conn, int key, int *outValue);

/* dbrecovery helpers (0x81360432, 0x813607BE, 0x81360836) */
int DbCheckGetMemoryCardStatus(void);
int DbCheckSetCorruptByPath(const char *path, int writeMagic);
int DbCheckClearCorruptByPath(const char *path);

/* ux0:id.dat helpers in id_dat.cpp (0x813613E4..0x81362107) */
bool shellIdDatIsAccountBoundMode(void);
/* id.dat's fields (shellIdDatWrite) */
#define ID_DAT_FIELD_MID		0x01U
#define ID_DAT_FIELD_DID		0x02U
#define ID_DAT_FIELD_AID		0x04U
#define ID_DAT_FIELD_OID		0x08U
#define ID_DAT_FIELD_SVR		0x10U

int shellIdDatWriteEx(const ShellActivationInfo *info, SceUInt32 fieldMask,
		      SceUInt8 forceWrite, const char *devicePrefix,
		      SceUInt8 writeInvalidDigest);
int shellIdDatWrite(const ShellActivationInfo *info, SceUInt32 fieldMask,
		    SceUInt8 forceWrite, const char *devicePrefix);
int shellIdDatInvalidateMid(const char *devicePrefix);
int shellIdDatGenerateMid(paf::string *outMid);
int shellIdDatGenerateDid(paf::string *outDid);
bool shellIdDatIsMemoryCardEmulationCapable(void);
bool shellIdDatIsExternalCardMounted(void);

/* dbrecovery_lib.cpp: the bits of ur0:shell/db/dbr.db-err (local to the shell's build; the
   recovery plugin, which links the file, calls it from its own) */
#ifndef DBRECOVERY_LOCAL
#define DBRECOVERY_LOCAL	static
#endif
DBRECOVERY_LOCAL int dbRecoveryReadErrorFile(unsigned int *outFlags);
DBRECOVERY_LOCAL int dbRecoveryRemoveErrorFile(void);

/* id_dat_manager.cpp: the home screen's database has room for the applications to be added */
int dbRecoveryCountWaitingIcons(void);
int dbRecoveryCheckLsdbOverflow(void);

int dbRecoveryGetDatabaseTasks(void);

/* dbrecovery_state.cpp */
int dbRecoveryGetCardTasks(void);
/* the memory card's id.dat and the home screen's database: 0 when both are as they should be */
int dbRecoveryCheckIntegrity(void);
/* the memory card against the one the system used last: 0 none, 1 the same, 2 new, 3 gone, 4 another */
int dbRecoveryClassifyMemoryCardState(void);

/*
 * Memory-card id.dat vs. system state comparator singleton (0x81360B38..0x81360F20,
 * 108 bytes at 0x815C6558).
 */
class IdDatStateManager {
public:
	static IdDatStateManager *Instance();

	int IsMemoryCardChanged() const;
	int CheckAccountBinding() const;
	void PrepareUpdateFields(SceUInt32 *ioFieldMask);
	int CheckAndSyncMemoryCard();
	/* the recovery plugin's */
	int GetInternalCardTasks();
	int BindMemoryCard();
	int TakeOverMemoryCard();

	/* the ID of the memory card the system used last, and of the one in it; empty if none */
	const paf::string &GetStoredMid() const { return m_storedMid; }
	const paf::string &GetCardMid() const { return m_cardInfo.mid; }
	bool HasStoredMid() const { return !m_storedMid.empty(); }
	bool HasCardMid() const { return !m_cardInfo.mid.empty(); }
	/* the system software's version, and the newest the memory card was used with */
	SceUInt32 GetConsoleSwVersion() const { return m_consoleSwVersion; }
	int GetCardSwVersion() const { return m_cardInfo.svr; }
	/* the online ID the memory card is bound to; empty if none */
	const paf::string &GetCardOnlineId() const { return m_cardInfo.oid; }
	/* the memory card's ID is taken as not read */
	void ClearCardMid() { m_cardInfo.mid.clear(); }

private:
	IdDatStateManager();
	~IdDatStateManager();

	/* out of line in Sony's constructor, whatever the inlining budget */
	int LoadConsoleIdentity() __attribute__((noinline));

	ShellActivationInfo m_cardInfo;		/* +0x00..+0x34 (from ux0:id.dat) */
	paf::string m_storedMid;		/* +0x38 (from SceLsdb) */
	SceUInt64 m_consoleAccountId;		/* +0x48 (from /CONFIG/NP account_id) */
	paf::string m_consoleDid;		/* +0x50 (SHA-1 of OpenPSID) */
	paf::string m_consoleOnlineId;		/* +0x5C */
	SceUInt32 m_consoleSwVersion;		/* +0x68 (from sceKernelGetSystemSwVersion) */
};

#endif
