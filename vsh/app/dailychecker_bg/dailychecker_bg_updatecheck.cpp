/*
 * dailychecker_bg_updatecheck.cpp: SceUpdateCheckJob (0x81017608..0x81018718).
 * Checks Vita, PSP, and PSM installed applications for available updates and
 * enqueues BGDL patch download tasks (up to 3 per run).
 */
#include "dailychecker_bg.h"

#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <vsh/app/settings/common/bgdl_client.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <vsh/app/shell/src/patch_chk_plugin/game_update.h>
#include <vsh/app/shell/src/patch_chk_plugin/patch_chk_internal.h>
PAF_VECTOR_INLINE_DTOR(BgdlPatchPackageEntry)
PAF_VECTOR_NOINLINE_PUSH_BACK(BgdlPatchPackageEntry, paf::allocator<BgdlPatchPackageEntry>)

extern "C" {
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int sceCompatGetPspSystemSoftwareVersion(void);
int sceAppMgrUmount(const char *mountPoint);
}

struct BgdlPatchTaskStatus {
	SceUInt32 taskState;
	SceUInt32 taskType;
	SceInt32 errorCode;
	SceUInt16 versionMajor;
	SceUInt16 versionMinor;
	paf::string titleId;
	paf::string contentName;
};

extern int shellBgdlFindPatchTaskByTitleId(const char *titleId, BgdlPatchTaskStatus *outStatus);

static const char *const kUpdateVitaCategories[10] = {
	"gc", "gda", "gd", "gp", "gdb", "wda", "gdc", "gpc", "gdd", "gpd"
};
static const char *const kUpdatePspCategories[1] = { "EG" };

static const SceUInt32 kPsmTitleKeys[19] = {
	0xCF222A72u, 0xD0222C05u, 0xCD22274Cu, 0xCE2228DFu, 0xCB222426u,
	0xCC2225B9u, 0xC9222100u, 0xCA222293u, 0xD722370Au, 0xD822389Du,
	0x55253BFBu, 0x54253A68u, 0x57253F21u, 0x56253D8Eu, 0x59254247u,
	0x582540B4u, 0x5B25456Du, 0x5A2543DAu, 0x4D252F63u
};

static inline __attribute__((always_inline)) const char *updateGetLsdbStr(const LsdbAppInfoPtr &info, SceUInt32 key)
{
	if (info.get() == NULL)
		return "";
	paf::map<unsigned int, LsdbValue>::iterator it = info->find(key);
	if (it != info->end() && it->second.type == 1 && it->second.text != NULL)
		return it->second.text->c_str();
	return "";
}

static void updateParseVersion(const char *str, size_t maxLen, SceUInt16 *major, SceUInt16 *minor)
{
	*major = 0;
	*minor = 0;
	SceUInt16 place = 1;
	size_t idx = 0;
	while (idx < maxLen && str[idx] != '\0') {
		++idx;
		if (str[idx - 1] == '.')
			break;
		*major = static_cast<SceUInt16>((str[idx - 1] - '0') + (*major) * place);
		place = static_cast<SceUInt16>(place * 10);
	}
	place = 1;
	while (idx < maxLen && str[idx] != '\0' && str[idx] != '.') {
		*minor = static_cast<SceUInt16>((str[idx] - '0') + (*minor) * place);
		place = static_cast<SceUInt16>(place * 10);
		++idx;
	}
}

static int updateClassifyCategory(const LsdbAppInfoPtr &info)
{
	if (info.get() != NULL) {
		paf::map<unsigned int, LsdbValue>::iterator it = info->find(LSDB_KEY_CATEGORY);
		if (it != info->end()) {
			const char *cat = (it->second.type == 1 && it->second.text != NULL)
					  ? it->second.text->c_str() : "";
			for (size_t i = 0; i < 10; ++i) {
				if (sce_paf_strncmp(cat, kUpdateVitaCategories[i], 4) == 0)
					return 1;
			}
			for (size_t i = 0; i < 1; ++i) {
				if (sce_paf_strncmp(cat, kUpdatePspCategories[i], 4) == 0)
					return 2;
			}
			if (sce_paf_strncmp(cat, "mb", 3) == 0)
				return 3;
			if (sce_paf_strncmp(cat, "mba", 4) == 0)
				return 3;
		}
	}
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	return 0;
}

