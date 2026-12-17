#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <module/module.h>
#include <rtc/rtc.h>
#include <thread/mutex.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>

#define SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL 0x80000024u

struct ScePromoterUtilityImportParams {
	char path[0x80];
	char titleid[0x0C];
	int32_t type;
	uint32_t attribute;
	uint8_t reserved[0x1C];
};
typedef char ScePromoterUtilityImportParamsSize[sizeof(ScePromoterUtilityImportParams) == 0xB0 ? 1 : -1];

struct NpDrmPkgInfo {
	uint32_t type;
	uint32_t contentType;
	uint32_t reserved[8];
	char contentId[0x30];
	char titleId[0x20];
};
typedef char NpDrmPkgInfoSize[sizeof(NpDrmPkgInfo) == 0x78 ? 1 : -1];

struct MtpStorageSizeInfo {
	uint64_t maxCapacity;
	uint64_t freeSpace;
	uint8_t reserved[0x0C];
};

struct MtpParsedObjectMetadata {
	uint32_t ohfiParent;
	uint32_t index;
	uint32_t ohfi;
	int64_t size;
	paf::string title;
	paf::string savedataTitle;
	paf::string detail;
	paf::string titleId;
	paf::string dirName;
	paf::string dateCreated;
	paf::string dateUpdated;
	int32_t itemType;
	int32_t attribute;
	int32_t freeSize;
	char sealFileName[4];
};

typedef void (*MtpXmlEntryCallback)(const void *parsed, void *userData);

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
int32_t sceSysmoduleLoadModuleInternal(uint32_t id);
int32_t sceSysmoduleUnloadModuleInternal(uint32_t id);
int32_t scePromoterUtilityInit(void);
int32_t scePromoterUtilityExit(void);
int32_t scePromoterUtilityDeletePkg(const char *titleId);
int32_t scePromoterUtilityPromotePkgWithRif(const char *path, int32_t sync);
int32_t scePromoterUtilityPromoteImport(const ScePromoterUtilityImportParams *params);
int32_t ScePromoterUtil_FDCCBE33(const char *path);
int32_t sceAppMgrGetUserDirPath(int32_t type, char *outPath, SceSize bufSize);
int32_t sceNpDrmInstallGetPkgInfo(NpDrmPkgInfo *outInfo, const void *buf, uint32_t size);
int32_t SceNpKdc_26F8A1B9(uint32_t size, void *buf);
int32_t SceNpKdc_06CB1007(void);
int32_t SceNpKdc_A1441E8C(const char *contentId, void *buf, uint32_t bufSize,
			  uint32_t *outSize, int32_t *outA, int32_t *outB);
int32_t SceLibKernel_93A6570E(void *outReq);
int32_t SceLibKernel_E088B0D0(const void *resp);
int32_t sceNpDrmPresetRifProvisionalFlag(void *rifBuf);
int32_t vshRtcGetCurrentSecureTick(uint64_t *tick);
int32_t plusRemoveAutoUploadAppEntry(const char *titleId, uint8_t *outCorrupted);
int32_t plusRemoveAutoUploadAppEntryForUser(const char *titleId, int32_t userId, uint8_t *outCorrupted);
int32_t plusRemoveAutoUploadSavedataEntry(const char *titleId, uint8_t *outCorrupted);
int32_t plusRemoveAutoUploadSavedataEntryForUser(const char *titleId, int32_t userId);
}

extern int plusGetDeviceSpace(const char *device, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);

/* Internal module helpers */
extern int32_t gamedataDeletePathRecursive(const char *path);
extern int32_t gamedataRenameAndDelete(const char *path);
extern int32_t gamedataCheckUx0TempSpace(uint64_t *outShortage);
extern int32_t gamedataGetAppInfo(const char *titleId,
				  paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > &outMap);
extern int32_t gamedataGetAppInfoByContentId(const char *contentId,
					     paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > &outMap);
extern int32_t gamedataRemoveInvalidFilesInDir(const char *path);
extern int32_t gamedataSyncPsmDrmKdc(void);
extern int32_t gamedataIsHostVersionSupported(void);
extern int32_t plusCheckTitleId(const char *titleId);
extern int32_t gamedataCheckAddcontInstalled(const char *titleId, int32_t *outCount);
extern int32_t gamedataReadLocalSfo(const char *path, int32_t type, LocalSfoInfo *outInfo);
extern int32_t gamedataParseLocalSfoBuffer(const char *titleId, int32_t type,
					   const void *buf, uint32_t size, LocalSfoInfo *outInfo);
extern int32_t gamedataVmcGetEntryCount(void *vmcHandle, uint32_t *outFreeBytes, uint32_t *outMaxBytes);
extern int32_t gamedataVmcWriteSave(void *vmcHandle, const char *saveName,
				    const void *data, uint32_t size);
extern int32_t gamedataPsvLoadAndVerify(void *buf, uint32_t bufSize,
					void **outData, uint32_t *outSize, const char *path);
extern int32_t gamedataPsvEncodeSaveName(const char *src, char *dst, uint32_t dstSize);

/* MTP helpers */
extern int32_t gamedataMtpListObjects(uint32_t category, uint32_t parentHandle,
				      MtpXmlEntryCallback cb, void *userData);
extern int32_t gamedataMtpImportObject(uint32_t objHandle, const char *dstPath);
extern int32_t gamedataMtpGetObjectInfo(int32_t storageType, const char *path, uint32_t pathLen,
					MtpObjectInfo *outInfo);
extern int32_t gamedataMtpGetStorageSize(uint32_t storageType, void *outInfo);
extern int32_t gamedataMtpReadObject(uint32_t handle, uint64_t offset, uint32_t size, void *buf);
extern int32_t gamedataMtpInstallPkgStream(uint32_t objHandle, const char *dstPath, uint64_t totalSize);
extern int32_t gamedataMtpCancelPkgStream(void);
extern void gamedataMtpResetPkgCancel(void);
extern int32_t gamedataMtpCheckSameObject(uint32_t storageType, uint32_t objHandle,
					  void *outA, void *outB);
extern int32_t gamedataMtpCancelActiveTx(void);
extern int32_t gamedataMtpDeleteObject(uint32_t handle);
extern float gamedataMtpGetProgress(uint64_t totalSize);
extern float gamedataMtpGetPkgProgress(void);
extern int32_t gamedataMtpResetProgress(void);

/* Export engine helpers */
extern void gamedataExportSetCanceled(void);
extern int32_t gamedataExportPspGame(const char *titleId, uint64_t totalSize, bool isPs1);
extern int32_t gamedataExportPspSaveData(const char *dirName, uint64_t totalSize);
extern int32_t gamedataExportVitaApp(const char *titleId, uint64_t totalSize, bool savedataOnly);
extern int32_t gamedataExportPsmApp(const char *titleId, uint64_t totalSize);
extern int32_t gamedataExportPs1SaveData(void **vmcHandlePtr, const paf::string *saveName,
					 uint32_t parentOhfi, uint32_t dataSize,
					 uint64_t totalSize);
