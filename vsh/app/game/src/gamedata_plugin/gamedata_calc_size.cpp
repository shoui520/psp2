#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <string.h>
#include <stdio.h>
#include <std/string>
#include <std/map>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <thread/thread.h>

#include <livespace_db/lsdb_keys.h>
#include <livespace_db/lsdb_value.h>

#include <vsh/cdlg/src/twitter_dialog/tw_appinfo.h>
#include "gamedata_plugin.h"

typedef paf::map<unsigned int, LsdbValue> LsdbAppInfo;
typedef paf::common::SharedPtr<LsdbAppInfo> LsdbAppInfoPtr;

typedef int32_t (*GameDataCalcCancelCallback)(void *arg);

extern int32_t gamedataGetAppInfo(const char *titleId, LsdbAppInfoPtr &outInfo);
extern int32_t gamedataUpdateAppInfo(const paf::string *titleId, uint32_t key, const LsdbValue *val);

extern "C" {
int32_t sceAppMgrGetUserDirPath(int32_t type, char *buf, size_t size);
int32_t sce_paf_snprintf(char *dst, size_t size, const char *fmt, ...);
}

static const uint32_t GD_CALC_ERR_INVALID_ARG   = 0x80104800u;
static const uint32_t GD_CALC_ERR_OUT_OF_MEMORY = 0x80104801u;
static const uint32_t GD_CALC_ERR_MAX_DEPTH     = 0x80104803u;
static const uint32_t GD_CALC_ERR_PATH_TOO_LONG = 0x80104805u;
static const uint32_t GD_CALC_ERR_CANCELLED     = 0x80104806u;
static const uint32_t GD_CALC_ERR_NO_LOCATION   = 0x80104807u;

static const uint32_t GD_LSDB_KEY_INSTALL_DIR_APP      = 0x9A9B3542u;
static const uint32_t GD_LSDB_KEY_PSPEMU_EXTRA_DIR     = 0x924BC88Du;
static const uint32_t GD_LSDB_KEY_CATEGORY             = 0x21CA76B1u;
static const uint32_t GD_LSDB_KEY_APPSIZE              = 0x61CC8AE0u;
static const uint32_t GD_LSDB_KEY_APP_ATTR             = 0x19FAFFCFu;
static const uint32_t GD_LSDB_KEY_INSTALL_DIR_SAVEDATA = 0x10954174u;

static const uint64_t GD_APPSIZE_INVALID_20BIT = 0xFFFFFu;
static const uint64_t GD_APPSIZE_INVALID_21BIT = 0x1FFFFFu;

struct DevctlFsInfo {
	uint32_t maxClusters;
	uint32_t freeClusters;
	uint32_t maxSectors;
	uint32_t sectorSize;
	uint32_t sectorCount;
	uint32_t reserved;
};

static bool s_calcCancelled = false;
static uint64_t s_clusterSize = 0;
static uint64_t s_totalSize = 0;
static uint32_t s_pathLen = 0;
static char s_pathBuf[0x401];
static paf::thread::RMutex s_calcMutex("SceGameDataCalc", 0);

static inline const char *getLsdbText(LsdbAppInfo *info, uint32_t key)
{
	uint32_t k = key;
	LsdbValue &val = (*info)[k];
	if (val.type == LSDB_VALUE_TEXT && val.text != NULL)
		return val.text->c_str();
	return "";
}

static inline uint64_t alignToCluster(uint64_t size, uint64_t cluster)
{
	if (cluster != 0)
		return ((size + cluster - 1) / cluster) * cluster;
	return size;
}

static inline uint32_t encodeSizeBlocks(uint64_t size)
{
	if (size == 0)
		return 0;
	if (size < 0x8000u)
		return 1;
	if (size == GD_APPSIZE_INVALID_20BIT || size == GD_APPSIZE_INVALID_21BIT)
		return (uint32_t)size;
	uint32_t blocks = (uint32_t)(size >> 15);
	if ((size & 0x7FFFu) != 0)
		++blocks;
	return blocks;
}

/* 0x8103c5b0 */
static int32_t addPspEmuMetaSize(const paf::string &path)
{
	if (path.find("ux0:pspemu/PSP/GAME") == paf::string::npos)
		return 0;

	if (path.find("EBOOT.PBP") != paf::string::npos
		|| path.find(".EDAT") != paf::string::npos
		|| path.find(".edat") != paf::string::npos) {
		uint64_t cur = s_totalSize;
		uint64_t cluster = s_clusterSize;
		uint64_t add = (cluster != 0) ? (((512ULL + cluster - 1) / cluster) * cluster) : 512ULL;
		s_totalSize = cur + add;
	}
	return 0;
}