static int updateBuildInitParam(const LsdbAppInfoPtr &info, SceUInt32 psp2SysVer,
				SceUInt32 pspSysVer, int platformKind,
				SceGameUpdateInitParam *outParam)
{
	if (outParam == NULL)
		return -1;
	sce_paf_memset(outParam, 0, sizeof(*outParam));
	const char *titleId = updateGetLsdbStr(info, LSDB_KEY_TITLE_ID_SFO);
	const char *appVer = updateGetLsdbStr(info, LSDB_KEY_APP_VER);
	const char *contentId = updateGetLsdbStr(info, LSDB_KEY_CONTENT_ID);
	const char *patchTitleId = updateGetLsdbStr(info, LSDB_KEY_GAMEDATA_ID);

	sce_paf_strncpy(outParam->titleId, titleId, 13);
	sce_paf_strncpy(outParam->currentAppVer, appVer, 6);
	sce_paf_strncpy(outParam->contentId, contentId, 48);
	sce_paf_strncpy(outParam->patchTitleId, patchTitleId, 13);

	if (platformKind == 1)
		outParam->targetPlatform = SCE_GAMEUPDATE_PLATFORM_PSP2;
	else if (platformKind == 2)
		outParam->targetPlatform = SCE_GAMEUPDATE_PLATFORM_PSP;
	else
		outParam->targetPlatform = SCE_GAMEUPDATE_PLATFORM_DEFAULT;

	outParam->currentPsp2SysVer = psp2SysVer;
	outParam->currentPspSysVer = pspSysVer;
	outParam->allocFunc = sce_paf_malloc;
	outParam->freeFunc = sce_paf_free;
	return 0;
}

static int updateCheckAndEnqueuePatch(const int *platformKind, const SceGameUpdateInitParam *initParam)
{
	if (initParam == NULL)
		return -1;

	BgdlPatchDownloadTaskParam taskParam;
	shellBgdlPatchDownloadTaskParamClear(&taskParam);

	SceGameUpdateContext ctx;
	sceGameUpdateInit(&ctx, 0, initParam);

	SceGameUpdateResult result;
	SceGameUpdateInfo info;
	sce_paf_memset(&result, 0, sizeof(result));
	sce_paf_memset(&info, 0, sizeof(info));
	result.size = sizeof(result);

	int ret = sceGameUpdateRun(&ctx, &result, &info);
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	} else if (result.status == SCE_GAMEUPDATE_STATUS_AVAILABLE &&
		   (info.flags & SCE_GAMEUPDATE_INFO_FLAG_DEBUG_MOCK) == 0) {
		BgdlPatchPackageEntry pkg;
		shellBgdlPatchPackageEntryClear(&pkg);
		for (SceUInt32 i = 0; i < info.packageCount; ++i) {
			SceGameUpdatePackageInfo pkgInfo;
			sce_paf_memset(&pkgInfo, 0, sizeof(pkgInfo));
			sceGameUpdateGetPackageInfo(&ctx, i, &pkgInfo);
			shellBgdlPatchPackageEntryClear(&pkg);
			pkg.size = pkgInfo.packageSize;
			pkg.url.assign(pkgInfo.packageUrl, sce_paf_strlen(pkgInfo.packageUrl));
			sce_paf_memcpy(pkg.sha1Digest, pkgInfo.sha1Digest, sizeof(pkg.sha1Digest));
			taskParam.packages.push_back(pkg);
		}
	}
	sceGameUpdateTerm(&ctx);

	if (result.status != SCE_GAMEUPDATE_STATUS_AVAILABLE)
		return -1;

	taskParam.flags |= 3u;
	taskParam.titleId.assign(initParam->titleId, sce_paf_strlen(initParam->titleId));
	taskParam.patchTitleId.assign(initParam->patchTitleId,
				      sce_paf_strlen(initParam->patchTitleId));
	taskParam.contentId.assign(initParam->contentId, sce_paf_strlen(initParam->contentId));
	updateParseVersion(result.latestVersion, 6, &taskParam.versionMajor,
			   &taskParam.versionMinor);
	taskParam.titleName.assign(info.titleName, sce_paf_strlen(info.titleName));
	taskParam.iconPath.assign("", 0);
	taskParam.packagePlatform = (*platformKind == 2) ? 1u : 0u;

	SceUInt32 taskId = 0;
	ret = shellBgdlCreatePatchDownloadTask(&taskParam, &taskId);
	if (ret == 1)
		return 0;
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	}
	return ret;
}