extern float gamedataExportGetProgress(void);
extern void gamedataExportResetProgress(void);

/* Static state (0x81125c90..0x81125cc0 & 0x81128968..0x811289b0) */
static paf::Module *s_npKdcModule = NULL;
static void *s_npKdcBuf = NULL;
static bool s_operateCanceled = false;
static uint64_t s_promoteDurationTicks = 0;
static bool s_isPromoting = false;
static uint64_t s_operateTotalSize = 0;
static float s_operateProgress = 0.0f;
static MtpHttpDownloader *s_httpDownloader = NULL;
static int32_t s_backupStage = 0;

static paf::wstring s_currentItemName;
static paf::thread::RMutex s_operateMutex("SceGameDataOperate", 0);

static void listPs1SavesCallback(const void *rawObj, void *userData);

/* 0x81068640 */
void gamedataSetBackupStage(int32_t stage)
{
	s_backupStage = stage;
}

/* 0x8106864c */
int32_t gamedataGetBackupStage(void)
{
	return s_backupStage;
}

/* 0x81068658 */
int32_t findTitleIdDirInPath(const paf::string *dirPath, paf::string *outTitleId)
{
	paf::Dir dir;
	paf::DirEnt entry;
	int32_t ret = dir.Open(dirPath->c_str());
	if (ret < 0) {
		dir.Close();
		return ret;
	}

	for (;;) {
		ret = dir.Read(&entry);
		if (ret < 0)
			break;
		if (entry.type == paf::DirEnt::Type_Dir && entry.name.c_str() != NULL) {
			const char *name = entry.name.c_str();
			int32_t i = 0;
			while (name[i] >= 'A' && name[i] <= 'Z') {
				i++;
				if (i >= 4) {
					int32_t j = 4;
					while (name[j] >= '0' && name[j] <= '9') {
						j++;
						if (j >= 9) {
							if (name[j] == '\0') {
								*outTitleId = entry.name;
								dir.Close();
								return ret;
							}
							break;
						}
					}
					break;
				}
			}
		}
	}

	dir.Close();
	return ret;
}

/* 0x8106875e */
int32_t gamedataDeleteLocalContent(int32_t category, const char *titleId)
{
	const char *baseDir = "ux0:pspemu/PSP/SAVEDATA";
	if (category == 5 || category == 7)
		baseDir = "ux0:pspemu/PSP/GAME";

	paf::string path = paf::string(baseDir) + "/" + paf::string(titleId);
	switch (category) {
	case 6:
		return gamedataRenameAndDelete(path.c_str());
	case 5:
	case 7: {
		AppInfoSClientG client;
		int32_t ret = client.Initialize();
		if (ret != 0)
			return ret;

		paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
			new paf::map<uint32_t, LsdbValue>());
		paf::string idStr(titleId);
		if (client.GetAppInfo(&idStr, &infoMap) != 0)
			return gamedataRenameAndDelete(path.c_str());

		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0) {
				ret = scePromoterUtilityDeletePkg(titleId);
				if (ret == 0) {
					plusRemoveAutoUploadSavedataEntryForUser(titleId, 0);
					uint8_t corrupted = 0;
					plusRemoveAutoUploadAppEntryForUser(titleId, 0, &corrupted);
				}
			}
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		return ret;
	}
	case 4:
	case 9: {
		int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0) {
				ret = scePromoterUtilityDeletePkg(titleId);
				if (ret == 0) {
					plusRemoveAutoUploadSavedataEntryForUser(titleId, 0);
					uint8_t corrupted = 0;
					plusRemoveAutoUploadAppEntryForUser(titleId, 0, &corrupted);
				}
			}
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		return ret;
	}
	default:
		return 0;
	}
}

/* 0x81068c30 */
static int32_t isLocalContentCorrupted(int32_t category, const char *titleId)
{
	paf::string path;
	int32_t sfoType;

	if (category == 5 || category == 7) {
		path = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(titleId);
		sfoType = 1;
	} else if (category == 6) {
		path = paf::string("ux0:pspemu/PSP/SAVEDATA") + "/" + paf::string(titleId);
		sfoType = 0;
	} else {
		return 0;
	}

	LocalSfoInfo *info = static_cast<LocalSfoInfo *>(sce_paf_malloc(sizeof(LocalSfoInfo)));
	if (info == NULL)
		return 1;

	sce_paf_memset(info, 0, sizeof(LocalSfoInfo));
	int32_t corrupted = 1;
	if (gamedataReadLocalSfo(path.c_str(), sfoType, info) == 0 && info->isCorrupted != 1)
		corrupted = 0;

	sce_paf_free(info);
	return corrupted;
}

/* 0x810690c8 */
int32_t gamedataHostExportContent(int32_t category, const GameDataSizeEntry *entry,
				  uint64_t *outShortage, bool savedataOnly)
{
	const char *titleId = entry->contentId.c_str();
	s_backupStage = 0;

	if (category != 6 && category != 5 && category != 7) {
		if (plusCheckTitleId(titleId) < 0)
			return (int32_t)0x8010482B;
	}

	if (isLocalContentCorrupted(category, titleId) != 0)
		return (int32_t)0x80104804;

	uint32_t storageType = 10;
	switch (category) {
	case 5:
	case 7:
		storageType = 13;
		break;
	case 6:
		storageType = 14;
		break;
	case 8:
		storageType = 17;
		break;
	default:
		break;
	}

	MtpStorageSizeInfo storageInfo;
	int32_t ret = gamedataMtpGetStorageSize(storageType, &storageInfo);
	if (ret < 0)
		return ret;

	if (s_operateCanceled)
		return (int32_t)0x80104806;

	int64_t remain = (int64_t)(storageInfo.freeSpace - (entry->size + 0x300000ULL));
	if (remain < 0) {
		*outShortage = (uint64_t)(-remain);
		return (int32_t)0x8010480A;
	}

	switch (category) {
	case 4:
		return gamedataExportVitaApp(titleId, entry->size, savedataOnly);
	case 5:
		return gamedataExportPspGame(titleId, entry->size, false);
	case 7:
		return gamedataExportPspGame(titleId, entry->size, true);
	case 6:
		return gamedataExportPspSaveData(titleId, entry->size);
	case 9:
		return gamedataExportPsmApp(titleId, entry->size);
	default:
		return ret;
	}
}

