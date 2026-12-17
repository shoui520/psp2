#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>

struct SfoParamWriteSpec {
	char key[0x20];
	const void *value;
	uint16_t format;
	uint16_t pad;
	uint32_t length;
	uint32_t maxLength;
};

#pragma pack(push, 1)
struct MtpUpdateObjectInfo {
	uint64_t size;
	uint16_t format;
	uint16_t mtimeYear;
	uint16_t mtimeMonth;
	uint16_t mtimeDay;
	uint16_t mtimeHour;
	uint16_t mtimeMinute;
	uint16_t mtimeSecond;
	uint16_t ctimeYear;
	uint16_t ctimeMonth;
	uint16_t ctimeDay;
	uint16_t ctimeHour;
	uint16_t ctimeMinute;
	uint16_t ctimeSecond;
	uint8_t reserved[0x132 - 0x22];
};

struct MtpAddObjectInfo {
	uint64_t size;
	uint16_t format;
	uint16_t mtimeYear;
	uint16_t mtimeMonth;
	uint16_t mtimeDay;
	uint16_t mtimeHour;
	uint16_t mtimeMinute;
	uint16_t mtimeSecond;
	uint16_t ctimeYear;
	uint16_t ctimeMonth;
	uint16_t ctimeDay;
	uint16_t ctimeHour;
	uint16_t ctimeMinute;
	uint16_t ctimeSecond;
	char path[0x531 - 0x22];
};
#pragma pack(pop)

typedef char MtpUpdateObjectInfoSize[sizeof(MtpUpdateObjectInfo) == 0x132 ? 1 : -1];
typedef char MtpAddObjectInfoSize[sizeof(MtpAddObjectInfo) == 0x531 ? 1 : -1];

extern void gamedataSetBackupStage(int32_t stage);
extern int32_t gamedataRenameAndDelete(const char *path);
extern int32_t gamedataCopyFile(const char *srcPath, const char *dstPath);
extern int32_t gamedataWriteBufferToFile(const char *path, const void *buf, uint32_t size);
extern int32_t plusCheckTitleId(const char *titleId);
extern int32_t plusCheckPathPrefix(const char *path, const char *prefix);
extern int32_t plusCheckPathSuffix(const char *path, const char *suffix);
extern int32_t gamedataGetPspLicenseName(const paf::string &path, char *outName);
extern int32_t gamedataReadPbpData(const char *path, void *sfoBuf, uint32_t sfoBufSize,
				   int32_t *outSfoSize, void *iconBuf, uint32_t iconBufSize,
				   uint32_t *outIconSize);
extern int32_t gamedataWriteSfoFile(const char *path, const SfoParamWriteSpec *specs);
extern int32_t gamedataBackupVitaApp(const char *titleId, int32_t parentId, bool savedataOnly);
extern int32_t gamedataBackupPspGame(const char *titleId, int32_t parentId);
extern int32_t gamedataBackupPsmApp(const char *titleId, int32_t parentId);
extern float gamedataMtpGetProgress(uint64_t totalSize);
extern float gamedataGetBackupProgress(uint64_t totalSize);
extern int32_t gamedataMtpExportObject(uint32_t destType, const char *srcPath);
extern int32_t gamedataMtpDeleteObject(uint32_t handle);
extern int32_t gamedataMtpCreateHostDir(const char *name, uint32_t parentHandle, void *outHandle);
extern int32_t gamedataMtpCreateHostFile(const char *name, uint32_t parentHandle);
extern int32_t gamedataMtpMoveHostDir(uint32_t srcHandle, uint32_t dstHandle);
extern int32_t gamedataMtpGetOhfi(const char *path, void *outOhfi);
extern int32_t gamedataMtpAddObjectData(const void *objData, void *ohfi);
extern int32_t gamedataMtpUpdateObjectData(uint64_t ohfi, const void *info);
extern bool gamedataIsHostVersionSupported(void);
extern int32_t gamedataPsvEncodeSaveName(const char *saveName, char *outBuf, uint32_t outSize);
extern int32_t gamedataPsvCreateFromFile(void *buf, uint32_t bufSize, int32_t dataSize,
					 const char *srcPath, const char *dstPath);

static bool s_exportCanceled = false;
static uint16_t s_exportObjectFormat = 0xB001;
static uint64_t s_exportTotalSize = 0;
static float s_exportProgress = 0.0f;
static uint32_t s_exportParentOhfi = 0;
static uint32_t s_exportWalkPathLen = 0;
static char s_exportWalkPath[0x404];

static const char *lsdbMapGetString(paf::map<uint32_t, LsdbValue> *map, uint32_t key)
{
	LsdbValue &val = (*map)[key];
	if (val.type == 1 && val.text != NULL)
		return val.text->c_str();
	return "";
}

