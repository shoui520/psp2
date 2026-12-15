/*
 * plus_local_backup.cpp: Local /savedata_backup management (0x8101E390..0x8101F7A8).
 */
#include "plus_local_backup.h"

#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <common/string_util.h>
#include <dir/dir.h>
#include <std/stdlib.h>
#include <std/string.h>

extern "C" {
extern int sceAppMgrGetUserDirPath(int type, char *outPath, SceSize maxLen);
extern int vshAppMgrCloudDataSetupKey(void *key);
extern int vshAppMgrLocalBackupGetOfflineId(void *offlineId, SceUInt32 *checkWord);
}

#define PLUS_LOCAL_ERR_BAD_TITLE_ID	-2146416415	/* 0x801048E1 */
#define PLUS_LOCAL_ERR_WRONG_ACCOUNT	-2146416412	/* 0x801048E4 */
#define PLUS_LOCAL_ERR_NOT_FOUND	-2146416420	/* 0x801048DC */

static inline __attribute__((always_inline)) bool plusLocalIsValidTitleId(const paf::string &titleId)
{
	if (titleId.size() != 9U)
		return false;
	const char *s = titleId.c_str();
	for (int i = 0; i < 4; ++i) {
		if (s[i] < 'A' || s[i] > 'Z')
			return false;
	}
	for (int i = 4; i < 9; ++i) {
		if (s[i] < '0' || s[i] > '9')
			return false;
	}
	return true;
}

/* 0x8101E390 */
static int plusLocalGetBackupDir(paf::string &outDir)
{
	outDir.clear();
	char buf[32];
	sce_paf_memset(buf, 0, sizeof(buf));
	int ret = sceAppMgrGetUserDirPath(2, buf, sizeof(buf));
	if (ret < 0)
		return ret;
	outDir = buf;
	outDir += "/savedata_backup";
	return 0;
}

/* 0x8101E456 */
static int plusLocalFindBackupFile(const paf::string &dirPath, const paf::string &titleId,
				   paf::string &outName)
{
	outName.clear();
	if (!paf::LocalFile::Exists(dirPath.c_str()))
		return PLUS_LOCAL_ERR_NOT_FOUND;

	paf::Dir dir;
	int ret = dir.Open(dirPath.c_str());
	if (ret < 0)
		return ret;

	for (;;) {
		paf::DirEnt entry;
		int r = dir.Read(&entry);
		if (r == 0 && entry.type == paf::DirEnt::Type_File && entry.name.size() == 31U) {
			if (entry.name.substr(0, 9) == titleId) {
				outName = entry.name;
				break;
			}
		}
		if (r != 0)
			break;
	}
	dir.Close();
	return outName.empty() ? PLUS_LOCAL_ERR_NOT_FOUND : 0;
}

/* 0x8101E58A */
static paf::string plusLocalExtractAccountTag(const paf::string &fileName)
{
	if (fileName.size() != 31U)
		return paf::string("");
	SceSize under = fileName.rfind("_", paf::string::npos, 1);
	SceSize dot = fileName.rfind(".", paf::string::npos, 1);
	if (under == paf::string::npos || dot == paf::string::npos || under == dot)
		return paf::string("");
	return fileName.substr(under + 1U, dot - under - 1U);
}

/* 0x8101E644 */
static int plusLocalGetCurrentAccountTag(paf::string &outTag)
{
	outTag.clear();
	SceUInt8 keyBuf[24];
	sce_paf_memset(keyBuf, 0, sizeof(keyBuf));
	int ret = vshAppMgrCloudDataSetupKey(keyBuf);
	SceUInt32 accountVal = 0;
	if (ret != 0) {
		if (ret == static_cast<int>(0x80800080)) {
			SceUInt64 offlineId = 0;
			SceUInt32 checkWord = 0;
			ret = vshAppMgrLocalBackupGetOfflineId(&offlineId, &checkWord);
			if (ret < 0)
				return ret;
			accountVal = checkWord;
		} else if (ret < 0) {
			return ret;
		}
	}
	outTag = paf::common::FormatString("%08X", accountVal);
	return 0;
}