/* 0x81069224 */
int32_t gamedataHostExportPs1Save(const HostBackupItem *item, uint64_t *outShortage,
				  const paf::string *vmcPath,
				  const Ps1VmcTargetInfo *targetInfo, bool skipSpaceCheck)
{
	int64_t saveSize = (int64_t)((int32_t)item->itemType << 13);
	int32_t ret = gamedataCheckUx0TempSpace(outShortage);
	if (ret < 0)
		return ret;

	if (!skipSpaceCheck && targetInfo->freeSpace < (uint64_t)saveSize) {
		if (outShortage != NULL)
			*outShortage = (uint64_t)saveSize - targetInfo->freeSpace;
		return (int32_t)0x80104816;
	}

	if (s_operateCanceled)
		return (int32_t)0x80104806;

	void *vmcHandle = const_cast<char *>(vmcPath->c_str());
	return gamedataExportPs1SaveData(&vmcHandle, &item->dirName,
					 (uint32_t)targetInfo->storageType, (uint32_t)saveSize,
					 (uint64_t)saveSize);
}

/* 0x81069316 */
int32_t gamedataHostDeleteObject(int32_t unused, const uint32_t *handlePtr)
{
	(void)unused;
	return gamedataMtpDeleteObject(*handlePtr);
}

/* 0x81069320 */
static int32_t validateHostParamSfo(int32_t category, const HostImportSelectedItem *item)
{
	if (category != 4 && category != 5 && category != 7) {
		if (category == 6 && item->contentId.size() == 0)
			return (int32_t)0x80104804;
		return 0;
	}

	paf::string sfoPath = item->contentId + "/sce_sys/param.sfo";
	int32_t storageType = 10;
	int32_t sfoType = 3;
	switch (category) {
	case 5:
		storageType = 13;
		sfoType = 1;
		break;
	case 7:
		storageType = 16;
		sfoType = 1;
		break;
	case 9:
		storageType = 18;
		break;
	default:
		break;
	}

	MtpObjectInfo objInfo;
	int32_t ret = gamedataMtpGetObjectInfo(storageType, sfoPath.c_str(),
					       sfoPath.size() + 1, &objInfo);
	if (ret != 0)
		return ret;

	if (objInfo.size > 0x4000)
		return (int32_t)0x80104809;

	uint32_t bufSize = (uint32_t)objInfo.size;
	void *buf = sce_paf_malloc(bufSize);
	if (buf == NULL)
		return (int32_t)0x80104802;

	ret = gamedataMtpReadObject(objInfo.handle, 0, bufSize, buf);
	if (ret == 0) {
		LocalSfoInfo *info = static_cast<LocalSfoInfo *>(sce_paf_malloc(sizeof(LocalSfoInfo)));
		if (info != NULL) {
			sce_paf_memset(info, 0, sizeof(LocalSfoInfo));
			ret = gamedataParseLocalSfoBuffer(item->contentId.c_str(), sfoType,
							  buf, bufSize, info);
			if (ret == 0 && info->isCorrupted == 1)
				ret = (int32_t)0x80104804;
			sce_paf_free(info);
		} else {
			ret = (int32_t)0x80104802;
		}
	}

	sce_paf_free(buf);
	return ret;
}

/* 0x810697c0 */
static int32_t operateEnsureCleanLocalDir(const char *path)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path, &st) == 0) {
		int32_t ret = gamedataRenameAndDelete(path);
		if (ret < 0)
			return ret;
	}
	return paf::Dir::CreateRecursive(path, 6);
}

/* 0x81069888 */
static int32_t checkInstalledAppTypeForPatch(const char *titleId)
{
	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
		new paf::map<uint32_t, LsdbValue>());
	int32_t ret = gamedataGetAppInfo(titleId, infoMap);
	if (ret < 0)
		return ret;

	LsdbValue &locVal = (*infoMap)[0x9A9B3542u];
	const char *libLoc = (locVal.type == LSDB_VALUE_TEXT && locVal.text != NULL)
		? locVal.text->c_str() : "";
	if (libLoc == NULL)
		return (int32_t)0x80104807;

	if (sce_paf_strncmp(libLoc, "ux0:pspemu/PSP/GAME", sce_paf_strlen("ux0:pspemu/PSP/GAME")) == 0)
		return (int32_t)0x8010480C;

	if (sce_paf_strncmp(libLoc, "gro0:", sce_paf_strlen("gro0:")) == 0) {
		LsdbValue &attrVal = (*infoMap)[0x19FAFFCFu];
		int64_t attr = (attrVal.type == LSDB_VALUE_INTEGER) ? attrVal.integer : 0;
		if ((attr & 1) == 0)
			return (int32_t)0x8010480C;
	}

	return 0;
}

/* 0x81069b78 */
static int32_t movePathAndOptionalPromote(const char *src, const char *dst, bool promote)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(src, &st) != 0)
		return 0;

	if (paf::LocalFile::Getstat(dst, &st) == 0) {
		int32_t ret = gamedataDeletePathRecursive(dst);
		if (ret < 0)
			return ret;
	}

	int32_t ret = paf::LocalFile::RenameFile(src, dst);
	if (ret < 0)
		return ret;

	if (promote) {
		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0)
				ret = ScePromoterUtil_FDCCBE33(dst);
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	}

	return ret;
}

/* 0x81069cdc */
static int32_t fetchAndWriteRifFile(const char *contentId, const char *outPath,
				    int32_t *outA, int32_t *outB)
{
	int32_t err = 0;
	void *buf = sce_paf_malloc(0x200);
	if (buf == NULL)
		return (int32_t)0x80104802;

	uint32_t outSize = 0;
	err = SceNpKdc_A1441E8C(contentId, buf, 0x200, &outSize, outA, outB);
	if (err == 0) {
		err = sceNpDrmPresetRifProvisionalFlag(buf);
		if (err == 0) {
			paf::common::SharedPtr<paf::File> file =
				paf::LocalFile::Open(outPath, 0x602, 0x186, &err);
			if (err == 0 && file.get() != NULL) {
				err = file->Write(buf, outSize);
				file->Close();
			}
		}
	}

	sce_paf_free(buf);
	return err;
}

/* 0x81069e52 */
static int32_t promotePatchSubdirs(const char *patchRoot)
{
	paf::LocalFileStat st;
	int32_t ret = 0;

	for (int32_t i = 0; i < 100; i++) {
		if (s_operateCanceled)
			return (int32_t)0x80104806;

		char sub[0x10];
		sce_paf_snprintf(sub, sizeof(sub), "%02d", i);
		paf::string dirPath = paf::string(patchRoot) + "/" + paf::string(sub);

		ret = paf::LocalFile::Getstat(dirPath.c_str(), &st);
		if (ret == (int32_t)0x80AF5022)
			return 0;
		if (ret < 0)
			return ret;

		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0)
				ret = scePromoterUtilityPromotePkgWithRif(dirPath.c_str(), 1);
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret < 0)
			return ret;
	}

	return ret;
}