static int updateCheckAndEnqueuePsm(const LsdbAppInfoPtr &info, const char *titleId)
{
	const char *cat = updateGetLsdbStr(info, LSDB_KEY_CATEGORY);
	const char *contentId = updateGetLsdbStr(info, LSDB_KEY_CONTENT_ID);

	BgdlConnectParam conn;
	sce_paf_memset(&conn, 0, sizeof(conn));
	conn.budgetMode = 2;
	int ret = bgdlClientInit(&conn);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	BgdlDownloadReq checkReq;
	sce_paf_memset(&checkReq, 0, 0x38);
	sce_paf_strncpy(reinterpret_cast<char *>(&checkReq) + 4, contentId, 0x33);
	checkReq.type = 7;
	int existing = bgdlClientCheckPsmTitle(&checkReq);
	if (existing > 0) {
		bgdlClientTerm();
		return 0;
	}

	char mountPoint[16];
	ret = sceAppMgrAppDataMountById(0x6B, titleId,
					reinterpret_cast<ScePfsRndDriveId *>(mountPoint));
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		bgdlClientTerm();
		return ret;
	}

	char sysFile[256];
	char xmlFile[256];
	sce_paf_memset(sysFile, 0, sizeof(sysFile));
	sce_paf_memset(xmlFile, 0, sizeof(xmlFile));
	sce_paf_snprintf(sysFile, sizeof(sysFile), "%s/System/update.sys", mountPoint);
	sce_paf_snprintf(xmlFile, sizeof(xmlFile), "%s/System/updateinfo.xml", mountPoint);

	SceIoStat st;
	if (sceIoGetstat(sysFile, &st) != 0) {
		sceAppMgrUmount(mountPoint);
		bgdlClientTerm();
		return -1;
	}

	SceUID fd = sceIoOpen(sysFile, SCE_O_RDONLY, 0);
	if (fd < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sceAppMgrUmount(mountPoint);
		bgdlClientTerm();
		return fd;
	}

	void *buf = sce_paf_malloc((size_t)st.st_size + 1);
	if (buf == NULL) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sceIoClose(fd);
		sceAppMgrUmount(mountPoint);
		bgdlClientTerm();
		return -1;
	}

	sce_paf_memset(buf, 0, (size_t)st.st_size + 1);
	if (sceIoRead(fd, buf, (SceSize)st.st_size) != (SceSSize)st.st_size) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sce_paf_free(buf);
		sceIoClose(fd);
		sceAppMgrUmount(mountPoint);
		bgdlClientTerm();
		return -1;
	}
	sceIoClose(fd);

	if (sce_paf_strncmp(cat, "MB", 3) == 0) {
		SceUInt8 titleReq[0x40];
		SceUInt8 titleResp[0x28];
		sce_paf_memset(titleReq, 0, sizeof(titleReq));
		sce_paf_memset(titleResp, 0, sizeof(titleResp));
		bgdlClientCheckTitle(titleReq, titleResp);
	}

	BgdlDownloadReq req;
	BgdlContentInfo contentInfo;
	sce_paf_memset(&req, 0, sizeof(req));
	sce_paf_memset(&contentInfo, 0, sizeof(contentInfo));
	SceInt32 taskId = -1;

	char verBuf[0x800];
	verBuf[0] = '\0';
	int idx = dcGetSystemLanguage();
	sce_paf_snprintf(verBuf, sizeof(verBuf) - 1, "%s", static_cast<const char *>(buf));
	SceUInt32 keyHash = (idx >= 0 && idx < 19) ? kPsmTitleKeys[idx] : 0x222641E9u;
	sce_paf_strncpy(req.iconPath, updateGetLsdbStr(info, keyHash), 0x100);
	req.type = 3;

	ret = bgdlClientRequestDownload(&req, &contentInfo, &taskId);
	sce_paf_free(buf);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sceAppMgrUmount(mountPoint);
		bgdlClientTerm();
		return ret;
	}

	sceIoRemove(sysFile);
	sceIoRemove(xmlFile);
	sceAppMgrUmount(mountPoint);
	bgdlClientTerm();
	return 0;
}

