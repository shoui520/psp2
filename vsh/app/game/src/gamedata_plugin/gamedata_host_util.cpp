/*
 * SceGameDataPlugin: Host transfer utility functions
 * (0x81067f70..0x81068640).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <stdlib.h>
#include <std/string>
#include <file/localfile.h>
#include <dir/dir.h>
#include <kernel/sysmodule.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

#ifndef SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC
#define SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC 0x80000027u
#endif

extern "C" {
int scePowerIsPowerOnline(void);
int scePowerGetBatteryLifePercent(void);
int vshSblQafMgrIsAllowLoadPSPEmuWhiteList(void);
int consoleInfoAddInt(int32_t key, int32_t delta, int32_t flags);
int scePsmDrmKdcInit(uint32_t workSize, void *workBuf, const char *rootDir);
int SceDrmPsmKdc_2C124A9B(void);
int SceDrmPsmKdc_7EE0F1BC(void);
}

int32_t gamedataValidatePspFileName(const char *name);
int32_t gamedataRecreateDir(const char *path);
int32_t gamedataMtpHttpGetToFile(const char *url, const char *outPath);
int32_t gamedataEmuListExtractSpackage(const char *inPath, const char *outPath);
int32_t gamedataEmuListParseVersionFile(const char *path, EmuListVersionFile *out);
int32_t gamedataEmuListReadVersion(EmuListVersion *out);
int32_t gamedataEmuListConvertAndSave(const char *path, uint32_t version);
int32_t gamedataEmuListWriteVersion(const EmuListVersion *ver);
int32_t gamedataDeletePathRecursive(const char *path);
int32_t gamedataGetHostDeviceType(void);

/* 0x81067f70 */
bool gamedataTransferIsFatalError(int32_t err)
{
	if (err == (int32_t)0x8010480A ||
	    err == (int32_t)0x80104826 ||
	    err == (int32_t)0x80540005 ||
	    err == (int32_t)0x80540016 ||
	    err == (int32_t)0x8054001B ||
	    err == (int32_t)0x8054001F ||
	    err == (int32_t)0x80540020 ||
	    err == (int32_t)0x80540044 ||
	    err == (int32_t)0x8054002E ||
	    err == (int32_t)0x8054002D ||
	    err == (int32_t)0x80540034 ||
	    err == (int32_t)0x80558350 ||
	    err == (int32_t)0x80558228) {
		return true;
	}
	return false;
}

/* 0x81068002 */
bool gamedataTransferIsRetryableError(int32_t err)
{
	if (err == (int32_t)0x80104808 ||
	    err == (int32_t)0x8010481E ||
	    err == (int32_t)0x8010480C ||
	    err == (int32_t)0x8010480D ||
	    err == (int32_t)0x80104812 ||
	    err == (int32_t)0x80104816 ||
	    err == (int32_t)0x80104813 ||
	    err == (int32_t)0x80104827 ||
	    err == (int32_t)0x80558322 ||
	    err == (int32_t)0x80558355 ||
	    err == (int32_t)0x80105C19 ||
	    err == (int32_t)0x8010482A ||
	    err == (int32_t)0x8010482B ||
	    err == (int32_t)0x80101115 ||
	    err == (int32_t)0x80101113) {
		return true;
	}
	return false;
}

/* 0x810680be */
bool gamedataTransferIsIgnorableError(int32_t mode, int32_t err)
{
	if (mode == 0 && (err == (int32_t)0x80103A07 || err == (int32_t)0x80AF5022))
		return true;
	return false;
}

/* 0x810680e2 */
int32_t gamedataRemoveInvalidFilesInDir(const char *dirPath)
{
	paf::Dir dir;
	paf::DirEnt ent;
	int32_t ret = dir.Open(dirPath);
	if (ret < 0)
		return ret;

	for (;;) {
		int32_t r = dir.Read(&ent);
		if (r == (int32_t)0x80AF5902 || r < 0)
			break;
		if (ent.type == paf::DirEnt::Type_File) {
			if (gamedataValidatePspFileName(ent.name.c_str()) < 0) {
				paf::string fullPath = paf::string(dirPath) + "/" + ent.name;
				if (paf::LocalFile::RemoveFile(fullPath.c_str()) < 0)
					break;
			}
		}
	}

	dir.Close();
	return 0;
}

/* 0x8106831c */
bool gamedataCheckBatteryForTransfer(void)
{
	if (scePowerIsPowerOnline() > 0)
		return true;
	if (scePowerGetBatteryLifePercent() > 35)
		return true;
	return false;
}