/* 0x8106a150 */
static int32_t importPkgContent(int32_t category, const char *tempDir,
				const HostImportSelectedItem *item,
				int32_t *outA, int32_t *outB)
{
	(void)category;
	paf::LocalFileStat st;
	if (s_operateCanceled) {
		gamedataDeletePathRecursive(tempDir);
		return (int32_t)0x80104806;
	}

	NpDrmPkgInfo pkgInfo;
	sce_paf_memset(&pkgInfo, 0, sizeof(pkgInfo));

	uint32_t objHandle = item->itemId;
	uint8_t *hdrBuf = new uint8_t[0x8000];
	if (hdrBuf == NULL)
		return (int32_t)0x80104802;

	sce_paf_memset(hdrBuf, 0, 0x8000);
	int32_t ret = gamedataMtpReadObject(objHandle, 0, 0x8000, hdrBuf);
	if (ret < 0) {
		delete[] hdrBuf;
		return ret;
	}

	ret = sceNpDrmInstallGetPkgInfo(&pkgInfo, hdrBuf, 0x8000);
	delete[] hdrBuf;
	if (ret < 0)
		return ret;

	if (pkgInfo.contentType == 22) {
		if (gamedataCheckAddcontInstalled(pkgInfo.titleId, NULL) == 0)
			return (int32_t)0x80104808;
	} else if (pkgInfo.contentType == 21) {
		if (checkInstalledAppTypeForPatch(pkgInfo.titleId) == (int32_t)0x8010480C)
			return (int32_t)0x8010480C;
	}

	paf::string pkgDir = paf::string(tempDir) + paf::string("/") + "sce_sys/package";
	if (paf::LocalFile::Getstat(pkgDir.c_str(), &st) != 0) {
		ret = paf::Dir::CreateRecursive(pkgDir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	int32_t sameRes = 0;
	uint64_t secureTick = 0;
	if (vshRtcGetCurrentSecureTick(&secureTick) != 0) {
		uint8_t req[48];
		uint8_t resp[304];
		ret = SceLibKernel_93A6570E(req);
		if (ret == 0) {
			ret = gamedataMtpCheckSameObject((uint32_t)(uintptr_t)req, 0x30, resp, &sameRes);
			if (ret >= 0) {
				ret = sameRes;
				if (sameRes >= 0)
					ret = SceLibKernel_E088B0D0(resp);
			}
		}
	} else {
		ret = 0;
	}
	if (ret < 0)
		return ret;

	if (pkgInfo.type != 3) {
		char hexHandle[16];
		sceClibMemset(hexHandle, 0, 10);
		sce_paf_snprintf(hexHandle, 10, "%08x", item->itemId);

		paf::string cachedRif =
			paf::string("ux0:temp/license") + paf::string("/") +
			paf::string(hexHandle) + paf::string("/") +
			"sce_sys/package/work.bin";

		bool hasCached = false;
		{
			paf::LocalFileStat rifSt;
			hasCached = (paf::LocalFile::Getstat(cachedRif.c_str(), &rifSt) == 0);
		}

		paf::string dstRif =
			paf::string(tempDir) + paf::string("/") + "sce_sys/package/work.bin";

		if (!hasCached || movePathAndOptionalPromote(cachedRif.c_str(), dstRif.c_str(), false) < 0) {
			ret = fetchAndWriteRifFile(pkgInfo.contentId, dstRif.c_str(), outA, outB);
			if (ret < 0)
				return ret;
		}
	}

	if (s_operateCanceled) {
		gamedataDeletePathRecursive(tempDir);
		return (int32_t)0x80104806;
	}

	paf::string patchDir = paf::string("ux0:temp/patch") + "/" + paf::string(pkgInfo.titleId);
	paf::string extractDir = paf::string(tempDir) + paf::string("/");
	ret = gamedataMtpInstallPkgStream(item->itemId, extractDir.c_str(), item->size);
	if (ret >= 0) {
		s_isPromoting = true;
		if (pkgInfo.contentType == 22) {
			int32_t moveRet = 0;
			paf::LocalFileStat impSt;
			if (paf::LocalFile::Getstat("ux0:content_manager/import", &impSt) != 0)
				moveRet = paf::Dir::CreateRecursive("ux0:content_manager/import", 6);
			if (moveRet >= 0) {
				char dstPath[0x80];
				for (int32_t i = 0; i < 100; i++) {
					sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%02d",
							 "ux0:content_manager/import", i);
					if (paf::LocalFile::Getstat(dstPath, &impSt) != 0) {
						moveRet = paf::LocalFile::RenameFile(tempDir, dstPath);
						break;
					}
				}
			}
			ret = moveRet;
		} else {
			ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
			if (ret == 0) {
				ret = scePromoterUtilityInit();
				if (ret == 0)
					ret = scePromoterUtilityPromotePkgWithRif(tempDir, 1);
			}
			scePromoterUtilityExit();
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
			if (ret >= 0)
				ret = promotePatchSubdirs(patchDir.c_str());
		}
		s_isPromoting = false;
	}

	gamedataDeletePathRecursive(tempDir);
	gamedataDeletePathRecursive(patchDir.c_str());
	return ret;
}

/* 0x8106b126 */
static int32_t importVitaApp(const HostImportSelectedItem *item, int32_t unused,
			     uint64_t imageSize, const char *tempDir, bool savedataOnly)
{
	(void)unused;
	s_operateTotalSize = imageSize;
	s_operateProgress = 0.0f;

	int32_t ret = gamedataRestoreBackup((int32_t)item->itemId, (int32_t)(uintptr_t)&s_operateProgress,
					    (int32_t)(imageSize & 0xFFFFFFFFu),
					    (int32_t)(imageSize >> 32),
					    tempDir, NULL, NULL, savedataOnly);
	if (ret < 0) {
		gamedataDeletePathRecursive(tempDir);
		return ret;
	}

	if (!savedataOnly) {
		ScePromoterUtilityImportParams params;
		sce_paf_memset(&params, 0, sizeof(params));
		params.type = 0;
		params.attribute = 1;
		sce_paf_snprintf(params.path, 0x7F, "%s/%s", tempDir, item->contentId.c_str());
		sce_paf_strncpy(params.titleid, item->contentId.c_str(), 0x0B);

		uint64_t startTick = 0;
		paf::rtc::GetCurrentTick(&startTick);
		s_isPromoting = true;
		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0)
				ret = scePromoterUtilityPromoteImport(&params);
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		uint64_t endTick = 0;
		paf::rtc::GetCurrentTick(&endTick);
		s_promoteDurationTicks += endTick - startTick;
		s_isPromoting = false;

		if (ret < 0) {
			gamedataDeletePathRecursive(tempDir);
			return ret;
		}
	} else {
		paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
			new paf::map<uint32_t, LsdbValue>());
		paf::string savedataRoot = paf::string(tempDir) + "/" + item->contentId + "/savedata/";
		paf::string foundTitleId("");

		ret = findTitleIdDirInPath(&savedataRoot, &foundTitleId);
		if (ret < 0)
			return ret;

		ret = gamedataGetAppInfoByContentId(foundTitleId.c_str(), infoMap);
		if (ret < 0) {
			if (ret == (int32_t)0x80104807)
				ret = (int32_t)0x80104814;
			return ret;
		}

		LsdbValue &titleVal = (*infoMap)[0x10954174u];
		const char *appTitleId = (titleVal.type == LSDB_VALUE_TEXT && titleVal.text != NULL)
			? titleVal.text->c_str() : "";
		if (appTitleId == NULL || appTitleId[0] == '\0')
			return (int32_t)0x80104814;

		char userDir[32];
		ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret < 0)
			return ret;

		paf::string srcPath =
			paf::string(tempDir) + "/" + item->contentId + "/savedata/" + foundTitleId;
		paf::string dstPath =
			paf::string(userDir) + "/" + paf::string(appTitleId);

		ret = movePathAndOptionalPromote(srcPath.c_str(), dstPath.c_str(), true);
		if (ret < 0) {
			gamedataDeletePathRecursive(tempDir);
			return ret;
		}
	}

	gamedataDeletePathRecursive(tempDir);
	uint8_t corrupted = 0;
	plusRemoveAutoUploadSavedataEntry(item->contentId.c_str(), &corrupted);
	corrupted = 0;
	plusRemoveAutoUploadAppEntry(item->contentId.c_str(), &corrupted);
	s_operateProgress = 100.0f;
	return 0;
}