bool gamedataDirExists(const char *path)
{
	paf::Dir dir;
	bool hasFile = false;
	if (dir.Open(path) < 0)
		return false;

	int32_t readRet;
	do {
		paf::DirEnt entry;
		readRet = dir.Read(&entry);
		if (readRet == 0 && entry.type != paf::DirEnt::Type_Dir)
			hasFile = true;
	} while (readRet == 0);

	dir.Close();
	return hasFile;
}

void gamedataExportSetCanceled(void)
{
	s_exportCanceled = true;
}

static int32_t exportQueryAppInfo(const char *titleId,
				  paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *outMap)
{
	AppInfoSClientG *client = new AppInfoSClientG();
	if (client == NULL)
		return 0x80104802;

	int32_t ret = client->Initialize();
	if (ret < 0) {
		delete client;
		return ret;
	}

	paf::string titleStr(titleId);
	ret = client->GetAppInfo(&titleStr, outMap);
	if (ret < 0) {
		delete client;
		return ret;
	}

	delete client;
	return 0;
}

#ifndef FW_TYPE_TOOL
static int32_t exportCheckPspEbootSig(const char *titleId)
{
	paf::LocalFileStat st;
	paf::string ebootPath = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(titleId) + "/EBOOT.PBP";
	paf::string sigPath = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(titleId) + "/" + paf::string("__sce_ebootpbp");

	if (paf::LocalFile::Getstat(ebootPath.c_str(), &st) != 0)
		return 0;
	return paf::LocalFile::Getstat(sigPath.c_str(), &st);
}

#endif

static int32_t exportResetHostTempDir(int32_t storageType, const char *dirName,
				      uint32_t parentType, uint32_t *outHandle)
{
	uint32_t nameLen = sce_paf_strlen(dirName);
	MtpObjectInfo info;
	if (gamedataMtpGetObjectInfo(storageType, dirName, nameLen + 1, &info) == 0)
		gamedataMtpDeleteObject(info.handle);

	int32_t ret = gamedataMtpCreateHostDir("_TEMP", parentType, outHandle);
	if (ret < 0)
		return ret;
	return ret;
}

static int32_t exportEnsureCleanLocalDir(const char *dirPath)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(dirPath, &st) == 0) {
		int32_t ret = gamedataRenameAndDelete(dirPath);
		if (ret < 0)
			return ret;
	}
	int32_t ret = paf::Dir::CreateRecursive(dirPath, 6);
	if (ret < 0)
		return ret;
	return ret;
}

static int32_t exportRegisterMtpObject(const char *filePath)
{
	paf::LocalFileStat st;
	int32_t ret = paf::LocalFile::Getstat(filePath, &st);
	if (ret < 0)
		return ret;

	uint64_t ohfi = 0;
	if (gamedataMtpGetOhfi(filePath, &ohfi) >= 0) {
		paf::LocalFileStat copySt = st;
		MtpUpdateObjectInfo upd;
		sce_paf_memset(&upd, 0, sizeof(upd));
		upd.size = copySt.st_size;
		upd.format = s_exportObjectFormat;
		upd.mtimeYear = copySt.st_mtime.m_year;
		upd.mtimeMonth = copySt.st_mtime.m_month;
		upd.mtimeDay = copySt.st_mtime.m_day;
		upd.mtimeHour = copySt.st_mtime.m_hour;
		upd.mtimeMinute = copySt.st_mtime.m_minute;
		upd.mtimeSecond = copySt.st_mtime.m_second;
		upd.ctimeYear = copySt.st_ctime.m_year;
		upd.ctimeMonth = copySt.st_ctime.m_month;
		upd.ctimeDay = copySt.st_ctime.m_day;
		upd.ctimeHour = copySt.st_ctime.m_hour;
		upd.ctimeMinute = copySt.st_ctime.m_minute;
		upd.ctimeSecond = copySt.st_ctime.m_second;
		return gamedataMtpUpdateObjectData(ohfi, &upd);
	} else {
		paf::LocalFileStat copySt = st;
		MtpAddObjectInfo add;
		uint32_t parentOhfi[2];
		sce_paf_memset(&add, 0, sizeof(add));
		add.size = copySt.st_size;
		add.format = s_exportObjectFormat;
		if (s_exportObjectFormat == 0xB016) {
			parentOhfi[0] = s_exportParentOhfi;
			parentOhfi[1] = 0;
		}
		add.mtimeYear = copySt.st_mtime.m_year;
		add.mtimeMonth = copySt.st_mtime.m_month;
		add.mtimeDay = copySt.st_mtime.m_day;
		add.mtimeHour = copySt.st_mtime.m_hour;
		add.mtimeMinute = copySt.st_mtime.m_minute;
		add.mtimeSecond = copySt.st_mtime.m_second;
		add.ctimeYear = copySt.st_ctime.m_year;
		add.ctimeMonth = copySt.st_ctime.m_month;
		add.ctimeDay = copySt.st_ctime.m_day;
		add.ctimeHour = copySt.st_ctime.m_hour;
		add.ctimeMinute = copySt.st_ctime.m_minute;
		add.ctimeSecond = copySt.st_ctime.m_second;
		sce_paf_strncpy(add.path, filePath, 0x3FF);
		return gamedataMtpAddObjectData(&add, parentOhfi);
	}
}

