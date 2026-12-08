/*
 * id_dat_manager.cpp: the memory card's state against the system's (the home screen's database,
 * ux0:id.dat and the account), and tbl_config's helpers (0x81360A48..0x813613E3). A file of its
 * own in Sony's builds: its static initialiser hashes the home screen database's keys, the
 * database check library's (dbrecovery_lib.cpp) makes that library's mutex, and its callers
 * (dbrecovery_state.cpp) call it out of line.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <kernel/iofilemgr.h>
#include <file/localfile.h>
#include <sqlite3.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include "../../db_check.h"
#include "../livespace_db/lsdb_keys.h"
#include "dbsetup_internal.h"

#define DBRECOVERY_LSDB_MAX_ENTRIES	500
#define DBRECOVERY_LSDB_BASE_PAGE_ID	-100000000

#define MC_BIND_ERR_UNBOUND_SYSTEM	0x00000001
#define MC_BIND_ERR_ACCOUNT_MISMATCH	0x00000002
#define MC_BIND_ERR_DEVICE_MISMATCH	0x00000004
#define MC_BIND_ERR_FW_TOO_OLD		0x00000008
#define MC_BIND_ERR_DIGEST_INVALID	0x00000010
#define MC_BIND_ERR_CARD_CHANGED	0x00080000

/* what the recovery plugin does about the memory card and the database (its tasks) */
#define MC_TASK_INTERNAL_CARD		0x00000100
#define MC_TASK_INTERNAL_CARD_BOUND	0x00000200
#define MC_TASK_DB_RESET		0x00010000
#define MC_TASK_CARD_MOVE		0x00020000
#define MC_TASK_DB_RESTORE		0x00040000
#define MC_TASK_DB_REBUILD		0x00080000
#define MC_TASK_DB_UPDATE		0x00100000

#define SCE_VSH_MOUNT_UX0		0x800
#define SCE_VSH_MOUNT_IMC0		0xD00

struct SceKernelFwInfo {
	SceSize size;
	char versionString[28];
	SceUInt32 version;
	SceUInt32 unk;
};

struct LsdbCursorHandle {
	void *opaque;
};

extern "C" {
extern int sceKernelGetSystemSwVersion(SceKernelFwInfo *info);
extern int sceRegMgrGetKeyBin(const char *category, const char *name,
			      void *buf, SceSize size);
extern int vshIoMount(int id, const char *path, int permission,
		      int a4_unused, int a5_unused, int a6_unused);
extern int vshIoUmount(int id, int a2_unused, int a3_unused, int a4_unused);
extern int SceNpManager_E45E4003(char *outOnlineId);
extern int SceLsdb_B0E42B67(void);
extern void SceLsdb_D322A870(LsdbCursorHandle *cursor);
extern int SceLsdb_CF4B3684(LsdbCursorHandle *cursor, int pageId, int mode);
extern int SceLsdb_4DB9BCB4(LsdbCursorHandle *cursor);
extern void SceLsdb_56D8DCF0(LsdbCursorHandle *cursor);
extern int SceLsdb_D4B1C54E(paf::string *outMemoryCardId);
}

/* how many icons of the waiting page the home still has room for (the recovery plugin's) */
int dbRecoveryCountWaitingIcons(void)
{
	LsdbCursorHandle cursor;

	SceLsdb_D322A870(&cursor);

	int pendingCount = SceLsdb_CF4B3684(&cursor, DBRECOVERY_LSDB_BASE_PAGE_ID, 1);

	if (pendingCount <= 0) {
		SceLsdb_56D8DCF0(&cursor);
		return 0;
	}

	int existingCount = SceLsdb_4DB9BCB4(&cursor);

	if (existingCount < 0) {
		SceLsdb_56D8DCF0(&cursor);
		return 0;
	}

	int remaining = DBRECOVERY_LSDB_MAX_ENTRIES - existingCount;

	if (remaining < pendingCount)
		pendingCount = remaining;
	SceLsdb_56D8DCF0(&cursor);
	return pendingCount;
}