/* 0x8103c7a4 */
static int32_t walkDirStep(
	char *pathBuf,
	uint32_t *pathLen,
	uint32_t *indexStack,
	int32_t *depth,
	int32_t *outErr,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	paf::LocalFileStat st;
	int32_t ret = paf::LocalFile::Getstat(pathBuf, &st);
	if (ret < 0) {
		if (outErr != NULL)
			*outErr = ret;
		return 2;
	}

	if (st.st_mode == 0x2000 || st.st_mode == 0x4000) {
		paf::LocalFileStat fileStat;
		ret = paf::LocalFile::Getstat(pathBuf, &fileStat);
		if (ret < 0) {
			if (outErr != NULL)
				*outErr = ret;
			return 2;
		}
		uint64_t cluster = s_clusterSize;
		uint64_t cur = s_totalSize;
		uint64_t fileSize = alignToCluster((uint64_t)fileStat.st_size, cluster);
		s_totalSize = cur + fileSize;
		return 1;
	}

	SceUID fd = sceIoDopen(pathBuf);
	if (fd < 0) {
		if (outErr != NULL)
			*outErr = fd;
		return 2;
	}

	uint32_t entryIdx = 0;
	SceIoDirent dir;
	while (sceIoDread(fd, &dir) > 0 && (cancelCb == NULL || cancelCb(cancelArg) == 0)) {
		uint32_t resumeIdx = indexStack[*depth];
		if (resumeIdx != 0 && entryIdx < resumeIdx) {
			++entryIdx;
			continue;
		}

		if ((dir.d_stat.st_mode & 0x1000) != 0) {
			if (sce_paf_strncmp(dir.d_name, ".", 2) == 0
				|| sce_paf_strncmp(dir.d_name, "..", 3) == 0) {
				++entryIdx;
				continue;
			}

			sceIoDclose(fd);
			indexStack[*depth] = entryIdx + 1;

			size_t nameLen = sce_paf_strlen(dir.d_name);
			int32_t appendErr = (int32_t)GD_CALC_ERR_PATH_TOO_LONG;
			if ((uint32_t)((int32_t)pathBuf[0] + (int32_t)nameLen + 1) <= 0xFEu) {
				sce_paf_strncat(pathBuf, "/", 2);
				sce_paf_strncpy(&pathBuf[*pathLen + 1], dir.d_name, nameLen);
				uint32_t newLen = *pathLen + (uint32_t)nameLen;
				*pathLen = newLen + 1;
				pathBuf[newLen + 1] = '\0';
				appendErr = 0;
			}
			if (appendErr < 0) {
				if (outErr != NULL)
					*outErr = appendErr;
				return 2;
			}
			++(*depth);
			return 0;
		}

		uint64_t fileSize = (uint64_t)dir.d_stat.st_size;
		uint64_t cluster = s_clusterSize;
		uint64_t cur = s_totalSize;
		if (cluster != 0)
			fileSize = ((fileSize + cluster - 1) / cluster) * cluster;
		s_totalSize = cur + fileSize;

		paf::string filePath = paf::string(pathBuf) + "/" + paf::string(dir.d_name);
		addPspEmuMetaSize(filePath);
		++entryIdx;
	}

	sceIoDclose(fd);
	indexStack[(*depth)--] = 0;

	char *slash = sce_paf_strrchr(pathBuf, '/');
	int32_t popErr = (int32_t)GD_CALC_ERR_PATH_TOO_LONG;
	if (slash != NULL) {
		*slash = '\0';
		*pathLen = (uint32_t)(slash - pathBuf);
		popErr = 0;
	}

	if (popErr < 0) {
		if (outErr != NULL)
			*outErr = popErr;
		return 2;
	}

	if (*depth >= 0)
		return 0;

	if (outErr != NULL)
		*outErr = popErr;
	return 1;
}