static int32_t exportCopyPspLicenseIfPresent(const paf::string &filePath)
{
	paf::LocalFileStat st;
	char licName[64];
	if (gamedataGetPspLicenseName(filePath, licName) != 0)
		return 0;

	paf::string srcPath = paf::string("ux0:pspemu/PSP/LICENSE") + "/" + paf::string(licName);
	if (paf::LocalFile::Getstat(srcPath.c_str(), &st) != 0)
		return 0;

	paf::string dstPath = paf::string("ux0:temp/game/license") + "/" + paf::string(licName);
	int32_t ret = gamedataCopyFile(srcPath.c_str(), dstPath.c_str());
	if (ret < 0)
		return ret;
	return ret;
}

static int32_t exportWalkDirStep(char *curPath, uint32_t *curPathLen, uint32_t *skipStack,
				 int32_t *depth, bool licenseOnly, int32_t *outErr)
{
	paf::LocalFileStat st;
	int32_t ret = paf::LocalFile::Getstat(curPath, &st);
	if (ret < 0) {
		if (outErr != NULL)
			*outErr = ret;
		return 2;
	}

	if (st.st_mode == 0x2000 || st.st_mode == 0x4000) {
		ret = exportRegisterMtpObject(curPath);
		if (ret >= 0) {
			paf::string pathStr(curPath);
			ret = exportCopyPspLicenseIfPresent(pathStr);
		}
		if (ret < 0) {
			if (outErr != NULL)
				*outErr = ret;
			return 2;
		}
		return 1;
	}

	paf::Dir dir;
	ret = dir.Open(curPath);
	if (ret < 0) {
		if (outErr != NULL)
			*outErr = ret;
		return 2;
	}

	uint32_t idx = 0;
	for (;;) {
		paf::DirEnt ent;
		if (s_exportCanceled) {
			ret = 0x80104806;
			if (outErr != NULL)
				*outErr = ret;
			return 2;
		}
		ret = dir.Read(&ent);
		if (ret != 0)
			break;

		uint32_t skipCount = skipStack[*depth];
		if (skipCount != 0 && idx < skipCount) {
			++idx;
			continue;
		}

		if (ent.type == paf::DirEnt::Type_Dir &&
		    (sce_paf_strncmp(ent.name.c_str(), ".", 2) == 0 ||
		     sce_paf_strncmp(ent.name.c_str(), "..", 3) == 0)) {
			++idx;
			continue;
		}

		if (ent.type == paf::DirEnt::Type_Dir) {
			dir.Close();
			skipStack[*depth] = idx + 1;
			ret = 0x80104805;
			if ((uint32_t)((int32_t)curPath[0] + ent.name.size() + 1) <= 0xFE) {
				sce_paf_strncat(curPath, "/", 2);
				sce_paf_strncpy(&curPath[*curPathLen + 1], ent.name.c_str(), ent.name.size());
				*curPathLen = *curPathLen + ent.name.size() + 1;
				curPath[*curPathLen] = '\0';
				ret = 0;
			}
			if (ret < 0) {
				if (outErr != NULL)
					*outErr = ret;
				return 2;
			}
			++(*depth);
			return 0;
		}

		char fullPath[256];
		sce_paf_snprintf(fullPath, 0xFF, "%s/%s", curPath, ent.name.c_str());
		if (licenseOnly) {
			paf::string pathStr(fullPath);
			ret = exportCopyPspLicenseIfPresent(pathStr);
		} else {
			ret = exportRegisterMtpObject(fullPath);
			if (ret >= 0) {
				paf::string pathStr(fullPath);
				ret = exportCopyPspLicenseIfPresent(pathStr);
			}
		}
		if (ret < 0) {
			if (outErr != NULL)
				*outErr = ret;
			return 2;
		}
		++idx;
	}

	dir.Close();
	skipStack[*depth] = 0;
	--(*depth);
	char *slash = sce_paf_strrchr(curPath, '/');
	ret = 0x80104805;
	if (slash != NULL) {
		*slash = '\0';
		*curPathLen = (uint32_t)(slash - curPath);
		ret = 0;
	}
	if (ret < 0) {
		if (outErr != NULL)
			*outErr = ret;
		return 2;
	}
	if (*depth < 0) {
		if (outErr != NULL)
			*outErr = ret;
		return 1;
	}
	return 0;
}

