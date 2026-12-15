/*
 * plus_local_backup.h: Local /savedata_backup management (0x8101E390..0x8101F7A8).
 */
#ifndef ONLINE_STORAGE_PLUS_LOCAL_BACKUP_H
#define ONLINE_STORAGE_PLUS_LOCAL_BACKUP_H

#include <scetypes.h>
#include <file/localfile.h>
#include <std/string>

struct PlusLocalBackupInfo {
	paf::LocalFileStat stat;		/* +0x00 (0x58 bytes) */
	SceUInt64 backupSize;			/* +0x58 (8 bytes, total 0x60) */
};

int plusLocalBackupGetStat(const paf::string &titleId, PlusLocalBackupInfo *outInfo);
int plusLocalBackupOpenFile(const paf::string &titleId);
int plusLocalBackupDeleteForUser(const paf::string &titleId, const paf::string &userDir);
int plusLocalBackupDelete(const paf::string &titleId);

#endif /* ONLINE_STORAGE_PLUS_LOCAL_BACKUP_H */