/* 0x8101E6F0 */
int plusLocalBackupGetStat(const paf::string &titleId, PlusLocalBackupInfo *outInfo)
{
	sce_paf_memset(outInfo, 0, sizeof(PlusLocalBackupInfo));
	if (!plusLocalIsValidTitleId(titleId))
		return PLUS_LOCAL_ERR_BAD_TITLE_ID;

	paf::string dirPath;
	int ret = plusLocalGetBackupDir(dirPath);
	if (ret < 0)
		return ret;

	paf::string fileName;
	ret = plusLocalFindBackupFile(dirPath, titleId, fileName);
	if (ret < 0)
		return ret;

	paf::string fullPath = dirPath + "/" + fileName;
	ret = paf::LocalFile::Getstat(fullPath.c_str(), &outInfo->stat);
	if (ret < 0)
		return ret;

	SceUInt32 parsedSize = 0;
	if (fileName.size() == 31U) {
		SceSize firstUnder = fileName.find("_");
		SceSize lastUnder = fileName.rfind("_", paf::string::npos, 1);
		if (firstUnder != paf::string::npos && lastUnder != paf::string::npos &&
		    firstUnder != lastUnder) {
			paf::string sizeStr = fileName.substr(firstUnder + 1U, lastUnder - firstUnder - 1U);
			SceSize nz = 0;
			while (nz < sizeStr.size() && sizeStr.c_str()[nz] == '0')
				++nz;
			sizeStr = sizeStr.substr(nz, sizeStr.size() - nz);
			parsedSize = static_cast<SceUInt32>(sce_paf_atoll(sizeStr.c_str()));
		}
	}
	outInfo->backupSize = parsedSize;

	paf::string fileAcc = plusLocalExtractAccountTag(fileName);
	if (fileAcc != "00000000") {
		paf::string curAcc;
		ret = plusLocalGetCurrentAccountTag(curAcc);
		if (ret < 0)
			return ret;
		if (fileAcc != curAcc)
			return PLUS_LOCAL_ERR_WRONG_ACCOUNT;
	}
	return 0;
}

/* 0x8101ECAC */
int plusLocalBackupOpenFile(const paf::string &titleId)
{
	if (!plusLocalIsValidTitleId(titleId))
		return PLUS_LOCAL_ERR_BAD_TITLE_ID;

	paf::string dirPath;
	int ret = plusLocalGetBackupDir(dirPath);
	if (ret < 0)
		return ret;

	paf::string fileName;
	ret = plusLocalFindBackupFile(dirPath, titleId, fileName);
	if (ret < 0)
		return ret;

	paf::string fileAcc = plusLocalExtractAccountTag(fileName);
	if (fileAcc != "00000000") {
		paf::string curAcc;
		ret = plusLocalGetCurrentAccountTag(curAcc);
		if (ret < 0)
			return ret;
		if (fileAcc != curAcc)
			return PLUS_LOCAL_ERR_WRONG_ACCOUNT;
	}

	paf::string fullPath = dirPath + "/" + fileName;
	return sceIoOpen(fullPath.c_str(), SCE_O_RDONLY, 4);
}

/* 0x8101F118 */
static int plusLocalRemoveBackupFile(const paf::string &dirPath, const paf::string &fileName)
{
	paf::string origPath = dirPath + "/" + fileName;
	paf::string tmpPath = dirPath + "/_" + fileName;

	if (paf::LocalFile::Exists(tmpPath.c_str())) {
		int r = paf::LocalFile::RemoveFile(tmpPath.c_str());
		if (r < 0)
			return r;
	}
	int ret = paf::LocalFile::RenameFile(origPath.c_str(), tmpPath.c_str());
	if (ret < 0)
		return ret;
	ret = paf::LocalFile::RemoveFile(tmpPath.c_str());
	return (ret < 0) ? ret : 0;
}

/* 0x8101F52E */
int plusLocalBackupDeleteForUser(const paf::string &titleId, const paf::string &userDir)
{
	paf::string dirPath = paf::common::FormatString("%s/%s/%s", "ux0:user",
							userDir.c_str(), "savedata_backup");
	paf::string fileName;
	int ret = plusLocalFindBackupFile(dirPath, titleId, fileName);
	if (ret < 0)
		return ret;
	ret = plusLocalRemoveBackupFile(dirPath, fileName);
	return (ret < 0) ? ret : 0;
}

/* 0x8101F62E */
int plusLocalBackupDelete(const paf::string &titleId)
{
	if (!plusLocalIsValidTitleId(titleId))
		return PLUS_LOCAL_ERR_BAD_TITLE_ID;

	char userPathBuf[32];
	sce_paf_memset(userPathBuf, 0, sizeof(userPathBuf));
	int ret = sceAppMgrGetUserDirPath(2, userPathBuf, sizeof(userPathBuf));
	if (ret < 0)
		return ret;

	paf::string fullUserPath(userPathBuf);
	SceSize slash = fullUserPath.rfind("/", paf::string::npos, 1);
	paf::string userId = fullUserPath.substr(slash + 1U, fullUserPath.size() - slash);
	ret = plusLocalBackupDeleteForUser(titleId, userId);
	return (ret < 0) ? ret : 0;
}