static int32_t exportCollectPspLicenses(const char *rootDir)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(rootDir, &st) != 0)
		return 0;

	int32_t err = 0;
	sce_paf_memset(s_exportWalkPath, 0, 0x401);
	s_exportWalkPathLen = sce_paf_strlen(rootDir);
	if (s_exportWalkPathLen > 0x400)
		return 0x80104800;

	sce_paf_strncpy(s_exportWalkPath, rootDir, 0x400);
	int32_t depth = 0;
	uint32_t *skipStack = new uint32_t[128];
	if (skipStack == NULL)
		return 0x80104801;

	sce_paf_memset(skipStack, 0, 0x200);
	do {
		if (s_exportCanceled) {
			err = 0x80104806;
			break;
		}
		int32_t step = exportWalkDirStep(s_exportWalkPath, &s_exportWalkPathLen,
						 skipStack, &depth, true, &err);
		if (step == 1 || step == 2)
			break;
	} while (depth < 128);
	if (depth >= 128)
		err = 0x80104803;

	delete[] skipStack;
	return err;
}

static int32_t exportPbpSfoAndIcon(uint32_t sceSysHandle, const char *gameDir)
{
	int32_t sfoSize = 0;
	uint32_t iconSize = 0;
	paf::string tmpPath;
	int32_t ret;

	void *sfoBuf = sce_paf_memalign(0x40, 0x4000);
	void *iconBuf = NULL;
	if (sfoBuf == NULL) {
		ret = 0x80104802;
	} else {
		iconBuf = sce_paf_malloc(0xB400);
		if (iconBuf == NULL) {
			ret = 0x80104802;
		} else {
			ret = gamedataReadPbpData(gameDir, sfoBuf, 0x4000, &sfoSize,
						  iconBuf, 0xB400, &iconSize);
			if (ret >= 0) {
				tmpPath = paf::string("ux0:temp/game") + "/" + paf::string("param.sfo");
				ret = gamedataWriteBufferToFile(tmpPath.c_str(), sfoBuf, sfoSize);
				if (ret >= 0) {
					ret = exportRegisterMtpObject(tmpPath.c_str());
					if (ret >= 0) {
						ret = gamedataMtpExportObject(sceSysHandle, tmpPath.c_str());
						if (ret >= 0) {
							tmpPath = paf::string("ux0:temp/game") + "/" + paf::string("icon0.png");
							ret = gamedataWriteBufferToFile(tmpPath.c_str(), iconBuf, iconSize);
							if (ret >= 0) {
								ret = exportRegisterMtpObject(tmpPath.c_str());
								if (ret >= 0)
									ret = gamedataMtpExportObject(sceSysHandle, tmpPath.c_str());
							}
						}
					}
				}
			}
		}
	}

	if (sfoBuf != NULL)
		sce_paf_free(sfoBuf);
	if (iconBuf != NULL)
		sce_paf_free(iconBuf);
	return ret;
}

static int32_t exportDeleteHostObjectByName(int32_t storageType, const char *name)
{
	uint32_t len = sce_paf_strlen(name);
	int32_t ret = 0;
	MtpObjectInfo info;
	if (gamedataMtpGetObjectInfo(storageType, name, len + 1, &info) == 0)
		ret = gamedataMtpDeleteObject(info.handle);
	return ret;
}

int32_t gamedataExportPspGame(const char *titleId, uint64_t totalSize, bool isPs1)
{
	gamedataSetBackupStage(0);
	paf::LocalFileStat st;
	s_exportTotalSize = totalSize;
	s_exportProgress = 0.0f;
	s_exportCanceled = false;
	s_exportObjectFormat = 0xB007;
	int32_t storageType = 13;

	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
		new paf::map<uint32_t, LsdbValue>());
	const char *patchDir = NULL;
	if (exportQueryAppInfo(titleId, &appInfo) >= 0) {
		patchDir = lsdbMapGetString(appInfo.get(), 0x924BC88Du);
		if (patchDir != NULL && patchDir[0] != '\0' && plusCheckTitleId(patchDir) < 0)
			return 0x8010482B;
	}

	if (isPs1) {
		s_exportObjectFormat = 0xB015;
		storageType = 16;
	}

#ifndef FW_TYPE_TOOL
	if (exportCheckPspEbootSig(titleId) < 0)
		return 0x80104804;