/* 0x8106be6a */
static int32_t movePspSavedataToLocal(const HostImportSelectedItem *item, const char *tempDir)
{
	paf::string src = paf::string(tempDir) + "/" + item->contentId;
	paf::string dst = paf::string("ux0:pspemu/PSP/SAVEDATA") + "/" + item->contentId;
	return movePathAndOptionalPromote(src.c_str(), dst.c_str(), false);
}

/* 0x8106c218 */
static int32_t importPspSavedata(const HostImportSelectedItem *item, int32_t unused,
				 uint64_t size, const char *tempDir)
{
	(void)unused;
	s_operateTotalSize = size;
	s_operateProgress = 0.0f;

	int32_t ret = gamedataMtpImportObject(item->itemId, tempDir);
	if (ret < 0) {
		gamedataDeletePathRecursive(tempDir);
		return ret;
	}

	paf::LocalFileStat st;
	paf::string lowerSfo = paf::string(tempDir) + "/" + item->contentId + "/PARAM.sfo";
	if (paf::LocalFile::Getstat(lowerSfo.c_str(), &st) == 0) {
		paf::string tmpSfo = paf::string(tempDir) + "/" + item->contentId + "/_PARAM.SFO";
		paf::LocalFile::RenameFile(lowerSfo.c_str(), tmpSfo.c_str());
		paf::string upperSfo = paf::string(tempDir) + "/" + item->contentId + "/PARAM.SFO";
		paf::LocalFile::RenameFile(tmpSfo.c_str(), upperSfo.c_str());
	}

	paf::string itemDir = paf::string(tempDir) + "/" + item->contentId;
	gamedataRemoveInvalidFilesInDir(itemDir.c_str());

	ret = movePspSavedataToLocal(item, tempDir);
	gamedataDeletePathRecursive(tempDir);
	if (ret < 0)
		return ret;

	s_operateProgress = 100.0f;
	return 0;
}

/* 0x8106cc68 */
static int32_t importPs1Savedata(const HostImportSelectedItem *item, int32_t unused,
				 uint64_t size, const char *tempDir,
				 void *const *vmcHandlePtr)
{
	(void)unused;
	s_operateTotalSize = size;
	s_operateProgress = 0.0f;

	if (size > 0x20000)
		return (int32_t)0x80104809;

	paf::string filePath;
	void *dataPtr = NULL;
	uint32_t dataSize = 0;

	if (gamedataIsHostVersionSupported() != 0) {
		char encoded[64];
		gamedataPsvEncodeSaveName(item->subtitle.c_str(), encoded, sizeof(encoded));
		filePath = paf::string(tempDir) + "/" + paf::string(encoded) + ".PSV";
	} else {
		filePath = paf::string(tempDir) + "/" + item->subtitle;
	}

	int32_t ret = gamedataMtpImportObject(item->itemId, tempDir);
	if (ret < 0) {
		gamedataDeletePathRecursive(tempDir);
		return ret;
	}

	void *workBuf = sce_paf_malloc(0x20000);
	if (workBuf == NULL) {
		gamedataDeletePathRecursive(tempDir);
		return (int32_t)0x80104802;
	}

	ret = gamedataPsvLoadAndVerify(workBuf, 0x20000, &dataPtr, &dataSize, filePath.c_str());
	if (ret >= 0)
		ret = gamedataVmcWriteSave(*vmcHandlePtr, item->subtitle.c_str(), dataPtr, dataSize);

	sce_paf_free(workBuf);
	gamedataDeletePathRecursive(tempDir);
	if (ret < 0)
		return ret;

	s_operateProgress = 100.0f;
	return 0;
}

