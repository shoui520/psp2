/*
 * SceGameDataPlugin: SceBackupRestore wrapper for Vita/PSP/PSM backup & restore
 * (0x8105a054..0x8105d8b0).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <module/module.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"
#include "plus_file_copy.h"

typedef paf::map<uint32_t, LsdbValue> LsdbMap;
extern int32_t gamedataGetAppInfo(const char *titleId,
				  paf::common::SharedPtr<LsdbMap> &outMap);

static const char *lsdbGetString(const LsdbValue &val)
{
	return (val.type == 1 && val.text != NULL) ? val.text->c_str() : "";
}

extern "C" {
int32_t sceAppMgrGetUserDirPath(int32_t type, char *path, SceSize size);
int32_t SceBackupRestore_1050BE90(uint64_t *freeSpace, int32_t *available);
int32_t SceBackupRestore_977D47A2(void *whiteList, int32_t parentId, const char *name,
				  int32_t reserved, uint64_t totalSize,
				  const uint64_t *storageInfo, bool *hasIoError,
				  const char *additionalInf, bool checkModel, bool checkPfs);
int32_t SceBackupRestore_1E7AC3F7(int32_t parentId, void **entries, int32_t *num, bool checkModel);
int32_t SceBackupRestore_8952E4A4(int32_t parentId, const char *name, void *whiteList,
				  const char *from, const char *to, bool checkModel);
int32_t SceBackupRestore_156A9E66(int32_t unused);
int32_t SceBackupRestore_B5A23A25(int32_t unused);
int32_t SceBackupRestore_28A22272(int32_t unused);
int32_t SceBackupRestore_A5FFD987(int32_t unused);
int32_t SceBackupRestore_89E6220D(float *progress);
int32_t SceBackupRestore_FAE75E6C(float *progress);
}

extern void gamedataSetBackupStage(int32_t stage);
extern bool gamedataDirExists(const char *path);

struct BackupTargetEntry {
	const char *path;
	const char *imagePath;
	const uint32_t *dirModes;
	uint32_t reserved;
	void *skipList;
	void *psidBoundList;
	int32_t enabled;
	int32_t (*fpBefore)(bool *abort);
	int32_t (*fpFinal)(bool *abort, int32_t result);
	int32_t (*fpRestoreBefore)(int32_t attr);
	int32_t (*fpRestoreFinal)(int32_t attr, int32_t result);
};
typedef char BackupTargetEntrySize[sizeof(BackupTargetEntry) == 0x2C ? 1 : -1];

struct BackupTargetList {
	BackupTargetEntry **items;
};

struct BackupImageInfoEntry {
	char name[64];
	uint64_t imageSize;
	uint64_t fwVersion;
	uint64_t totalSize;
	uint64_t storageInfo[4];
	char title[192];
	int32_t reserved;
	SceDateTime updated;
	int32_t reservedEnd;
};
typedef char BackupImageInfoEntrySize[sizeof(BackupImageInfoEntry) == 0x150 ? 1 : -1];

static bool s_backupCanceled = false;
static paf::Module *s_bxceModule = NULL;
static paf::Module *s_backupRestoreModule = NULL;
static uint64_t s_completedSize = 0;
static uint64_t s_currentSize = 0;
static bool s_backupActive = false;
static float s_maxProgress = 0.0f;

static int32_t gamedataBackupRunTargets(int32_t category, int32_t parentId,
					const char **srcPaths, const char **dstPaths,
					uint64_t totalSize, const bool *checkPfs)
{
	if (s_backupCanceled)
		return (int32_t)0x80104806;

	uint64_t hostFree = 0;
	int32_t isFat32 = 0;
	int32_t ret = SceBackupRestore_1050BE90(&hostFree, &isFat32);
	if (ret != 0)
		return ret;

	if (isFat32 != 0 && totalSize > 0x100000000ULL)
		return (int32_t)0x80104812;

	s_currentSize = totalSize;

	BackupTargetEntry targets[9];
	BackupTargetEntry *targetPtrs[10];
	sce_paf_memset(targets, 0, sizeof(targets));
	sce_paf_memset(targetPtrs, 0, sizeof(targetPtrs));

	const char *name = NULL;
	switch (category) {
	case 0:
		name = "app";
		break;
	case 1:
		name = "patch";
		break;
	case 2:
		name = "addcont";
		break;
	case 3:
		name = "savedata";
		break;
	case 4:
		name = "appmeta";
		break;
	case 5:
	case 8:
		name = "license";
		break;
	case 6:
		name = "game";
		break;
	default:
		break;
	}

	for (int32_t i = 0; i < 9; i++) {
		if (srcPaths[i] == NULL || dstPaths[i] == NULL)
			break;
		targets[i].path = srcPaths[i];
		targets[i].imagePath = dstPaths[i];
		targets[i].enabled = 1;
		targetPtrs[i] = &targets[i];
	}

	uint64_t storageInfo[4];
	storageInfo[0] = totalSize;
	storageInfo[1] = 0;
	storageInfo[2] = 0;
	storageInfo[3] = 0;

	BackupTargetList whiteList;
	whiteList.items = targetPtrs;
	bool hasIoError = false;

	s_backupActive = true;
	ret = SceBackupRestore_977D47A2(&whiteList, parentId, name, 0, totalSize,
					storageInfo, &hasIoError, NULL, false, *checkPfs);
	s_backupActive = false;
	return ret;
}

int32_t gamedataBackupVitaApp(const char *titleId, int32_t parentId, bool savedataOnly)
{
	gamedataSetBackupStage(0);
	paf::LocalFileStat st;
	s_backupCanceled = false;
	s_completedSize = 0;
	s_currentSize = 0;

	paf::common::SharedPtr<LsdbMap> appInfo(new LsdbMap());
	int32_t ret = gamedataGetAppInfo(titleId, appInfo);
	if (ret < 0)
		return ret;

	gamedataSetBackupStage(1);
	const char *savedataDir = lsdbGetString((*appInfo)[LsdbKeyHash("INSTALL_DIR_SAVEDATA")]);
	if (savedataDir != NULL) {
		if (plusCheckTitleId(savedataDir) < 0)
			return (int32_t)0x8010482B;

		char userDir[32];
		ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret < 0)
			return ret;

		paf::string srcPath = paf::string(userDir) + paf::string("/savedata/") + savedataDir;
		paf::string dstPath = paf::string("ux0:temp/game") + "/" + paf::string(titleId) +
				      paf::string("/savedata/") + savedataDir;
		if (paf::LocalFile::Getstat(srcPath.c_str(), &st) == 0) {
			uint64_t dirSize = 0;
			gamedataCalcDirSize(srcPath.c_str(), &dirSize, NULL, NULL, 0, 1024);
			const char *srcs[10];
			const char *dsts[10];
			srcs[0] = srcPath.c_str();
			srcs[1] = NULL;
			dsts[0] = dstPath.c_str();
			dsts[1] = NULL;
			bool checkPfs = true;
			ret = gamedataBackupRunTargets(3, parentId, srcs, dsts, dirSize, &checkPfs);
			if (ret < 0)
				return ret;
			s_completedSize += dirSize;
		}
	}

	if (savedataOnly)
		return ret;

	gamedataSetBackupStage(2);
	const char *orgPath = lsdbGetString((*appInfo)[LsdbKeyHash("_org_path")]);
	if (orgPath != NULL) {
		if (sce_paf_strncmp(orgPath, "gro0:", sce_paf_strlen("gro0:")) != 0) {
			if (plusCheckPathPrefix(orgPath, "ux0:app/") < 0)
				return (int32_t)0x8010482A;

			uint64_t dirSize = 0;
			paf::string srcPath(orgPath);
			paf::string dstPath = paf::string("ux0:temp/game") + "/" +
					      paf::string(titleId) + paf::string("/app/") + titleId;
			gamedataCalcDirSize(srcPath.c_str(), &dirSize, NULL, NULL, 0, 1024);
			const char *srcs[10];
			const char *dsts[10];
			srcs[0] = srcPath.c_str();
			srcs[1] = NULL;
			dsts[0] = dstPath.c_str();
			dsts[1] = NULL;
			bool checkPfs = true;
			ret = gamedataBackupRunTargets(0, parentId, srcs, dsts, dirSize, &checkPfs);
			if (ret < 0)
				return ret;
			s_completedSize += dirSize;
		}
	}

	gamedataSetBackupStage(3);
	{
		paf::string srcPath = paf::string("ux0:patch") + "/" + paf::string(titleId);
		paf::string dstPath = paf::string("ux0:temp/game") + "/" + paf::string(titleId) +
				      paf::string("/patch/") + titleId;
		if (paf::LocalFile::Getstat(srcPath.c_str(), &st) == 0) {
			uint64_t dirSize = 0;
			gamedataCalcDirSize(srcPath.c_str(), &dirSize, NULL, NULL, 0, 1024);
			const char *srcs[10];
			const char *dsts[10];
			srcs[0] = srcPath.c_str();
			srcs[1] = NULL;
			dsts[0] = dstPath.c_str();
			dsts[1] = NULL;
			bool checkPfs = true;
			ret = gamedataBackupRunTargets(1, parentId, srcs, dsts, dirSize, &checkPfs);
			if (ret < 0)
				return ret;
			s_completedSize += dirSize;
		}
	}

	gamedataSetBackupStage(4);
	uint32_t addcontKeys[8];
	addcontKeys[0] = LsdbKeyHash("INSTALL_DIR_ADDCONT");
	addcontKeys[1] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_1");
	addcontKeys[2] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_2");
	addcontKeys[3] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_3");
	addcontKeys[4] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_4");
	addcontKeys[5] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_5");
	addcontKeys[6] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_6");
	addcontKeys[7] = LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_7");

	{
		paf::string srcArr[9];
		paf::string dstArr[9];
		const char *srcs[10];
		const char *dsts[10];
		uint64_t totalAddcont = 0;
		int32_t count = 0;

		for (int32_t i = 0; i < 8; i++) {
			const char *dir = lsdbGetString((*appInfo)[addcontKeys[i]]);
			if (dir != NULL && dir[0] != '\0') {
				if (plusCheckTitleId(dir) < 0)
					return (int32_t)0x8010482B;
				srcArr[count] = paf::string("ux0:addcont") + "/" + paf::string(dir);
				if (paf::LocalFile::Getstat(srcArr[count].c_str(), &st) == 0) {
					uint64_t sz = 0;
					gamedataCalcDirSize(srcArr[count].c_str(), &sz, NULL, NULL, 0, 1024);
					totalAddcont += sz;
					dstArr[count] = paf::string("ux0:temp/game") + "/" +
							paf::string(titleId) + paf::string("/addcont/") + dir;
					srcs[count] = srcArr[count].c_str();
					dsts[count] = dstArr[count].c_str();
					count++;
				}
			}
		}
		if (count > 0) {
			srcs[count] = NULL;
			dsts[count] = NULL;
			bool checkPfs = true;
			ret = gamedataBackupRunTargets(2, parentId, srcs, dsts, totalAddcont, &checkPfs);
			if (ret < 0)
				return ret;
		}
		s_completedSize += totalAddcont;
	}

	gamedataSetBackupStage(5);
	{
		paf::string srcArr[9];
		paf::string dstArr[9];
		const char *srcs[10];
		const char *dsts[10];
		uint64_t totalLic = 0;
		int32_t count = 0;

		srcArr[0] = paf::string("ux0:license/app") + "/" + paf::string(titleId);
		if (paf::LocalFile::Getstat(srcArr[0].c_str(), &st) == 0) {
			uint64_t sz = 0;
			gamedataCalcDirSize(srcArr[0].c_str(), &sz, NULL, NULL, 0, 1024);
			totalLic = sz;
			dstArr[0] = paf::string("ux0:temp/game") + "/" + paf::string(titleId) +
				    paf::string("/license/app/") + titleId;
			srcs[0] = srcArr[0].c_str();
			dsts[0] = dstArr[0].c_str();
			count = 1;
		}

		for (int32_t i = 0; i < 8; i++) {
			const char *dir = lsdbGetString((*appInfo)[addcontKeys[i]]);
			if (dir != NULL && dir[0] != '\0') {
				if (plusCheckTitleId(dir) < 0)
					return (int32_t)0x8010482B;
				srcArr[count] = paf::string("ux0:license/addcont") + "/" + paf::string(dir);
				if (paf::LocalFile::Getstat(srcArr[count].c_str(), &st) == 0) {
					uint64_t sz = 0;
					gamedataCalcDirSize(srcArr[count].c_str(), &sz, NULL, NULL, 0, 1024);
					totalLic += sz;
					dstArr[count] = paf::string("ux0:temp/game") + "/" +
							paf::string(titleId) + paf::string("/license/addcont/") + dir;
					srcs[count] = srcArr[count].c_str();
					dsts[count] = dstArr[count].c_str();
					count++;
				}
			}
		}

		if (count > 0) {
			srcs[count] = NULL;
			dsts[count] = NULL;
			bool checkPfs = false;
			ret = gamedataBackupRunTargets(5, parentId, srcs, dsts, totalLic, &checkPfs);
			if (ret < 0)
				return ret;
		}
		s_completedSize += totalLic;
	}

	gamedataSetBackupStage(6);
	{
		paf::string srcPath = paf::string("ux0:appmeta") + "/" + paf::string(titleId);
		paf::string dstPath = paf::string("ux0:temp/game") + "/" + paf::string(titleId) +
				      paf::string("/appmeta/") + titleId;
		if (paf::LocalFile::Getstat(srcPath.c_str(), &st) == 0) {
			uint64_t dirSize = 0;
			gamedataCalcDirSize(srcPath.c_str(), &dirSize, NULL, NULL, 0, 1024);
			const char *srcs[10];
			const char *dsts[10];
			srcs[0] = srcPath.c_str();
			srcs[1] = NULL;
			dsts[0] = dstPath.c_str();
			dsts[1] = NULL;
			bool checkPfs = true;
			ret = gamedataBackupRunTargets(4, parentId, srcs, dsts, dirSize, &checkPfs);
			if (ret < 0)
				return ret;
			s_completedSize += dirSize;
		}
	}

	return ret;
}

int32_t gamedataBackupPspGame(const char *titleId, int32_t parentId)
{
	gamedataSetBackupStage(0);
	paf::LocalFileStat st;
	(void)st;
	s_backupCanceled = false;
	s_completedSize = 0;
	s_currentSize = 0;

	paf::common::SharedPtr<LsdbMap> appInfo(new LsdbMap());
	const char *extraDir = NULL;
	if (gamedataGetAppInfo(titleId, appInfo) >= 0) {
		extraDir = lsdbGetString((*appInfo)[0x924BC88Du]);
		if (extraDir != NULL && extraDir[0] != '\0' && plusCheckTitleId(extraDir) < 0)
			return (int32_t)0x8010482B;
	}

	gamedataSetBackupStage(2);
	uint64_t dirSize = 0;
	const char *srcs[10];
	const char *dsts[10];
	int32_t ret = 0;

	{
		paf::string srcArr[9];
		paf::string dstArr[9];

		srcArr[0] = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(titleId);
		if (plusCheckPathPrefix(srcArr[0].c_str(), "ux0:pspemu/PSP/GAME/") < 0)
			return (int32_t)0x8010482A;

		dstArr[0] = paf::string("ux0:pspemu/temp/game") + paf::string("/PSP/GAME/") + titleId;
		srcs[0] = srcArr[0].c_str();
		dsts[0] = dstArr[0].c_str();
		gamedataCalcDirSize(srcArr[0].c_str(), &dirSize, NULL, NULL, 0, 1024);

		int32_t count = 1;
		uint64_t totalSize = dirSize;
		if (extraDir != NULL && extraDir[0] != '\0' &&
		    sce_paf_strncmp(titleId, extraDir, 13) != 0) {
			srcArr[1] = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(extraDir);
			dstArr[1] = paf::string("ux0:pspemu/temp/game") + paf::string("/PSP/GAME/") + extraDir;
			srcs[1] = srcArr[1].c_str();
			dsts[1] = dstArr[1].c_str();
			gamedataCalcDirSize(srcArr[1].c_str(), &dirSize, NULL, NULL, 0, 1024);
			count = 2;
			totalSize += dirSize;
		}

		srcs[count] = NULL;
		dsts[count] = NULL;
		bool checkPfs = false;
		ret = gamedataBackupRunTargets(6, parentId, srcs, dsts, totalSize, &checkPfs);
		if (ret < 0)
			return ret;
		s_completedSize += totalSize;
	}

	gamedataSetBackupStage(5);
	if (gamedataDirExists("ux0:temp/game/license")) {
		paf::string srcPath("ux0:temp/game/license");
		paf::string dstPath = paf::string("ux0:pspemu/temp/game") + paf::string("/PSP/LICENSE");
		uint64_t licSize = 0;
		gamedataCalcDirSize(srcPath.c_str(), &licSize, NULL, NULL, 0, 1024);
		srcs[0] = srcPath.c_str();
		srcs[1] = NULL;
		dsts[0] = dstPath.c_str();
		dsts[1] = NULL;
		bool checkPfs = false;
		ret = gamedataBackupRunTargets(8, parentId, srcs, dsts, licSize, &checkPfs);
		if (ret < 0)
			return ret;
		s_completedSize += licSize;
	}

	return ret;
}

int32_t gamedataBackupPsmApp(const char *titleId, int32_t parentId)
{
	gamedataSetBackupStage(0);
	paf::LocalFileStat st;
	(void)st;
	s_backupCanceled = false;
	s_completedSize = 0;
	s_currentSize = 0;

	paf::common::SharedPtr<LsdbMap> appInfo(new LsdbMap());
	int32_t ret = gamedataGetAppInfo(titleId, appInfo);
	if (ret < 0)
		return ret;

	gamedataSetBackupStage(2);
	uint64_t dirSize = 0;
	paf::string srcPath = paf::string("ux0:psm") + "/" + paf::string(titleId);
	paf::string dstPath = paf::string("ux0:temp/game") + "/" + paf::string(titleId);
	gamedataCalcDirSize(srcPath.c_str(), &dirSize, NULL, NULL, 0, 1024);

	const char *srcs[10];
	const char *dsts[10];
	srcs[0] = srcPath.c_str();
	srcs[1] = NULL;
	dsts[0] = dstPath.c_str();
	dsts[1] = NULL;
	bool checkPfs = false;
	ret = gamedataBackupRunTargets(0, parentId, srcs, dsts, dirSize, &checkPfs);
	if (ret >= 0)
		s_completedSize += dirSize;
	return ret;
}

int32_t gamedataCancelBackup(bool isUserCancel)
{
	s_backupCanceled = true;
	if (!s_backupActive)
		return 0;
	if (isUserCancel)
		return SceBackupRestore_156A9E66(0);
	return SceBackupRestore_B5A23A25(0);
}

int32_t gamedataRestoreBackup(int32_t parentId, int32_t unused1, int32_t unused2, int32_t unused3,
			      const char *imagePath, const char *fromPrefix, const char *toPrefix,
			      bool savedataOnly)
{
	(void)unused1;
	(void)unused2;
	(void)unused3;

	s_completedSize = 0;
	s_currentSize = 0;
	s_backupCanceled = false;

	BackupTargetEntry target;
	sce_paf_memset(&target, 0, sizeof(target));
	target.imagePath = imagePath;
	target.enabled = 1;

	BackupTargetEntry *targetPtrs[2];
	targetPtrs[0] = &target;
	targetPtrs[1] = NULL;

	BackupTargetList whiteList;
	whiteList.items = targetPtrs;

	BackupImageInfoEntry *entries = NULL;
	int32_t numEntries = 0;
	int32_t ret = SceBackupRestore_1E7AC3F7(parentId, (void **)&entries, &numEntries, false);
	if (ret != 0)
		return ret;

	if (numEntries <= 0) {
		sce_paf_free(entries);
		return (int32_t)0x80104813;
	}

	for (int32_t i = 0; i < numEntries; i++) {
		if (s_backupCanceled) {
			ret = (int32_t)0x80104806;
			break;
		}
		if (savedataOnly) {
			if (sce_paf_strncmp(entries[i].name, "savedata", sce_paf_strlen("savedata")) != 0)
				continue;
		}
		s_currentSize = entries[i].imageSize;
		s_backupActive = true;
		ret = SceBackupRestore_8952E4A4(parentId, entries[i].name, &whiteList,
						fromPrefix, toPrefix, false);
		s_backupActive = false;
		if (ret != 0)
			break;
		s_completedSize += entries[i].imageSize;
	}

	sce_paf_free(entries);
	return ret;
}

int32_t gamedataCancelRestore(bool isUserCancel)
{
	s_backupCanceled = true;
	if (!s_backupActive)
		return 0;
	if (isUserCancel)
		return SceBackupRestore_28A22272(0);
	return SceBackupRestore_A5FFD987(0);
}

float gamedataGetBackupProgress(uint64_t totalSize)
{
	if (totalSize == 0)
		return 0.0f;

	float curProgress = 0.0f;
	if (!s_backupActive || SceBackupRestore_89E6220D(&curProgress) != 0)
		curProgress = 0.0f;

	float completed = (float)s_completedSize;
	float current = (float)s_currentSize;
	float pct = (completed + current * curProgress) * 100.0f / (float)totalSize;
	if (pct < s_maxProgress)
		pct = s_maxProgress;
	s_maxProgress = pct;
	return pct * 0.99f;
}

float gamedataGetRestoreProgress(uint64_t totalSize)
{
	if (totalSize == 0)
		return 0.0f;

	float curProgress = 0.0f;
	if (!s_backupActive || SceBackupRestore_FAE75E6C(&curProgress) != 0)
		curProgress = 0.0f;

	float completed = (float)s_completedSize;
	float current = (float)s_currentSize;
	return ((completed + current * curProgress) * 100.0f / (float)totalSize) * 0.99f;
}

void gamedataResetBackupProgress(void)
{
	s_completedSize = 0;
	s_currentSize = 0;
	s_maxProgress = 0.0f;
}

int32_t gamedataGetBackupTotalSize(int32_t parentId, uint64_t *outTotalSize,
				   uint64_t *outImageSize)
{
	BackupImageInfoEntry *entries = NULL;
	int32_t numEntries = 0;
	int32_t ret = SceBackupRestore_1E7AC3F7(parentId, (void **)&entries, &numEntries, false);
	if (ret != 0)
		return ret;

	for (int32_t i = 0; i < numEntries; i++) {
		*outTotalSize += entries[i].storageInfo[0];
		*outImageSize += entries[i].imageSize;
	}
	sce_paf_free(entries);
	return 0;
}

int32_t gamedataLoadBackupRestoreModules(void)
{
	s_bxceModule = new paf::Module("vs0:sys/external/bXCe.suprx", NULL, 0, NULL);
	if (s_bxceModule == NULL)
		return (int32_t)0x80104802;
	s_backupRestoreModule = new paf::Module("vs0:vsh/common/backup_restore.suprx", NULL, 0, NULL);
	if (s_backupRestoreModule == NULL)
		return (int32_t)0x80104802;
	return 0;
}

int32_t gamedataUnloadBackupRestoreModules(void)
{
	if (s_backupRestoreModule != NULL) {
		delete s_backupRestoreModule;
		s_backupRestoreModule = NULL;
	}
	if (s_bxceModule != NULL) {
		delete s_bxceModule;
		s_bxceModule = NULL;
	}
	return 0;
}