/* 0x8103cda6 */
int32_t gamedataCalcDirSize(
	const char *path,
	uint64_t *outSize,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg,
	int32_t unusedFlag,
	uint64_t defaultClusterSize)
{
	(void)unusedFlag;
	s_calcCancelled = false;
	s_clusterSize = defaultClusterSize;
	int32_t err = 0;
	s_totalSize = 0;
	sce_paf_memset(s_pathBuf, 0, sizeof(s_pathBuf));

	char *colon = sce_paf_strchr(path, ':');
	if (colon == NULL)
		return (int32_t)GD_CALC_ERR_INVALID_ARG;

	char devName[32];
	size_t devLen = (size_t)(colon - path);
	sce_paf_strncpy(devName, path, devLen + 1);
	devName[devLen + 1] = '\0';

	DevctlFsInfo fsInfo;
	err = sceIoDevctl(devName, 0x3001u, NULL, 0, &fsInfo, sizeof(fsInfo));
	if (err >= 0)
		s_clusterSize = fsInfo.sectorCount;

	s_pathLen = (uint32_t)sce_paf_strlen(path);
	if (s_pathLen > 0x400u)
		return (int32_t)GD_CALC_ERR_INVALID_ARG;

	sce_paf_strncpy(s_pathBuf, path, 0x400u);
	int32_t depth = 0;
	uint32_t *indexStack = new uint32_t[128];
	if (indexStack == NULL)
		return (int32_t)GD_CALC_ERR_OUT_OF_MEMORY;

	sce_paf_memset(indexStack, 0, 128 * sizeof(uint32_t));
	s_totalSize += s_clusterSize;

	while (depth < 128) {
		if (s_calcCancelled) {
			err = (int32_t)GD_CALC_ERR_CANCELLED;
			break;
		}
		int32_t step = walkDirStep(s_pathBuf, &s_pathLen, indexStack, &depth, &err, cancelCb, cancelArg);
		if (step == 1 || step == 2)
			break;
		if (depth >= 128) {
			err = (int32_t)GD_CALC_ERR_MAX_DEPTH;
			break;
		}
	}

	*outSize = s_totalSize;
	delete[] indexStack;
	return err;
}

/* 0x8103cf5e */
static int32_t calcDirSizeIfExists(
	const char *path,
	uint64_t *outSize,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	int32_t ret = 0;
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path, &st) == 0)
		ret = gamedataCalcDirSize(path, outSize, cancelCb, cancelArg, 0, 0x400ULL);
	return ret;
}

/* 0x8103d00c */
int32_t gamedataCalcAddcontSize(
	const char *titleId,
	uint64_t *outSize,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	uint64_t sz = 0;
	paf::string path = paf::string("ux0:addcont") + "/" + paf::string(titleId);
	int32_t ret = calcDirSizeIfExists(path.c_str(), &sz, cancelCb, cancelArg);
	if (ret < 0)
		return ret;

	*outSize += sz;
	sz = 0;
	path = paf::string("ux0:license/addcont") + "/" + paf::string(titleId);
	ret = calcDirSizeIfExists(path.c_str(), &sz, cancelCb, cancelArg);
	if (ret < 0)
		return ret;

	*outSize += sz;
	return 0;
}

/* 0x8103d47e */
int32_t gamedataCalcAllUsersSavedataSize(
	const char *savedataDir,
	uint64_t *outSize,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	int32_t ret = 0;
	for (int32_t i = 0; i < 16; ++i) {
		char userIdx[4];
		sce_paf_snprintf(userIdx, 3, "%02d", i);
		paf::string path = paf::string("ux0:") + paf::string("user/") + userIdx + paf::string("/savedata/") + savedataDir;
		uint64_t sz = 0;
		ret = calcDirSizeIfExists(path.c_str(), &sz, cancelCb, cancelArg);
		if (ret < 0)
			return ret;
		*outSize += sz;
	}
	return ret;
}

/* 0x8103d7f6 */
static int32_t calcPspGameSize(
	const char *titleId,
	LsdbAppInfoPtr &appInfo,
	uint64_t *outSize,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	uint64_t sz = 0;
	int32_t ret = 0;
	const char *loc = getLsdbText(appInfo.get(), GD_LSDB_KEY_INSTALL_DIR_APP);
	const char *extraDir = getLsdbText(appInfo.get(), GD_LSDB_KEY_PSPEMU_EXTRA_DIR);

	if (loc != NULL) {
		char *colon = sce_paf_strrchr(loc, ':');
		if (colon != NULL && colon != (char *)-1) {
			ret = calcDirSizeIfExists(loc, &sz, cancelCb, cancelArg);
			if (ret < 0)
				return ret;
			*outSize = sz;
		}
	}

	if (extraDir != NULL && *extraDir != '\0') {
		if (paf::string(titleId) != paf::string(extraDir)) {
			paf::string extraPath = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(extraDir);
			ret = calcDirSizeIfExists(extraPath.c_str(), &sz, cancelCb, cancelArg);
			if (ret >= 0)
				*outSize += sz;
		}
	}
	return ret;
}

