/*
 * plus_savedata_exec.h: Online storage / local backup save data execution engine
 * (0x81011BAC..0x8101B2F8 and 0x8102B070).
 */
#ifndef ONLINE_STORAGE_PLUS_SAVEDATA_EXEC_H
#define ONLINE_STORAGE_PLUS_SAVEDATA_EXEC_H

#include <scetypes.h>
#include <rtc.h>
#include <std/string>
#include <job/job.h>
#include "np_ubs.h"
#include "directory_archive.h"

/* Cached psv_server_list.dat header (0x138 = 312 bytes) */
struct PlusServerListHeader {
	SceUInt32 version;			/* +0x000 */
	SceUInt64 accountId;			/* +0x008 (naturally 8-byte aligned) */
	SceNpUbsStorageInfo storageInfo;	/* +0x010 (16 bytes) */
	SceNpUbsFolderInfo folderInfo;		/* +0x020 (24 bytes) */
	SceUInt8 extra[0x100];			/* +0x038 */
};

/* Target savedata application descriptor passed to upload/check helpers */
struct PlusSaveAppTarget {
	char saveDataDirName[16];		/* +0x00 */
	char titleId[16];			/* +0x10 */
	char extra[64];				/* +0x20 */
	SceInt32 storageType;			/* +0x60 (0=gamecard grw0, 1=gro0/mc, 2=ux0) */
};

/* CloudData encrypted archive header (0x170 = 368 bytes) */
struct PlusCloudDataHeader {
	SceUInt8 headerPrefix[32];		/* +0x000 */
	SceUInt8 offlineKey[48];		/* +0x020 */
	SceUInt8 sha256Hash[32];		/* +0x050 */
	SceUInt8 headerBody[256];		/* +0x070 */
};

typedef void (*PlusTransferProgressCb)(SceUInt64 transferred, SceUInt64 total, void *userData);

int plusGetDeviceSpace(const char *devName, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);

int plusGetAppIconPathFromLsdb(const paf::string &titleId, paf::string &outIconPath);
int plusGetServerListFilePath(paf::string &outPath);
int plusGetCacheDirPath(paf::string &outPath);
int plusGetSavedataPlusDirPath(paf::string &outPath);

int plusCheckServerListHasTitle(const char *titleId, bool *outFound, bool *outCorrupted);
int checkServerMcMatchByTitle(const char *titleId, int *outState, bool *outCorrupted);
int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry, bool *outCorrupted);
int plusReadServerListHeader(PlusServerListHeader *outHeader, bool *outCorrupted);
int plusParseServerEntryMtime(const SceNpUbsSaveDataEntry *entry, SceUInt64 *outTick);
int plusCheckServerListFileSize(const paf::string &path, bool *outCorrupted);
int plusRemoveOrTrashFile(const paf::string &path);
int plusFileExistsWithSize(const paf::string &path, SceUInt64 *outSize);
int plusClearDirectoryFiles(const paf::string &dirPath);

int plusRefreshServerListCache(bool *outCorrupted);
int plusCancelActiveTransfer(void);
int plusInitSystemLanguage(void);
int plusInitializeServices(SceUInt16 initFlags, int reserved, SceUInt8 loadLanguage);
int plusTerminateServices(SceUInt16 termFlags);
int plusTranslateError(int err, int *outErr);
int plusClearWorkDirectory(void);

int plusGetTelephonyDataUsage(SceUInt64 *outUsage);
paf::string plusGetAppTitleFromLsdb(const char *titleId);
paf::string plusGetAppShortTitleFromLsdb(const char *titleId);

int plusUploadSaveDataEx(const PlusSaveAppTarget *target, int reserved, SceUInt64 dataLimit,
			 int skipPrecheck, bool cleanWorkAfter, bool *outArchiveCreated,
			 paf::string *outArchivePath, SceUInt64 *outArchiveSize,
			 DaProgressCallback archiveCb, void *archiveUserData,
			 PlusTransferProgressCb uploadCb, void *uploadUserData,
			 bool *outCorrupted);
int plusUploadSaveData(const PlusSaveAppTarget *target, int reserved, SceUInt64 dataLimit,
		       int skipPrecheck, DaProgressCallback archiveCb, void *archiveUserData,
		       PlusTransferProgressCb uploadCb, void *uploadUserData,
		       bool *outCorrupted);

int plusDownloadSaveData(const char *titleId, int reserved, SceUInt64 dataLimit,
			 DaProgressCallback extractCb, void *extractUserData,
			 PlusTransferProgressCb downloadCb, void *downloadUserData,
			 bool *outCorrupted);

int plusDownloadIconToCache(const char *titleId, paf::string &outIconPath,
			    paf::job::JobItem *jobItem, bool *outCorrupted);

int plusLoadTelephonyUtil(void);
int plusUnloadTelephonyUtil(void);
int plusResetTelephonyDataUsage(void);
SceUInt64 plusGetLastRequiredSpace(void);

int plusGetParentDirFromParamSfo(const char *mountPoint, paf::string *outParentDir, bool verifySpsfo);
int plusRestoreLocalBackup(const char *titleId, DaProgressCallback extractCb, void *extractUserData,
			   bool *outCorrupted);

#endif /* ONLINE_STORAGE_PLUS_SAVEDATA_EXEC_H */