/* 0x8106d1e4 */
int32_t gamedataHostImportContent(int32_t category, const HostImportSelectedItem *item,
				  uint64_t *outShortage, void *const *vmcHandlePtr,
				  bool skipVmcSpaceCheck, bool savedataOnly)
{
	if (s_operateCanceled)
		return (int32_t)0x80104806;

	s_operateCanceled = false;

	const char *tempDir = "ux0:temp/game";
	if (category == 1 || category == 5 || category == 7 || category == 6 || category == 8)
		tempDir = "ux0:pspemu/temp/game";

	MtpStorageSizeInfo storageInfo;
	int32_t ret = gamedataMtpGetStorageSize(10, &storageInfo);
	if (ret < 0)
		return ret;

	if (item->contentId.size() == 0 || validateHostParamSfo(category, item) != 0)
		return (int32_t)0x80104804;

	uint64_t maxSpace = 0;
	uint64_t freeSpace = 0;
	ret = plusGetDeviceSpace("ux0:", &maxSpace, &freeSpace);
	if (ret < 0)
		return ret;

	if (s_operateCanceled)
		return (int32_t)0x80104806;

	uint64_t totalSize = 0;
	uint64_t imageSize = 0;
	if (category == 4 || category == 5 || category == 7 || category == 9) {
		ret = gamedataGetBackupTotalSize((int32_t)item->itemId, &totalSize, &imageSize);
		if (ret < 0)
			return ret;
	} else {
		totalSize = item->size;
	}

	uint64_t requiredSpace = 0;
	if (category == 8)
		requiredSpace = 0x40000;

	if (requiredSpace > freeSpace) {
		if (outShortage != NULL)
			*outShortage = requiredSpace - freeSpace;
		return (int32_t)0x8010480A;
	}

	if (category == 8 && !skipVmcSpaceCheck) {
		uint32_t vmcFree = 0;
		uint32_t vmcMax = 0;
		ret = gamedataVmcGetEntryCount(*vmcHandlePtr, &vmcFree, &vmcMax);
		if (ret < 0)
			return ret;
		if (totalSize > vmcFree) {
			if (outShortage != NULL)
				*outShortage = totalSize - vmcFree;
			return (int32_t)0x80104816;
		}
	}

	if (s_operateCanceled)
		return (int32_t)0x80104806;

	ret = operateEnsureCleanLocalDir(tempDir);
	if (ret < 0)
		return ret;

	if (s_operateCanceled) {
		gamedataDeletePathRecursive(tempDir);
		return (int32_t)0x80104806;
	}

	if ((uint32_t)category <= 1) {
		int32_t kdcErrA = 0;
		int32_t kdcErrB = 0;
		s_operateProgress = 0.0f;
		ret = importPkgContent(category, tempDir, item, &kdcErrA, &kdcErrB);
		s_operateProgress = 100.0f;
		if (ret < 0)
			*outShortage = (uint64_t)(int64_t)kdcErrA;
		return ret;
	}

	switch (category) {
	case 4:
		return importVitaApp(item, savedataOnly, imageSize, tempDir, savedataOnly);
	case 5:
	case 7: {
		s_operateTotalSize = imageSize;
		s_operateProgress = 0.0f;
		ret = gamedataRestoreBackup((int32_t)item->itemId, (int32_t)item->itemId,
					    (int32_t)(imageSize & 0xFFFFFFFFu),
					    (int32_t)(imageSize >> 32),
					    tempDir,
					    "ux0:pspemu/temp/game/PSP/GAME",
					    "ux0:pspemu/temp/game/psp_game",
					    false);
		if (ret < 0) {
			gamedataDeletePathRecursive(tempDir);
			return ret;
		}
		ret = paf::LocalFile::RenameFile("ux0:pspemu/temp/game/psp_game",
						 "ux0:pspemu/temp/game/PSP/GAME");
		if (ret < 0) {
			gamedataDeletePathRecursive(tempDir);
			return ret;
		}

		ScePromoterUtilityImportParams params;
		sce_paf_memset(&params, 0, sizeof(params));
		params.type = 1;
		params.attribute = 1;
		sce_paf_strncpy(params.path, tempDir, 0x7F);
		sce_paf_strncpy(params.titleid, item->contentId.c_str(), 0x0B);

		uint64_t startTick = 0;
		paf::rtc::GetCurrentTick(&startTick);
		s_isPromoting = true;
		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0)
				ret = scePromoterUtilityPromoteImport(&params);
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		uint64_t endTick = 0;
		paf::rtc::GetCurrentTick(&endTick);
		s_promoteDurationTicks += endTick - startTick;
		s_isPromoting = false;
		gamedataDeletePathRecursive(tempDir);
		if (ret >= 0)
			s_operateProgress = 100.0f;
		return ret;
	}
	case 6:
		return importPspSavedata(item, 6, totalSize, tempDir);
	case 8:
		return importPs1Savedata(item, (int32_t)(uintptr_t)vmcHandlePtr,
					 totalSize, tempDir, vmcHandlePtr);
	case 9: {
		s_operateTotalSize = imageSize;
		s_operateProgress = 0.0f;
		ret = gamedataRestoreBackup((int32_t)item->itemId, (int32_t)item->itemId,
					    (int32_t)(imageSize & 0xFFFFFFFFu),
					    (int32_t)(imageSize >> 32),
					    tempDir, NULL, NULL, false);
		if (ret < 0) {
			gamedataDeletePathRecursive(tempDir);
			return ret;
		}

		ScePromoterUtilityImportParams params;
		sce_paf_memset(&params, 0, sizeof(params));
		params.type = 3;
		params.attribute = 1;
		sce_paf_snprintf(params.path, 0x7F, "%s", tempDir);
		sce_paf_strncpy(params.titleid, item->contentId.c_str(), 0x0B);

		uint64_t startTick = 0;
		paf::rtc::GetCurrentTick(&startTick);
		s_isPromoting = true;
		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		if (ret == 0) {
			ret = scePromoterUtilityInit();
			if (ret == 0)
				ret = scePromoterUtilityPromoteImport(&params);
		}
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		uint64_t endTick = 0;
		paf::rtc::GetCurrentTick(&endTick);
		s_promoteDurationTicks += endTick - startTick;
		s_isPromoting = false;
		gamedataDeletePathRecursive(tempDir);
		if (ret >= 0) {
			ret = gamedataSyncPsmDrmKdc();
			s_operateProgress = 100.0f;
		}
		return ret;
	}
	default:
		return ret;
	}
}

/* 0x8106d6e4 */
void gamedataCancelCurrentOp(void)
{
	gamedataMtpCancelActiveTx();
	s_operateCanceled = true;
	gamedataExportSetCanceled();
	gamedataCancelBackup(true);
	gamedataCancelRestore(true);
	gamedataMtpCancelPkgStream();
}

/* 0x8106d712 */
int32_t gamedataNpKdcInit(void)
{
	if (s_npKdcModule != NULL)
		return 0;

	paf::Module *mod = new paf::Module("vs0:sys/external/np_kdc.suprx", 0, 0, 0);
	s_npKdcModule = mod;
	if (mod == NULL)
		return (int32_t)0x80104802;

	s_npKdcBuf = sce_paf_malloc(0x8000);
	if (s_npKdcBuf == NULL) {
		delete s_npKdcModule;
		s_npKdcModule = NULL;
		return (int32_t)0x80104802;
	}

	int32_t ret = SceNpKdc_26F8A1B9(0x8000, s_npKdcBuf);
	if (ret < 0) {
		sce_paf_free(s_npKdcBuf);
		s_npKdcBuf = NULL;
		delete s_npKdcModule;
		s_npKdcModule = NULL;
		return ret;
	}

	return 0;
}

/* 0x8106d7be */
void gamedataNpKdcTerm(void)
{
	if (s_npKdcModule == NULL)
		return;

	SceNpKdc_06CB1007();
	if (s_npKdcBuf != NULL) {
		sce_paf_free(s_npKdcBuf);
		s_npKdcBuf = NULL;
	}
	delete s_npKdcModule;
	s_npKdcModule = NULL;
}