/* 0x8103db60 */
__attribute__((noinline))
static int32_t parseCachedAppSize(
	LsdbAppInfoPtr &appInfo,
	bool *needApp,
	bool *needPatch,
	bool *needAddcont,
	uint64_t *outRaw,
	uint64_t *outAppSize,
	uint64_t *outPatchSize,
	uint64_t *outAddcontSize)
{
	*needApp = false;
	*needPatch = false;
	*needAddcont = false;
	*outRaw = 0;
	*outAppSize = 0;
	*outPatchSize = 0;
	*outAddcontSize = 0;

	LsdbAppInfo::iterator it = appInfo->find(GD_LSDB_KEY_APPSIZE);
	if (it == appInfo->end()) {
		*needApp = true;
		*needPatch = true;
		*needAddcont = true;
		return 0;
	}

	uint64_t raw = 0;
	if (it->second.type == LSDB_VALUE_INTEGER)
		raw = (uint64_t)it->second.integer;
	*outRaw = raw;

	int32_t status = 0;
	if ((raw >> 61) != 0) {
		status = -1;
	} else {
		uint64_t appBlocks = raw & GD_APPSIZE_INVALID_20BIT;
		if (appBlocks == GD_APPSIZE_INVALID_20BIT || appBlocks == GD_APPSIZE_INVALID_21BIT)
			*outAppSize = appBlocks;
		else
			*outAppSize = appBlocks << 15;

		uint64_t patchBlocks = (raw >> 20) & GD_APPSIZE_INVALID_20BIT;
		if (patchBlocks == GD_APPSIZE_INVALID_20BIT)
			*outPatchSize = patchBlocks;
		else
			*outPatchSize = patchBlocks << 15;

		uint64_t addcontBlocks = (raw >> 40) & GD_APPSIZE_INVALID_21BIT;
		if (addcontBlocks == GD_APPSIZE_INVALID_20BIT || addcontBlocks == GD_APPSIZE_INVALID_21BIT)
			*outAddcontSize = addcontBlocks;
		else
			*outAddcontSize = addcontBlocks << 15;
	}

	if (status == -1) {
		*needApp = true;
		*needPatch = true;
		*needAddcont = true;
	}
	if (*outAppSize == GD_APPSIZE_INVALID_20BIT)
		*needApp = true;
	if (*outPatchSize == GD_APPSIZE_INVALID_20BIT)
		*needPatch = true;
	if (*outAddcontSize == GD_APPSIZE_INVALID_21BIT)
		*needAddcont = true;

	return 0;
}