#endif

	uint32_t tempHandle = 0;
	int32_t ret = exportResetHostTempDir(storageType, "_TEMP", (uint32_t)storageType, &tempHandle);
	if (ret < 0)
		return ret;

	ret = exportEnsureCleanLocalDir("ux0:temp/game/license");
	if (ret >= 0) {
		paf::string gamePath = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(titleId);
		if (plusCheckPathPrefix(gamePath.c_str(), "ux0:pspemu/PSP/GAME/") >= 0) {
			ret = exportCollectPspLicenses(gamePath.c_str());
			if (ret >= 0) {
				if (patchDir != NULL && patchDir[0] != '\0') {
					paf::string extraPath = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(patchDir);
					ret = exportCollectPspLicenses(extraPath.c_str());
				}
				if (ret >= 0) {
					if (s_exportCanceled) {
						ret = 0x80104806;
					} else {
						ret = gamedataBackupPspGame(titleId, tempHandle);
						if (ret >= 0) {
							gamedataSetBackupStage(7);
							uint32_t sceSysHandle = 0;
							ret = gamedataMtpCreateHostDir("sce_sys", tempHandle, &sceSysHandle);
							if (ret >= 0) {
								paf::string sfoGamePath = paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(titleId);
								if (plusCheckPathPrefix(sfoGamePath.c_str(), "ux0:pspemu/PSP/GAME/") >= 0) {
									ret = exportPbpSfoAndIcon(sceSysHandle, sfoGamePath.c_str());
									if (ret >= 0) {
										gamedataSetBackupStage(8);
										paf::string titleStr(titleId);
										MtpObjectInfo existing;
										if (gamedataMtpGetObjectInfo(storageType, titleStr.c_str(), titleStr.size() + 1, &existing) == 0)
											gamedataMtpDeleteObject(existing.handle);
										ret = gamedataMtpCreateHostFile(titleId, tempHandle);
										if (ret >= 0) {
											gamedataSetBackupStage(9);
											s_exportProgress = 100.0f;
											return ret;
										}
									}
								} else {
									ret = 0x8010482A;
								}
							}
						}
					}
				}
			}
		} else {
			ret = 0x8010482A;
		}
	}

	exportDeleteHostObjectByName(storageType, "_TEMP");
	return ret;
}

int32_t gamedataExportPspSaveData(const char *dirName, uint64_t totalSize)
{
	gamedataSetBackupStage(0);
	paf::string savePath = paf::string("ux0:pspemu/PSP/SAVEDATA") + "/" + paf::string(dirName);
	if (plusCheckPathPrefix(savePath.c_str(), "ux0:pspemu/PSP/SAVEDATA/") < 0)
		return 0x8010482A;

	s_exportTotalSize = totalSize;
	s_exportProgress = 0.0f;
	s_exportCanceled = false;
	s_exportObjectFormat = 0xB00A;
	gamedataSetBackupStage(1);

	const char *pathCStr = savePath.c_str();
	paf::LocalFileStat st;
	int32_t ret = 0;
	if (paf::LocalFile::Getstat(pathCStr, &st) == 0) {
		int32_t err = 0;
		sce_paf_memset(s_exportWalkPath, 0, 0x401);
		s_exportWalkPathLen = sce_paf_strlen(pathCStr);
		if (s_exportWalkPathLen > 0x400) {
			ret = 0x80104800;
		} else {
			sce_paf_strncpy(s_exportWalkPath, pathCStr, 0x400);
			int32_t depth = 0;
			uint32_t *skipStack = new uint32_t[128];
			if (skipStack == NULL) {
				ret = 0x80104801;
			} else {
				sce_paf_memset(skipStack, 0, 0x200);
				do {
					if (s_exportCanceled) {
						err = 0x80104806;
						break;
					}
					int32_t step = exportWalkDirStep(s_exportWalkPath, &s_exportWalkPathLen,
									 skipStack, &depth, false, &err);
					if (step == 1 || step == 2)
						break;
				} while (depth < 128);
				if (depth >= 128)
					err = 0x80104803;

				delete[] skipStack;
				if (err < 0)
					ret = err;
				else
					ret = gamedataMtpExportObject(14, pathCStr);
			}
		}
	}

	if (ret >= 0) {
		gamedataSetBackupStage(9);
		s_exportProgress = 100.0f;
	}
	return ret;
}

static __attribute__((noinline)) size_t exportGetLsdbStrLen(
	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo, uint32_t key)
{
	const char *str = lsdbMapGetString(appInfo->get(), key);
	if (str != NULL)
		return sce_paf_strlen(str) + 1;
	return 0;
}