/* 0x81360A48: verify LSDB does not exceed maximum 500 home-screen entries */
int dbRecoveryCheckLsdbOverflow(void)
{
	int err = SceLsdb_B0E42B67();
	if (err != 0)
		return err;

	LsdbCursorHandle cursor;
	SceLsdb_D322A870(&cursor);
	int pendingCount = SceLsdb_CF4B3684(&cursor, DBRECOVERY_LSDB_BASE_PAGE_ID, 1);
	if (pendingCount > 0) {
		int existingCount = SceLsdb_4DB9BCB4(&cursor);
		if (existingCount >= 0) {
			int remaining = DBRECOVERY_LSDB_MAX_ENTRIES - existingCount;
			if (remaining < pendingCount)
				pendingCount = remaining;
			SceLsdb_56D8DCF0(&cursor);
			if (pendingCount != 0)
				return -1;
			return 0;
		}
	}
	SceLsdb_56D8DCF0(&cursor);
	return 0;
}

/* what is to be done about the home screen's database (the recovery plugin's, 0x8100C7A4 there) */
int dbRecoveryGetDatabaseTasks(void)
{
	int tasks = 0;

	switch (SceLsdb_B0E42B67()) {
	case (int)0x801010F0:
	case (int)0x801010F3:
	case (int)0x801010F5:
		tasks = MC_TASK_DB_REBUILD;
		break;
	case (int)0x801010F1:
	case (int)0x801010F2:
	case (int)0x801010FE:
		tasks = MC_TASK_DB_RESTORE;
		break;
	case (int)0x801010F4:
		tasks = MC_TASK_DB_UPDATE;
		break;
	case (int)0x801010FF:
		tasks = MC_TASK_DB_RESET;
		break;
	default: {
		LsdbCursorHandle cursor;
		SceLsdb_D322A870(&cursor);
		int pendingCount = SceLsdb_CF4B3684(&cursor, DBRECOVERY_LSDB_BASE_PAGE_ID, 1);
		if (pendingCount > 0) {
			int existingCount = SceLsdb_4DB9BCB4(&cursor);
			if (existingCount >= 0) {
				int remaining = DBRECOVERY_LSDB_MAX_ENTRIES - existingCount;
				if (remaining < pendingCount)
					pendingCount = remaining;
				SceLsdb_56D8DCF0(&cursor);
				if (pendingCount != 0)
					tasks = MC_TASK_DB_REBUILD;
				break;
			}
		}
		SceLsdb_56D8DCF0(&cursor);
		break;
	}
	}
	return tasks;
}

/* 0x81360B38 */
int IdDatStateManager::LoadConsoleIdentity()
{
	SceLsdb_D4B1C54E(&m_storedMid);
	sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", &m_consoleAccountId, sizeof(m_consoleAccountId));
	shellIdDatGenerateDid(&m_consoleDid);

	SceKernelFwInfo fwInfo = { 0 };

	fwInfo.size = sizeof(fwInfo);
	if (sceKernelGetSystemSwVersion(&fwInfo) == 0)
		m_consoleSwVersion = fwInfo.version;
	return 0;
}

/* 0x81360BB0 */
IdDatStateManager::IdDatStateManager()
	: m_consoleAccountId(0), m_consoleSwVersion(0)
{
	LoadConsoleIdentity();
	shellActivationRead(&m_cardInfo, NULL);
}

/* 0x81360F20 */
IdDatStateManager::~IdDatStateManager()
{
}

/* 0x81360BFC */
IdDatStateManager *IdDatStateManager::Instance()
{
	static IdDatStateManager s_instance;
	return &s_instance;
}

/* 0x81360C58 */
int IdDatStateManager::IsMemoryCardChanged() const
{
	if (m_storedMid.empty() && m_cardInfo.mid.empty())
		return 0;
	if (m_storedMid != m_cardInfo.mid)
		return 1;
	if (m_consoleDid != m_cardInfo.did)
		return 1;
	return 0;
}

/* 0x81360CA0 */
int IdDatStateManager::CheckAccountBinding() const
{
	if (!shellIdDatIsAccountBoundMode())
		return 0;
	if (m_cardInfo.aid != 0 && m_consoleAccountId == 0)
		return MC_BIND_ERR_UNBOUND_SYSTEM;
	if (m_cardInfo.aid != 0 && m_consoleAccountId != 0 &&
	    m_cardInfo.aid != m_consoleAccountId)
		return MC_BIND_ERR_ACCOUNT_MISMATCH;
	if (m_cardInfo.aid == 0 && m_consoleAccountId != 0 &&
	    !m_cardInfo.did.empty() && m_cardInfo.did != m_consoleDid)
		return MC_BIND_ERR_DEVICE_MISMATCH;
	if ((SceInt32)m_consoleSwVersion < m_cardInfo.svr)
		return MC_BIND_ERR_FW_TOO_OLD;
	return 0;
}