/* 0x8103dd56 */
static int32_t calcVitaAppSize(
	const char *titleId,
	bool includeApp,
	LsdbAppInfoPtr &appInfo,
	uint64_t *outSize,
	bool includeAddcont,
	bool includeSavedata,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	uint64_t sz = 0;
	const char *loc = getLsdbText(appInfo.get(), GD_LSDB_KEY_INSTALL_DIR_APP);
	const char *category = getLsdbText(appInfo.get(), GD_LSDB_KEY_CATEGORY);

	bool isMobile = false;
	if (category != NULL) {
		if (paf::string(category) == paf::string("mb")
			|| paf::string(category) == paf::string("mba")) {
			isMobile = true;
		}
	}

	bool needApp = false;
	bool needPatch = false;
	bool needAddcont = false;
	uint64_t cachedRaw = 0;
	uint64_t cachedAppSize = 0;
	uint64_t cachedPatchSize = 0;
	uint64_t cachedAddcontSize = 0;
	int32_t ret = 0;

	if (isMobile) {
		needApp = true;
		needPatch = true;
		needAddcont = true;
	} else {
		ret = parseCachedAppSize(
			appInfo, &needApp, &needPatch, &needAddcont,
			&cachedRaw, &cachedAppSize, &cachedPatchSize, &cachedAddcontSize);
		if (ret < 0)
			return ret;
	}

	if (includeApp) {
		if (needApp) {
			if (loc != NULL) {
				char *colon = sce_paf_strrchr(loc, ':');
				if (colon != NULL && colon != (char *)-1) {
					ret = calcDirSizeIfExists(loc, &sz, cancelCb, cancelArg);
					if (ret < 0)
						return ret;
					*outSize += sz;
					uint32_t blocks = encodeSizeBlocks(sz);
					if (blocks <= GD_APPSIZE_INVALID_20BIT) {
						cachedRaw = (cachedRaw & ~0xFFFFFULL) | (uint64_t)(blocks & 0xFFFFFu);
						cachedRaw &= 0x1FFFFFFFFFFFFFFFULL;
					}
				}
			}
		} else {
			*outSize += cachedAppSize;
		}
	}

	if (needPatch) {
		sz = 0;
		paf::string patchPath = paf::string("ux0:patch") + "/" + paf::string(titleId);
		ret = calcDirSizeIfExists(patchPath.c_str(), &sz, cancelCb, cancelArg);
		if (ret < 0)
			return ret;
		*outSize += sz;
		uint32_t blocks = encodeSizeBlocks(sz);
		if (blocks <= GD_APPSIZE_INVALID_20BIT) {
			cachedRaw = (cachedRaw & ~(0xFFFFFULL << 20)) | ((uint64_t)(blocks & 0xFFFFFu) << 20);
			cachedRaw &= 0x1FFFFFFFFFFFFFFFULL;
		}
	} else {
		*outSize += cachedPatchSize;
	}

	if (includeSavedata) {
		for (int32_t i = 0; i < 16; ++i) {
			const char *sdDir = getLsdbText(appInfo.get(), LsdbKeyHash("INSTALL_DIR_SAVEDATA"));
			char userIdx[4];
			sce_paf_snprintf(userIdx, 3, "%02d", i);
			paf::string sdPath = paf::string("ux0:") + paf::string("user/") + userIdx + paf::string("/savedata/") + sdDir;
			sz = 0;
			ret = calcDirSizeIfExists(sdPath.c_str(), &sz, cancelCb, cancelArg);
			if (ret < 0)
				return ret;
			*outSize += sz;
		}
	}

	static const uint32_t s_addcontDirKeys[8] = {
		LsdbKeyHash("INSTALL_DIR_ADDCONT"),
		LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_1"),
		LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_2"),
		LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_3"),
		LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_4"),
		LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_5"),
		0x0B3E157Du,
		0x0A3E13EAu,
	};

	if (includeAddcont) {
		if (needAddcont) {
			bool allValid = true;
			uint64_t addcontTotal = 0;
			for (int32_t i = 0; i < 8; ++i) {
				sz = 0;
				const char *acDir = getLsdbText(appInfo.get(), s_addcontDirKeys[i]);
				if (acDir != NULL && *acDir != '\0') {
					paf::string acPath = paf::string("ux0:addcont") + "/" + paf::string(acDir);
					paf::string pfsPath = acPath + paf::string("/sce_pfs");
					if (!paf::LocalFile::Exists(acPath.c_str()) || paf::LocalFile::Exists(pfsPath.c_str())) {
						ret = calcDirSizeIfExists(acPath.c_str(), &sz, cancelCb, cancelArg);
						if (ret < 0)
							return ret;
						*outSize += sz;
						addcontTotal += sz;
					} else {
						allValid = false;
					}
				}
			}
			if (allValid) {
				uint32_t blocks = encodeSizeBlocks(addcontTotal);
				if (blocks <= GD_APPSIZE_INVALID_21BIT) {
					cachedRaw = (cachedRaw & ~(0x1FFFFFULL << 40)) | ((uint64_t)(blocks & 0x1FFFFFu) << 40);
					cachedRaw &= 0x1FFFFFFFFFFFFFFFULL;
				}
			} else {
				cachedRaw = (cachedRaw & ~(0x1FFFFFULL << 40)) | (0x1FFFFFULL << 40);
				cachedRaw &= 0x1FFFFFFFFFFFFFFFULL;
			}
		} else {
			*outSize += cachedAddcontSize;
		}
	}

	sz = 0;
	paf::string appmetaPath = paf::string("ux0:appmeta") + "/" + paf::string(titleId);
	ret = calcDirSizeIfExists(appmetaPath.c_str(), &sz, cancelCb, cancelArg);
	if (ret < 0)
		return ret;
	*outSize += sz;

	sz = 0;
	paf::string licPath = paf::string("ux0:license/app") + "/" + paf::string(titleId);
	ret = calcDirSizeIfExists(licPath.c_str(), &sz, cancelCb, cancelArg);
	if (ret < 0)
		return ret;
	*outSize += sz;

	if (includeAddcont) {
		for (int32_t i = 0; i < 8; ++i) {
			const char *acDir = getLsdbText(appInfo.get(), s_addcontDirKeys[i]);
			if (acDir != NULL && *acDir != '\0') {
				sz = 0;
				licPath = paf::string("ux0:license/addcont") + "/" + paf::string(acDir);
				ret = calcDirSizeIfExists(licPath.c_str(), &sz, cancelCb, cancelArg);
				if (ret < 0)
					return ret;
				*outSize += sz;
			}
		}
	}

	if (!isMobile && (needApp || needPatch || needAddcont)) {
		paf::string titleIdStr(titleId);
		TwAppInfoValue val;
		val.type = 0;
		val.data.intVal = (int64_t)(cachedRaw & 0x1FFFFFFFFFFFFFFFULL);
		TwAppInfoSetValue(titleIdStr, LsdbKeyHash("#appsize"), val);
	}

	return ret;
}