/* 0x8106833a */
bool gamedataIsAllowLoadPspEmuWhiteList(void)
{
	bool allowed = false;
	if (vshSblQafMgrIsAllowLoadPSPEmuWhiteList() != 0)
		allowed = true;
	return allowed;
}

/* 0x8106834c */
int32_t gamedataUpdatePspEmuList(void)
{
	int32_t ret = gamedataRecreateDir("ux0:temp/game");
	if (ret < 0)
		return ret;

	ret = gamedataMtpHttpGetToFile(
		"http://vitacl.ww.dl.playstation.net/vitacl/ww/j/version.dat",
		"ux0:temp/game/tmp_version_s.txt");
	if (ret < 0)
		return ret;

	ret = gamedataEmuListExtractSpackage(
		"ux0:temp/game/tmp_version_s.txt",
		"ux0:temp/game/tmp_version.txt");
	if (ret < 0)
		return ret;

	EmuListVersionFile *verFile = (EmuListVersionFile *)sce_paf_malloc(sizeof(EmuListVersionFile));
	if (verFile == NULL)
		return (int32_t)0x80104802;

	ret = gamedataEmuListParseVersionFile("ux0:temp/game/tmp_version.txt", verFile);
	if (ret < 0)
		return ret;

	EmuListVersion curVer;
	if (gamedataEmuListReadVersion(&curVer) < 0 || curVer.formatVersion < 1 || verFile->header.version > curVer.version) {
		ret = gamedataMtpHttpGetToFile(verFile->url, "ux0:temp/game/tmp_idlist_s.txt");
		if (ret < 0)
			return ret;

		ret = gamedataEmuListExtractSpackage(
			"ux0:temp/game/tmp_idlist_s.txt",
			"ux0:temp/game/tmp_idlist.txt");
		if (ret < 0)
			return ret;

		ret = gamedataEmuListConvertAndSave("ux0:temp/game/tmp_idlist.txt", verFile->header.listMode);
		if (ret < 0)
			return ret;

		curVer.formatVersion = verFile->header.formatVersion;
		curVer.version = verFile->header.version;
		curVer.listMode = verFile->header.listMode;
		ret = gamedataEmuListWriteVersion(&curVer);
	}

	sce_paf_free(verFile);
	gamedataDeletePathRecursive("ux0:temp/game");
	return ret;
}

/* 0x81068468 */
int32_t gamedataTransferNotifyComplete(int32_t opCategory, bool isHost)
{
	int32_t hostType = gamedataGetHostDeviceType();
	int32_t key;

	if (opCategory == 0 || opCategory == 4) {
		if (isHost) {
			if (hostType == 1 || hostType == 10)
				key = 48;
			else if (hostType == 11)
				key = 189;
			else if (hostType == 8)
				key = 72;
			else
				key = 60;
		} else {
			if (hostType == 1 || hostType == 10)
				key = 96;
			else if (hostType == 11)
				key = 201;
			else if (hostType == 8)
				key = 120;
			else
				key = 108;
		}
	} else if (opCategory == 1 || opCategory == 5) {
		if (isHost) {
			if (hostType == 1 || hostType == 10)
				key = 49;
			else if (hostType == 11)
				key = 190;
			else if (hostType == 8)
				key = 73;
			else
				key = 61;
		} else {
			if (hostType == 1 || hostType == 10)
				key = 97;
			else if (hostType == 11)
				key = 202;
			else if (hostType == 8)
				key = 121;
			else
				key = 109;
		}
	} else {
		return 0;
	}

	return consoleInfoAddInt(key, 1, 0);
}

/* 0x81068508 */
int32_t gamedataSyncPsmDrmKdc(void)
{
	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
	if (ret < 0)
		return ret;

	void *buf = sce_paf_malloc(0x8000);
	if (buf == NULL) {
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		return (int32_t)0x80104802;
	}

	ret = scePsmDrmKdcInit(0x8000, buf, "ux0:psm");
	if (ret < 0) {
		sce_paf_free(buf);
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		return ret;
	}

	int32_t res = SceDrmPsmKdc_2C124A9B();
	if (res == (int32_t)0x808F0106 ||
	    res == (int32_t)0x808F04B0 ||
	    res == (int32_t)0x808F04B5 ||
	    res == (int32_t)0x808F04B7 ||
	    res == (int32_t)0x808F04B6 ||
	    res == (int32_t)0x808F04BB) {
		res = 0;
	}

	SceDrmPsmKdc_7EE0F1BC();
	sce_paf_free(buf);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
	return res;
}