static bool updateIsUx0Available(void)
{
	paf::LocalFileStat st;
	return paf::LocalFile::Getstat("ux0:", &st) == 0;
}

UpdateCheckJob::UpdateCheckJob()
	: DailyCheckerJobBase("SceUpdateCheckJob", NULL)
{
}

UpdateCheckJob::~UpdateCheckJob()
{
}

bool UpdateCheckJob::ShouldRun(void)
{
	bool result = false;
	if (dcIsPsPlusMember() && dcIsAutoUpdateEnabled() &&
	    dcRegCheckIntOne("/CONFIG/NP2/AUTOUPDATE", "application"))
		result = true;
	return result;
}

bool UpdateCheckJob::IsCritical(void)
{
	return true;
}

void UpdateCheckJob::Finish(int result)
{
	(void)result;
}

int UpdateCheckJob::Run(void)
{
	if (!updateIsUx0Available()) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return -1;
	}

	int pspSysVer = sceCompatGetPspSystemSoftwareVersion();
	SceKernelSystemSwVersion swInfo;
	sce_paf_memset(&swInfo, 0, sizeof(swInfo));
	swInfo.size = sizeof(swInfo);
	int ret = sceKernelGetSystemSwVersion(&swInfo);
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	AppInfoSClientG client;
	ret = client.Initialize();
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	static const char *kCategories[7] = {
		"gd", "gp", "gdc", "gpc", "mb", "mba", "EG"
	};
	paf::vector<paf::string> titles;
	ret = client.GetTitlesByCategory(kCategories, 7, 32, &titles);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	int enqueued = 0;
	for (size_t i = 0; i < titles.size() && enqueued < 3; ++i) {
		BgdlPatchTaskStatus taskStatus;
		taskStatus.taskState = 0;
		taskStatus.taskType = 0;
		taskStatus.errorCode = 0;
		taskStatus.versionMajor = 0;
		taskStatus.versionMinor = 0;
		ret = shellBgdlFindPatchTaskByTitleId(titles[i].c_str(), &taskStatus);
		if (ret == 0) {
			if (taskStatus.taskState == 1 || taskStatus.taskState == 2) {
				++enqueued;
				continue;
			}
			if (taskStatus.taskState == 4)
				continue;
		}

		LsdbAppInfoPtr appInfo(new paf::map<unsigned int, LsdbValue>);
		ret = client.GetAppInfo(&titles[i], &appInfo);
		if (ret != 0)
			continue;

		int kind = updateClassifyCategory(appInfo);
		if (kind == 3) {
			ret = updateCheckAndEnqueuePsm(appInfo, titles[i].c_str());
			if (ret == 0)
				++enqueued;
		} else if (kind == 1 || kind == 2) {
			SceGameUpdateInitParam initParam;
			updateBuildInitParam(appInfo, swInfo.version, (SceUInt32)pspSysVer,
					     kind, &initParam);
			ret = updateCheckAndEnqueuePatch(&kind, &initParam);
			if (ret == 0)
				++enqueued;
		} else {
			ret = -1;
		}
	}
	return ret;
}
