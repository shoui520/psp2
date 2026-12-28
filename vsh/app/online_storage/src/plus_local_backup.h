/*
 * plus_local_backup.h: Local /savedata_backup management (0x8101E390..0x8101F7A8).
 */
#ifndef ONLINE_STORAGE_PLUS_LOCAL_BACKUP_H
#define ONLINE_STORAGE_PLUS_LOCAL_BACKUP_H

#include <scetypes.h>
#include <file/localfile.h>
#include <std/string>
#ifdef PLUS_LOCAL_BACKUP_ENABLE_FULL
#include <std/vector>
#endif

struct PlusLocalBackupInfo {
	paf::LocalFileStat stat;		/* +0x00 (0x58 bytes) */
	SceUInt64 backupSize;			/* +0x58 (8 bytes, total 0x60) */
};

int plusLocalBackupGetStat(const paf::string &titleId, PlusLocalBackupInfo *outInfo);
int plusLocalBackupOpenFile(const paf::string &titleId);
int plusLocalBackupDeleteForUser(const paf::string &titleId, const paf::string &userDir);
int plusLocalBackupDelete(const paf::string &titleId);

#ifdef PLUS_LOCAL_BACKUP_ENABLE_FULL
struct PlusLocalBackupEntry {
	char path[128];
	SceUInt64 mtimeTick;
	SceUInt64 size;
};

int plusLocalBackupGetSaveDataPath(int storageType, const paf::string &titleId,
				   paf::string &outPath);
int plusLocalBackupGetSourceSize(const paf::string &titleId, int storageType,
				 SceUInt64 *outSize);
int plusLocalBackupCheckStatus(int storageType, const paf::string &titleId, bool *outMatches);
int plusLocalBackupGetAccountId(SceUInt32 *outAccountId);
int plusLocalBackupPrune(SceUInt32 *outTotalSize);
int plusLocalBackupCommit(const paf::string &tmpPath, const paf::string &titleId,
			  SceUInt32 size, SceUInt32 accountId);
#endif

#endif /* ONLINE_STORAGE_PLUS_LOCAL_BACKUP_H */