/* 0x81360D38 */
void IdDatStateManager::PrepareUpdateFields(SceUInt32 *ioFieldMask)
{
	if (m_cardInfo.mid.empty()) {
		shellIdDatGenerateMid(&m_cardInfo.mid);
		*ioFieldMask |= 1U;
	}
	if (shellIdDatIsAccountBoundMode()) {
		if (m_consoleDid == m_cardInfo.did &&
		    m_cardInfo.aid == 0 && m_consoleAccountId != 0) {
			m_cardInfo.aid = m_consoleAccountId;
			*ioFieldMask |= 4U;
		}
	}
}

/* a memory card is in the slot, mounted or not */
static inline bool idDatIsCardInSlot(void)
{
	SceUID fd = sceIoOpen("sdstor0:xmc-lp-ign-entire", SCE_O_RDONLY, 0);

	if (fd >= 0)
		sceIoClose(fd);
	return fd >= 0;
}

/* 0x81360D9E */
int IdDatStateManager::CheckAndSyncMemoryCard()
{
	SceUInt32 updateMask = 0;
	int missingCardResult = m_storedMid.empty() ? 0 : MC_BIND_ERR_CARD_CHANGED;
	int bindFlags;

	SceIoStat statBuf;
	int statErr = sceIoGetstat("ux0:", &statBuf);
	if (statErr == 0) {
		PrepareUpdateFields(&updateMask);
		bindFlags = 0;
		if (m_cardInfo.hasDigest)
			bindFlags = MC_BIND_ERR_DIGEST_INVALID;
	} else {
		if (statErr == SCE_ERROR_ERRNO_ENODEV && idDatIsCardInSlot()) {
			if (vshIoMount(SCE_VSH_MOUNT_UX0, NULL, 0, 0, 0, 0) == 0)
				vshIoUmount(SCE_VSH_MOUNT_UX0, 0, 0, 0);
			else
				missingCardResult |= MC_BIND_ERR_DIGEST_INVALID;
		}
		m_cardInfo.mid.clear();
		return missingCardResult;
	}

	bindFlags |= CheckAccountBinding();
	if (bindFlags == 0 && IsMemoryCardChanged() != 0)
		bindFlags |= MC_BIND_ERR_CARD_CHANGED;

	if (shellIdDatIsAccountBoundMode() && bindFlags == 0) {
		if ((SceInt32)m_cardInfo.svr < (SceInt32)m_consoleSwVersion) {
			m_cardInfo.svr = (int)m_consoleSwVersion;
			updateMask |= 0x10U;
		}
		if (m_cardInfo.oid.empty()) {
			char onlineIdBuf[328];
			if (SceNpManager_E45E4003(onlineIdBuf) == 0)
				m_cardInfo.oid.assign(onlineIdBuf, sce_paf_strlen(onlineIdBuf));
			if (!m_cardInfo.oid.empty())
				updateMask |= 8U;
		}
	}

	if (updateMask != 0 && shellIdDatWrite(&m_cardInfo, updateMask, 1, NULL) != 0) {
		m_cardInfo.mid.clear();
		return missingCardResult;
	}

	return bindFlags;
}

/*
 * What is to be done about the internal memory card when a memory card is in the slot (the
 * recovery plugin's, 0x8100CCB6 there): its data is moved when the card in the slot was used
 * before, else it is told about, and whether it was used itself.
 */
int IdDatStateManager::GetInternalCardTasks()
{
	int tasks = 0;

	if (shellIdDatIsAccountBoundMode() && shellIdDatIsMemoryCardEmulationCapable() &&
	    shellIdDatIsExternalCardMounted()) {
		ShellActivationInfo internal;

		if (vshIoMount(SCE_VSH_MOUNT_IMC0, NULL, 0, 0, 0, 0) == 0) {
			shellActivationRead(&internal, "imc0:");
			vshIoUmount(SCE_VSH_MOUNT_IMC0, 0, 0, 0);
		}

		bool sameMid = internal.mid == m_storedMid;
		bool inUse = sameMid && !m_storedMid.empty();

		if (!m_cardInfo.did.empty()) {
			if (inUse)
				tasks = MC_TASK_CARD_MOVE;
		} else {
			if (inUse)
				tasks = MC_TASK_INTERNAL_CARD;
			if (!internal.did.empty())
				tasks |= MC_TASK_INTERNAL_CARD_BOUND;
		}
	}
	return tasks;
}