static const SfoParamWriteSpec kPsp2SfoTemplate[25] = {
	{ "TITLE",          NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_00",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_01",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_02",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_03",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_04",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_05",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_06",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_07",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_08",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_09",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_10",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_11",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_12",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_13",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_14",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_15",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_16",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_17",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_18",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_19",       NULL, 0x0204, 0, 0, 128 },
	{ "TITLE_ID",       NULL, 0x0204, 0, 0,  12 },
	{ "CATEGORY",       NULL, 0x0204, 0, 0,   4 },
	{ "PARENTAL_LEVEL", NULL, 0x0404, 0, 4,   4 },
	{ "",               NULL, 0x0000, 0, 0,   0 },
};

static int32_t exportWritePsp2ParamSfo(const char *titleId, const char *outPath)
{
	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
		new paf::map<uint32_t, LsdbValue>());
	int32_t ret = exportQueryAppInfo(titleId, &appInfo);
	if (ret < 0)
		return ret;

	LsdbValue &parentalVal = (*appInfo)[LsdbKeyHash("PARENTAL_LEVEL")];
	int32_t parentalLevel = 0;
	if (parentalVal.type == 0)
		parentalLevel = (int32_t)parentalVal.integer;

	SfoParamWriteSpec specs[25];
	sce_paf_memcpy(specs, kPsp2SfoTemplate, sizeof(specs));

	static const uint32_t kTitleKeys[21] = {
		0x222641E9u, /* TITLE */
		0xCF222A72u, /* TITLE_00 */
		0xD0222C05u, /* TITLE_01 */
		0xCD22274Cu, /* TITLE_02 */
		0xCE2228DFu, /* TITLE_03 */
		0xCB222426u, /* TITLE_04 */
		0xCC2225B9u, /* TITLE_05 */
		0xC9222100u, /* TITLE_06 */
		0xCA222293u, /* TITLE_07 */
		0xD722370Au, /* TITLE_08 */
		0xD822389Du, /* TITLE_09 */
		0x55253BFBu, /* TITLE_10 */
		0x54253A68u, /* TITLE_11 */
		0x57253F21u, /* TITLE_12 */
		0x56253D8Eu, /* TITLE_13 */
		0x59254247u, /* TITLE_14 */
		0x582540B4u, /* TITLE_15 */
		0x5B25456Du, /* TITLE_16 */
		0x5A2543DAu, /* TITLE_17 */
		0x4D252F63u, /* TITLE_18 */
		0x4C252DD0u, /* TITLE_19 */
	};

	specs[0].value = lsdbMapGetString(appInfo.get(), kTitleKeys[0]);
	specs[0].length = exportGetLsdbStrLen(&appInfo, kTitleKeys[0]);

	specs[1].value = lsdbMapGetString(appInfo.get(), LsdbKeyHash("TITLE_00"));
	specs[1].length = exportGetLsdbStrLen(&appInfo, LsdbKeyHash("TITLE_00"));
	specs[2].value = lsdbMapGetString(appInfo.get(), LsdbKeyHash("TITLE_01"));
	specs[2].length = exportGetLsdbStrLen(&appInfo, LsdbKeyHash("TITLE_01"));
	specs[3].value = lsdbMapGetString(appInfo.get(), LsdbKeyHash("TITLE_02"));
	specs[3].length = exportGetLsdbStrLen(&appInfo, LsdbKeyHash("TITLE_02"));
	specs[4].value = lsdbMapGetString(appInfo.get(), LsdbKeyHash("TITLE_03"));
	specs[4].length = exportGetLsdbStrLen(&appInfo, LsdbKeyHash("TITLE_03"));
	specs[5].value = lsdbMapGetString(appInfo.get(), LsdbKeyHash("TITLE_04"));
	specs[5].length = exportGetLsdbStrLen(&appInfo, kTitleKeys[5]);

	for (int32_t i = 6; i < 21; ++i) {
		specs[i].value = lsdbMapGetString(appInfo.get(), kTitleKeys[i]);
		specs[i].length = exportGetLsdbStrLen(&appInfo, kTitleKeys[i]);
	}

	specs[21].value = titleId;
	specs[21].length = sce_paf_strlen(titleId) + 1;
	specs[22].value = lsdbMapGetString(appInfo.get(), 0x21CA76B1u);
	specs[22].length = exportGetLsdbStrLen(&appInfo, 0x21CA76B1u);
	specs[23].value = &parentalLevel;

	return gamedataWriteSfoFile(outPath, specs);
}