/* 0x8106d822 */
static int32_t checkVitaOverwriteCompatibility(const char *titleId)
{
	paf::string path = paf::string(titleId) + "/appmeta";
	MtpObjectInfo objInfo;
	if (gamedataMtpGetObjectInfo(10, path.c_str(), path.size() + 1, &objInfo) != 0)
		return (int32_t)0x80104804;

	path = paf::string(titleId) + "/app";
	int32_t hostType = 1;
	if (gamedataMtpGetObjectInfo(10, path.c_str(), path.size() + 1, &objInfo) == 0)
		hostType = 2;

	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
		new paf::map<uint32_t, LsdbValue>());
	int32_t ret = gamedataGetAppInfo(titleId, infoMap);
	if (ret < 0)
		return ret;

	LsdbValue &locVal = (*infoMap)[0x9A9B3542u];
	const char *libLoc = (locVal.type == LSDB_VALUE_TEXT && locVal.text != NULL)
		? locVal.text->c_str() : "";
	if (libLoc == NULL)
		return (int32_t)0x80104807;

	if (sce_paf_strncmp(libLoc, "ux0:pspemu/PSP/GAME", sce_paf_strlen("ux0:pspemu/PSP/GAME")) == 0)
		return (int32_t)0x8010480C;

	int32_t localType;
	if (sce_paf_strncmp(libLoc, "gro0:", sce_paf_strlen("gro0:")) != 0) {
		localType = 2;
	} else {
		LsdbValue &attrVal = (*infoMap)[0x19FAFFCFu];
		int64_t attr = (attrVal.type == LSDB_VALUE_INTEGER) ? attrVal.integer : 0;
		localType = (int32_t)(attr & 1);
	}

	if (hostType == localType)
		return ret;

	if (localType == 2)
		return (int32_t)0x8010480D;

	return (int32_t)0x8010480C;
}

/* 0x8106e26e */
int32_t gamedataCheckHostItemExists(int32_t category, const char *titleId,
				    MtpObjectInfo *outInfo)
{
	paf::string path(titleId);
	int32_t storageType = 10;
	switch (category) {
	case 5:
		storageType = 13;
		break;
	case 6:
		storageType = 14;
		break;
	case 7:
		storageType = 16;
		break;
	case 8:
		storageType = 17;
		break;
	case 9:
		storageType = 18;
		break;
	default:
		break;
	}

	int32_t ret = gamedataMtpGetObjectInfo(storageType, path.c_str(),
					       path.size() + 1, outInfo);
	if (ret == 0 && category == 4)
		ret = checkVitaOverwriteCompatibility(titleId);
	return ret;
}

/* 0x8106e330 */
int32_t gamedataCheckLocalItemExists(int32_t category, const HostImportSelectedItem *item)
{
	if (item->contentId.size() == 0)
		return (int32_t)0x80104807;

	paf::string path;
	switch (category) {
	case 4:
		path = paf::string("ur0:appmeta") + "/" + item->contentId;
		break;
	case 5:
	case 7:
		path = paf::string("ux0:pspemu/PSP/GAME") + "/" + item->contentId;
		break;
	case 6:
		path = paf::string("ux0:pspemu/PSP/SAVEDATA") + "/" + item->contentId;
		break;
	case 9:
		path = paf::string("ux0:psm") + "/" + item->contentId;
		break;
	default:
		break;
	}

	paf::LocalFileStat st;
	int32_t ret = paf::LocalFile::Getstat(path.c_str(), &st);
	if (ret == 0 && category == 4)
		ret = checkVitaOverwriteCompatibility(item->contentId.c_str());
	return ret;
}

/* 0x8106eb02 */
int32_t gamedataFindHostPs1SaveSize(uint32_t storageType, const char *saveName,
				    MtpObjectInfo *outInfo)
{
	paf::vector<HostImportSelectedItem> list;
	gamedataMtpListObjects(storageType, 0, listPs1SavesCallback, &list);

	for (paf::vector<HostImportSelectedItem>::iterator it = list.begin();
	     it != list.end(); ++it) {
		if (sce_paf_strncmp(saveName, it->subtitle.c_str(), 0x20) == 0) {
			outInfo->size = it->size;
			return 0;
		}
	}

	return (int32_t)0x80104807;
}

/* 0x8106eb9c */
void gamedataGetOperateProgress(int32_t direction, int32_t category, float *outPercent)
{
	float pct;
	if (direction == 1) {
		pct = gamedataExportGetProgress();
	} else {
		pct = 100.0f;
		if (s_operateProgress <= 100.0f) {
			if (category == 13 || category == 14)
				s_operateProgress = gamedataMtpGetPkgProgress();
			else if (category == 6 || category == 9)
				s_operateProgress = gamedataMtpGetProgress(s_operateTotalSize);
			else
				s_operateProgress = gamedataGetRestoreProgress(s_operateTotalSize);
			pct = s_operateProgress;
		}
	}

	if (outPercent != NULL)
		*outPercent = pct;
}

/* 0x8106ec1e */
void gamedataResetTransferOp(void)
{
	s_operateTotalSize = 0;
	s_operateProgress = 0.0f;
	gamedataMtpResetProgress();
	gamedataResetBackupProgress();
	gamedataExportResetProgress();
	s_backupStage = 0;
}

/* 0x8106ec56 */
void gamedataSetCurrentItemName(paf::string *utf8Name)
{
	s_operateMutex.Lock();
	if (utf8Name->size() != 0) {
		char *str = const_cast<char *>(utf8Name->c_str());
		for (int32_t i = 0; str[i] != '\0'; i++) {
			if (str[i] == '\n') {
				str[i] = ' ';
				str = const_cast<char *>(utf8Name->c_str());
			}
		}
		paf::string cleaned(str);
		paf::wstring wide;
		paf::common::Utf8ToUtf16(cleaned, &wide, 0);
		s_currentItemName = wide;
	}
	s_operateMutex.Unlock();
}

/* 0x8106ed4e */
void gamedataGetCurrentItemName(paf::wstring *outName)
{
	s_operateMutex.Lock();
	*outName = s_currentItemName;
	s_operateMutex.Unlock();
}

/* 0x8106ed78 */
void gamedataClearCurrentItemName(void)
{
	s_currentItemName.assign(NULL, 0);
}

/* 0x8106ed8c */
uint64_t gamedataGetBackupPauseDuration(void)
{
	return s_promoteDurationTicks;
}

/* 0x8106ed98 */
int32_t gamedataResetPromoteDuration(void)
{
	s_promoteDurationTicks = 0;
	return 0;
}

/* 0x8106edaa */
bool gamedataIsPromoting(void)
{
	return s_isPromoting;
}

/* 0x8106edb6 */
void gamedataResetOperateCancel(void)
{
	s_operateCanceled = false;
	gamedataMtpResetPkgCancel();
}

uint64_t g_delayPatchStartTick = 0;

/* 0x8106edca */
int32_t gamedataPromotePatchPkg(const char *rootDir, const char *titleId, int32_t index,
				bool ignoreCancel, bool sync)
{
	if (!ignoreCancel && s_operateCanceled)
		return (int32_t)0x80104806;

	uint64_t startTick = 0;
	paf::rtc::GetCurrentTick(&startTick);
	s_isPromoting = true;

	char sub[0x10];
	sce_paf_snprintf(sub, sizeof(sub), "%02d", index);
	paf::string dirPath =
		paf::string(rootDir) + "/" + paf::string(titleId) + "/" + paf::string(sub);

	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret == 0) {
		ret = scePromoterUtilityInit();
		if (ret == 0)
			ret = scePromoterUtilityPromotePkgWithRif(dirPath.c_str(), sync ? 1 : 0);
	}
	scePromoterUtilityExit();
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);

	if (ret == (int32_t)0x80010013)
		ret = (int32_t)0x8010481F;

	uint64_t endTick = 0;
	paf::rtc::GetCurrentTick(&endTick);
	s_promoteDurationTicks += endTick - startTick;
	s_isPromoting = false;
	return ret;
}