/* 0x8103f086 */
int32_t gamedataCalcAppSize(
	const char *titleId,
	uint64_t *outSize,
	bool includeAddcont,
	bool includeSavedata,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	s_calcMutex.Lock();

	LsdbAppInfoPtr appInfo(new LsdbAppInfo());
	int32_t ret = gamedataGetAppInfo(titleId, appInfo);
	if (ret < 0) {
		s_calcMutex.Unlock();
		return ret;
	}

	const char *loc = getLsdbText(appInfo.get(), GD_LSDB_KEY_INSTALL_DIR_APP);
	if (loc == NULL) {
		s_calcMutex.Unlock();
		return (int32_t)GD_CALC_ERR_NO_LOCATION;
	}

	if (sce_paf_strncmp(loc, "ux0:pspemu/PSP/GAME", sce_paf_strlen("ux0:pspemu/PSP/GAME")) == 0) {
		ret = calcPspGameSize(titleId, appInfo, outSize, cancelCb, cancelArg);
	} else if (sce_paf_strncmp(loc, "gro0:", sce_paf_strlen("gro0:")) == 0) {
		uint32_t attrKey = GD_LSDB_KEY_APP_ATTR;
		LsdbValue &attrVal = (*appInfo)[attrKey];
		int64_t attr = (attrVal.type == LSDB_VALUE_INTEGER) ? attrVal.integer : 0;
		ret = 0;
		if ((attr & 1) != 0)
			ret = calcVitaAppSize(titleId, false, appInfo, outSize, includeAddcont, includeSavedata, cancelCb, cancelArg);
	} else {
		ret = calcVitaAppSize(titleId, true, appInfo, outSize, includeAddcont, includeSavedata, cancelCb, cancelArg);
	}

	s_calcMutex.Unlock();
	return ret;
}

/* 0x8103f35c */
int32_t gamedataCalcSavedataSize(
	const char *titleId,
	uint64_t *outSize,
	paf::datetime::DateTime *outMtime,
	GameDataCalcCancelCallback cancelCb,
	void *cancelArg)
{
	s_calcMutex.Lock();

	paf::string sdPath;
	LsdbAppInfoPtr appInfo(new LsdbAppInfo());
	int32_t ret = gamedataGetAppInfo(titleId, appInfo);
	if (ret < 0) {
		s_calcMutex.Unlock();
		return ret;
	}

	const char *loc = getLsdbText(appInfo.get(), GD_LSDB_KEY_INSTALL_DIR_APP);
	if (sce_paf_strncmp(loc, "gro0:", sce_paf_strlen("gro0:")) == 0) {
		uint32_t attrKey = GD_LSDB_KEY_APP_ATTR;
		LsdbValue &attrVal = (*appInfo)[attrKey];
		int64_t attr = (attrVal.type == LSDB_VALUE_INTEGER) ? attrVal.integer : 0;
		if ((attr & 1) == 0)
			sdPath = paf::string("grw0:") + paf::string("savedata/") + titleId;
	}

	if (sdPath.size() == 0) {
		char userDir[32];
		sce_paf_memset(userDir, 0, sizeof(userDir));
		ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret < 0) {
			s_calcMutex.Unlock();
			return ret;
		}
		const char *sdDir = getLsdbText(appInfo.get(), GD_LSDB_KEY_INSTALL_DIR_SAVEDATA);
		sdPath = paf::string(userDir) + paf::string("/savedata/") + paf::string(sdDir);
	}

	uint64_t sz = 0;
	ret = 0;
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(sdPath.c_str(), &st) == 0) {
		ret = gamedataCalcDirSize(sdPath.c_str(), &sz, cancelCb, cancelArg, 0, 0x400ULL);
		if (outMtime != NULL)
			*outMtime = st.st_mtime;
	}

	if (ret >= 0)
		*outSize += sz;

	s_calcMutex.Unlock();
	return ret;
}