static int32_t exportCopyPsp2Icon(const char *titleId, const char *dstPath)
{
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret != 0)
		return ret;

	paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
	paf::string titleStr(titleId);
	ret = client.FindTitleIcon(&titleStr, &icon, false);
	if (ret != 0)
		return ret;

	if (plusCheckPathPrefix(icon->iconPath.c_str(), "ur0:appmeta/") < 0)
		return 0x8010482A;

	static const char *const kIconSuffixes[2] = { "/icon0.png", "/icon0.dds" };
	int32_t suffixRet = -1;
	for (uint32_t i = 0; i < 2; ++i) {
		suffixRet = plusCheckPathSuffix(icon->iconPath.c_str(), kIconSuffixes[i]);
		if (suffixRet == 0)
			break;
	}
	if (suffixRet < 0)
		return 0x8010482A;

	return gamedataCopyFile(icon->iconPath.c_str(), dstPath);
}

static int32_t exportPsp2SfoAndIcon(uint32_t sceSysHandle, const char *titleId)
{
	paf::string tmpPath = paf::string("ux0:temp/game") + "/" + paf::string("param.sfo");
	int32_t ret = exportWritePsp2ParamSfo(titleId, tmpPath.c_str());
	if (ret >= 0) {
		ret = exportRegisterMtpObject(tmpPath.c_str());
		if (ret >= 0) {
			ret = gamedataMtpExportObject(sceSysHandle, tmpPath.c_str());
			if (ret >= 0) {
				tmpPath = paf::string("ux0:temp/game") + "/" + paf::string("icon0.png");
				ret = exportCopyPsp2Icon(titleId, tmpPath.c_str());
				if (ret >= 0) {
					ret = exportRegisterMtpObject(tmpPath.c_str());
					if (ret >= 0)
						ret = gamedataMtpExportObject(sceSysHandle, tmpPath.c_str());
				}
			}
		}
	}
	return ret;
}

int32_t gamedataExportVitaApp(const char *titleId, uint64_t totalSize, bool savedataOnly)
{
	gamedataSetBackupStage(0);
	paf::LocalFileStat st;
	s_exportTotalSize = totalSize;
	s_exportProgress = 0.0f;
	s_exportCanceled = false;
	s_exportObjectFormat = 0xB001;

	int32_t ret = exportEnsureCleanLocalDir("ux0:temp/game");
	if (ret < 0)
		return ret;

	uint32_t tempHandle = 0;
	ret = exportResetHostTempDir(10, "_TEMP", 10, &tempHandle);
	if (ret < 0)
		return ret;

	if (s_exportCanceled) {
		ret = 0x80104806;
	} else {
		ret = gamedataBackupVitaApp(titleId, tempHandle, savedataOnly);
		if (ret >= 0) {
			gamedataSetBackupStage(7);
			uint32_t sceSysHandle = 0;
			ret = gamedataMtpCreateHostDir("sce_sys", tempHandle, &sceSysHandle);
			if (ret >= 0) {
				ret = exportPsp2SfoAndIcon(sceSysHandle, titleId);
				if (ret >= 0) {
					gamedataSetBackupStage(8);
					if (savedataOnly) {
						paf::string titlePath(titleId);
						MtpObjectInfo existingInfo;
						if (gamedataMtpGetObjectInfo(10, titlePath.c_str(), titlePath.size() + 1, &existingInfo) != 0) {
							ret = gamedataMtpCreateHostFile(titleId, tempHandle);
						} else {
							titlePath += "/savedata";
							MtpObjectInfo saveInfo;
							if (gamedataMtpGetObjectInfo(10, titlePath.c_str(), titlePath.size() + 1, &saveInfo) == 0)
								gamedataMtpDeleteObject(saveInfo.handle);

							titlePath = paf::string("_TEMP") + paf::string("/savedata");
							ret = gamedataMtpGetObjectInfo(10, titlePath.c_str(), titlePath.size() + 1, &saveInfo);
							if (ret == 0) {
								ret = gamedataMtpMoveHostDir(saveInfo.handle, existingInfo.handle);
								if (ret >= 0)
									exportDeleteHostObjectByName(10, "_TEMP");
							}
						}
					} else {
						paf::string titleStr(titleId);
						MtpObjectInfo existingInfo;
						if (gamedataMtpGetObjectInfo(10, titleStr.c_str(), titleStr.size() + 1, &existingInfo) == 0)
							gamedataMtpDeleteObject(existingInfo.handle);
						ret = gamedataMtpCreateHostFile(titleId, tempHandle);
					}
					if (ret >= 0) {
						gamedataSetBackupStage(9);
						s_exportProgress = 100.0f;
						return ret;
					}
				}
			}
		}
	}

	exportDeleteHostObjectByName(10, "_TEMP");
	return ret;
}