/* 0x8106f27a */
int32_t gamedataHttpDownloaderInit(void)
{
	if (s_httpDownloader == NULL) {
		s_httpDownloader = new MtpHttpDownloader();
		if (s_httpDownloader == NULL)
			return (int32_t)0x80104802;
	}
	return 0;
}

/* 0x8106f2b4 */
int32_t gamedataHttpStartPkgDownload(const char *rootDir, const char *titleId, const char *url,
				     int32_t index, uint64_t expectedSize, paf::string *outPath)
{
	if (titleId == NULL || url == NULL)
		return (int32_t)0x80104800;

	if (s_httpDownloader == NULL)
		return (int32_t)0x80104817;

	paf::string dirPath;
	char sub[8];
	sceClibMemset(sub, 0, sizeof(sub));
	sce_paf_snprintf(sub, sizeof(sub), "%02d", index);
	dirPath = paf::string(rootDir) + "/" + paf::string(titleId) + "/" + paf::string(sub);

	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(dirPath.c_str(), &st) != 0) {
		int32_t ret = paf::Dir::CreateRecursive(dirPath.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	int32_t ret = s_httpDownloader->StartPkgDownload(dirPath.c_str(), url, expectedSize);
	if (ret >= 0 && outPath != NULL)
		*outPath = dirPath;
	return ret;
}

/* 0x8106f7a8 */
void gamedataHttpAbortDownload(void)
{
	if (s_httpDownloader != NULL)
		s_httpDownloader->Abort();
}

/* 0x8106f7c8 */
int32_t gamedataHttpDownloaderTerm(void)
{
	if (s_httpDownloader != NULL) {
		delete s_httpDownloader;
		s_httpDownloader = NULL;
	}
	return 0;
}

/* 0x8106f7f2 */
int32_t gamedataReadHostPkgInfo(uint32_t objectHandle, NpDrmPkgInfo *outPkgInfo)
{
	if (outPkgInfo == NULL)
		return (int32_t)0x80104800;

	uint8_t *buf = new uint8_t[0x8000];
	if (buf == NULL)
		return (int32_t)0x80104802;

	sce_paf_memset(buf, 0, 0x8000);
	int32_t ret = gamedataMtpReadObject(objectHandle, 0, 0x8000, buf);
	if (ret < 0) {
		delete[] buf;
		return ret;
	}

	ret = sceNpDrmInstallGetPkgInfo(outPkgInfo, buf, 0x8000);
	delete[] buf;
	if (ret >= 0)
		ret = 0;
	return ret;
}

/* 0x8106f870 */
int32_t gamedataHttpGetDownloadProgress(float *outPercent, uint64_t *outDownloaded,
					uint64_t *outTotal)
{
	if (s_httpDownloader == NULL)
		return 0;
	return s_httpDownloader->GetProgress(outPercent, outDownloaded, outTotal);
}

/* 0x8106f894 */
int32_t gamedataHttpResetDownloadProgress(void)
{
	if (s_httpDownloader == NULL)
		return 0;
	return s_httpDownloader->ResetProgress();
}

/* 0x8106f8a8 */
int32_t gamedataDownloadCompatInfo(void)
{
	paf::LocalFileStat st;
	paf::string dir("ur0:emu_list");
	if (paf::LocalFile::Getstat(dir.c_str(), &st) < 0) {
		int32_t ret = paf::Dir::CreateRecursive(dir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	if (s_httpDownloader == NULL) {
		s_httpDownloader = new MtpHttpDownloader();
		if (s_httpDownloader == NULL)
			return (int32_t)0x80104802;
	}

	int32_t ret = s_httpDownloader->DownloadCompatInfo();
	if (s_httpDownloader != NULL) {
		delete s_httpDownloader;
		s_httpDownloader = NULL;
	}
	return ret;
}

/* 0x8106fa38 */
int32_t gamedataPreFetchHostPkgLicense(uint32_t objectHandle)
{
	int32_t outA = 0;
	int32_t outB = 0;
	operateEnsureCleanLocalDir("ux0:temp/license");

	NpDrmPkgInfo pkgInfo;
	sce_paf_memset(&pkgInfo, 0, sizeof(pkgInfo));

	int32_t ret = gamedataReadHostPkgInfo(objectHandle, &pkgInfo);
	if (ret < 0)
		return ret;

	int32_t sameRes = 0;
	uint64_t secureTick = 0;
	if (vshRtcGetCurrentSecureTick(&secureTick) != 0) {
		uint8_t req[48];
		uint8_t resp[304];
		ret = SceLibKernel_93A6570E(req);
		if (ret == 0) {
			ret = gamedataMtpCheckSameObject((uint32_t)(uintptr_t)req, 0x30, resp, &sameRes);
			if (ret >= 0) {
				ret = sameRes;
				if (sameRes >= 0)
					ret = SceLibKernel_E088B0D0(resp);
			}
		}
	} else {
		ret = 0;
	}

	if (ret < 0 || pkgInfo.type == 3)
		return ret;

	char hexHandle[16];
	sceClibMemset(hexHandle, 0, 10);
	sce_paf_snprintf(hexHandle, 10, "%08x", objectHandle);

	paf::LocalFileStat st;
	paf::string dirPath =
		paf::string("ux0:temp/license") + paf::string("/") +
		paf::string(hexHandle) + paf::string("/") + "sce_sys/package";

	if (paf::LocalFile::Getstat(dirPath.c_str(), &st) != 0) {
		ret = paf::Dir::CreateRecursive(dirPath.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	paf::string rifPath =
		paf::string("ux0:temp/license") + paf::string("/") +
		paf::string(hexHandle) + paf::string("/") + "sce_sys/package/work.bin";

	return fetchAndWriteRifFile(pkgInfo.contentId, rifPath.c_str(), &outA, &outB);
}

/* 0x81070368 */
int32_t gamedataValidateHostDirection(uint32_t dir)
{
	if (dir < 2)
		return 0;
	return (int32_t)0x80104800;
}

/* 0x8107037c */
static void listPs1SavesCallback(const void *rawObj, void *userData)
{
	const MtpParsedObjectMetadata *src =
		static_cast<const MtpParsedObjectMetadata *>(rawObj);
	paf::vector<HostImportSelectedItem> *list =
		static_cast<paf::vector<HostImportSelectedItem> *>(userData);

	HostImportSelectedItem item;
	item.size = (uint64_t)src->size;
	item.subtitle = src->savedataTitle;
	list->push_back(item);
}