/* the system's account goes to the memory card's id.dat (the recovery plugin's, 0x8100CDDE there) */
int IdDatStateManager::BindMemoryCard()
{
	char onlineIdBuf[328];

	m_cardInfo.aid = m_consoleAccountId;
	if (SceNpManager_E45E4003(onlineIdBuf) == 0)
		m_cardInfo.oid.assign(onlineIdBuf, sce_paf_strlen(onlineIdBuf));
	return shellIdDatWrite(&m_cardInfo, ID_DAT_FIELD_AID | ID_DAT_FIELD_OID, 1, NULL);
}

/* the memory card's id.dat becomes this system's (the recovery plugin's, 0x8100CE34 there) */
int IdDatStateManager::TakeOverMemoryCard()
{
	SceUInt32 fieldMask = ID_DAT_FIELD_DID;

	m_cardInfo.did = m_consoleDid;
	if (shellIdDatIsAccountBoundMode()) {
		if (m_cardInfo.aid == 0 && m_consoleAccountId != 0) {
			fieldMask = ID_DAT_FIELD_DID | ID_DAT_FIELD_AID;
			m_cardInfo.aid = m_consoleAccountId;
		}
		if (m_cardInfo.oid.empty()) {
			char onlineIdBuf[328];
			if (SceNpManager_E45E4003(onlineIdBuf) == 0)
				m_cardInfo.oid.assign(onlineIdBuf, sce_paf_strlen(onlineIdBuf));
			if (!m_cardInfo.oid.empty())
				fieldMask |= ID_DAT_FIELD_OID;
		}
		if (m_cardInfo.svr < (SceInt32)m_consoleSwVersion) {
			m_cardInfo.svr = (int)m_consoleSwVersion;
			fieldMask |= ID_DAT_FIELD_SVR;
		}
	}
	return shellIdDatWrite(&m_cardInfo, fieldMask, 1, NULL);
}

#define DB_CONFIG_CREATE_COUNT	1

/* makes tbl_config in a database with none; shell has no user of it */
int dbConfigCreateTable(dbutil::Connection *conn)
{
	const char *statements[DB_CONFIG_CREATE_COUNT] = {
		"CREATE TABLE IF NOT EXISTS tbl_config (ikey INTEGER PRIMARY KEY NOT NULL,val)",
	};
	int ret;

	for (int i = 0; i < DB_CONFIG_CREATE_COUNT; i++) {
		ret = conn->Execute(paf::string(statements[i]), 0, NULL, NULL, NULL, NULL);
		if (ret != 0)
			break;
	}
	return ret;
}

/* 0x81361196: REPLACE INTO tbl_config VALUES(?, ?) */
int dbConfigSetValue(dbutil::Connection *conn, int key, const dbutil::Value *value)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = conn->Prepare(paf::string("REPLACE INTO tbl_config VALUES(?, ?)"), &stmt);
	int result;
	if (err != 0) {
		result = DBCONFIG_ERR_INTERNAL;
	} else {
		dbutil::Value keyVal = { SQLITE_INTEGER };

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

/* 0x8136127C */
int dbConfigSetInt(dbutil::Connection *conn, int key, int value)
{
	dbutil::Value intVal = { SQLITE_INTEGER };

	intVal.data.integer = value;
	return dbConfigSetValue(conn, key, &intVal);
}

/* the shell has no user of it (SceBackupRestore's 0x8100F774) */
int dbConfigSetString(dbutil::Connection *conn, int key, const paf::string *value)
{
	dbutil::Value textVal = { SQLITE_TEXT };
	const char *text = value->c_str();

	textVal.size = sce_paf_strlen(text);
	textVal.data.text = text;
	return dbConfigSetValue(conn, key, &textVal);
}

/* 0x813612BC: SELECT val FROM tbl_config WHERE ikey=? */
int dbConfigGetValue(dbutil::Connection *conn, int key, dbutil::Value *outValue)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int err = conn->Prepare(paf::string("SELECT val FROM tbl_config WHERE ikey=?"), &stmt);
	int result;
	if (err != 0) {
		result = DBCONFIG_ERR_INTERNAL;
	} else {
		dbutil::Value keyVal = { SQLITE_INTEGER };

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

/* 0x8136139E */
int dbConfigGetInt(dbutil::Connection *conn, int key, int *outValue)
{
	dbutil::Value val;
	int err = dbConfigGetValue(conn, key, &val);
	if (err == 0) {
		if (val.type == SQLITE_INTEGER)
			*outValue = (int)val.data.integer;
		else
			return DBCONFIG_ERR_INTERNAL;
	}
	return err;
}