int32_t gamedataExportPsmApp(const char *titleId, uint64_t totalSize)
{
	gamedataSetBackupStage(0);
	s_exportTotalSize = totalSize;
	s_exportObjectFormat = 0xB018;
	s_exportProgress = 0.0f;
	s_exportCanceled = false;

	int32_t ret = exportEnsureCleanLocalDir("ux0:temp/game");
	if (ret < 0)
		return ret;

	uint32_t tempHandle = 0;
	ret = exportResetHostTempDir(18, "_TEMP", 18, &tempHandle);
	if (ret < 0)
		return ret;

	if (s_exportCanceled) {
		ret = 0x80104806;
	} else {
		ret = gamedataBackupPsmApp(titleId, tempHandle);
		if (ret >= 0) {
			gamedataSetBackupStage(7);
			uint32_t sceSysHandle = 0;
			ret = gamedataMtpCreateHostDir("sce_sys", tempHandle, &sceSysHandle);
			if (ret >= 0) {
				ret = exportPsp2SfoAndIcon(sceSysHandle, titleId);
				if (ret >= 0) {
					gamedataSetBackupStage(8);
					paf::string titleStr(titleId);
					MtpObjectInfo existingInfo;
					if (gamedataMtpGetObjectInfo(18, titleStr.c_str(), titleStr.size() + 1, &existingInfo) == 0)
						gamedataMtpDeleteObject(existingInfo.handle);
					ret = gamedataMtpCreateHostFile(titleId, tempHandle);
					if (ret >= 0) {
						gamedataSetBackupStage(9);
						s_exportProgress = 100.0f;
						return ret;
					}
				}
			}
		}
	}

	exportDeleteHostObjectByName(18, "_TEMP");
	return ret;
}

int32_t gamedataExportPs1SaveData(void **vmcHandlePtr, const paf::string *saveName,
				  uint32_t parentOhfi, uint32_t dataSize, uint64_t totalSize)
{
	gamedataSetBackupStage(0);
	s_exportTotalSize = totalSize;
	s_exportParentOhfi = parentOhfi;
	s_exportProgress = 0.0f;
	s_exportCanceled = false;
	s_exportObjectFormat = 0xB016;

	paf::string psvPath;
	if (gamedataIsHostVersionSupported()) {
		char encodedName[64];
		gamedataPsvEncodeSaveName(saveName->c_str(), encodedName, sizeof(encodedName));
		psvPath = paf::string("ux0:temp/game") + "/" + paf::string(encodedName) + ".PSV";
	} else {
		psvPath = paf::string("ux0:temp/game") + "/" + *saveName;
	}

	paf::string rawPath = paf::string("ux0:temp/game") + "/ps1sd.dat";
	int32_t ret = exportEnsureCleanLocalDir("ux0:temp/game");
	if (ret < 0)
		return ret;

	void *buf = sce_paf_malloc(0x20000);
	if (buf == NULL) {
		ret = 0x80104802;
	} else {
		ret = gamedataVmcReadIcon(*vmcHandlePtr, saveName->c_str(), buf, dataSize);
		if (ret == 0) {
			ret = gamedataWriteBufferToFile(rawPath.c_str(), buf, dataSize);
			if (ret >= 0) {
				ret = gamedataPsvCreateFromFile(buf, 0x20000, dataSize, rawPath.c_str(), psvPath.c_str());
				if (ret >= 0) {
					ret = exportRegisterMtpObject(psvPath.c_str());
					if (ret >= 0) {
						paf::string psvPathStr(psvPath.c_str());
						ret = exportCopyPspLicenseIfPresent(psvPathStr);
					}
					if (ret >= 0) {
						gamedataSetBackupStage(1);
						ret = gamedataMtpExportObject(parentOhfi, psvPath.c_str());
						gamedataSetBackupStage(9);
						s_exportProgress = 100.0f;
					}
				}
			}
		}
	}

	if (paf::LocalFile::IsFile(psvPath.c_str()))
		paf::LocalFile::RemoveFile(psvPath.c_str());
	if (paf::LocalFile::IsFile(rawPath.c_str()))
		paf::LocalFile::RemoveFile(rawPath.c_str());
	if (buf != NULL)
		sce_paf_free(buf);
	return ret;
}

float gamedataExportGetProgress(void)
{
	if (s_exportProgress <= 100.0f) {
		if (s_exportObjectFormat == 0xB00A || s_exportObjectFormat == 0xB016)
			s_exportProgress = gamedataMtpGetProgress(s_exportTotalSize);
		else
			s_exportProgress = gamedataGetBackupProgress(s_exportTotalSize);
	}
	return s_exportProgress;
}

void gamedataExportResetProgress(void)
{
	s_exportTotalSize = 0;
	s_exportProgress = 0.0f;
}
