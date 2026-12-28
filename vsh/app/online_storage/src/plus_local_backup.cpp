/*
 * plus_local_backup.cpp: Local /savedata_backup management (0x8101E390..0x8101F7A8).
 */
#include "plus_local_backup.h"
#ifdef PLUS_LOCAL_BACKUP_ENABLE_FULL
PAF_VECTOR_INLINE_DTOR(PlusLocalBackupEntry)
#endif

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
#ifdef PLUS_LOCAL_BACKUP_ENABLE_FULL
extern int sceAppMgrUpdateSaveDataParam(const char *path);
extern int sceAppMgrUmount(const char *mountPoint);
extern int vshAppMgrIsExclusiveProcessRunning(const char *titleId);
extern int vshAppMgrCloudDataSrcMount(int mode, const char *titleId, char *mountPoint);
extern SceInt32 plusCalcDirSize(const char *devPath, const char *dirPath,
				SceUInt64 *outSize, SceUInt64 defaultClusterSize);
#endif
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

#ifdef PLUS_LOCAL_BACKUP_ENABLE_FULL

#include <std/algorithm>

#define PLUS_LOCAL_ERR_EXCLUSIVE	((int)0x801048CC)
#define PLUS_LOCAL_MAX_BACKUP_COUNT	10u
#define PLUS_LOCAL_MAX_BACKUP_BYTES	(50ULL * 1024ULL * 1024ULL)

/* 0x81032946 */
static bool plusLocalBackupEntryNewer(const PlusLocalBackupEntry &a,
				      const PlusLocalBackupEntry &b)
{
	return b.mtimeTick < a.mtimeTick;
}

/* 0x81030014 */
int plusLocalBackupGetSaveDataPath(int storageType, const paf::string &titleId,
				   paf::string &outPath)
{
	outPath.clear();
	if (storageType != 0) {
		char userDir[32];
		sce_paf_memset(userDir, 0, sizeof(userDir));
		int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret < 0)
			return ret;
		outPath = paf::string(userDir) + "/savedata/" + titleId;
	} else {
		outPath = paf::string("grw0:savedata") + "/" + titleId;
	}
	return 0;
}

/* 0x81030c62 */
int plusLocalBackupPrune(SceUInt32 *outTotalSize)
{
	paf::string backupDir;
	int ret = plusLocalGetBackupDir(backupDir);
	if (ret < 0)
		return ret;

	paf::vector<PlusLocalBackupEntry> entries;
	paf::Dir dir;
	ret = dir.Open(backupDir.c_str());
	if (ret < 0) {
		dir.Close();
		return ret;
	}

	for (;;) {
		paf::DirEnt dent;
		ret = dir.Read(&dent);
		if (ret != 0 || dent.type != paf::DirEnt::Type_File)
			break;
		if (dent.name == "list.dat")
			continue;

		paf::string fullPath = backupDir + "/" + dent.name;
		bool valid = false;
		if (dent.name.c_str()[0] != '_' &&
		    dent.name.size() == 31U &&
		    dent.name.c_str()[9] == '_' &&
		    dent.name.c_str()[18] == '_' &&
		    dent.name.substr(27, 4) == ".dat" &&
		    plusLocalIsValidTitleId(dent.name.substr(0, 9))) {
			paf::string sizePart = dent.name.substr(10, 8);
			valid = !sizePart.empty();
			for (SceSize i = 0; i < sizePart.size(); ++i) {
				char c = sizePart.c_str()[i];
				if (c < '0' || c > '9') {
					valid = false;
					break;
				}
			}
		}

		if (!valid) {
			ret = paf::LocalFile::RemoveFile(fullPath.c_str());
			if (ret < 0) {
				dir.Close();
				return ret;
			}
			continue;
		}

		paf::LocalFileStat st;
		ret = paf::LocalFile::Getstat(fullPath.c_str(), &st);
		if (ret < 0) {
			dir.Close();
			return ret;
		}

		PlusLocalBackupEntry item;
		sce_paf_memset(&item, 0, sizeof(item));
		sce_paf_strncpy(item.path, fullPath.c_str(), sizeof(item.path) - 1U);
		item.mtimeTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(st.st_mtime);
		item.size = (SceUInt64)st.st_size;
		entries.push_back(item);
	}
	dir.Close();

	paf::sort(entries.begin(), entries.end(), plusLocalBackupEntryNewer);

	if (entries.size() > PLUS_LOCAL_MAX_BACKUP_COUNT) {
		for (SceSize i = PLUS_LOCAL_MAX_BACKUP_COUNT; i < entries.size(); ++i) {
			ret = paf::LocalFile::RemoveFile(entries[i].path);
			if (ret < 0)
				return ret;
		}
		entries.erase(entries.begin() + PLUS_LOCAL_MAX_BACKUP_COUNT, entries.end());
	}

	if (entries.size() > 1U) {
		SceUInt64 total = 0;
		SceSize keep = entries.size();
		for (SceSize i = 0; i < entries.size(); ++i) {
			total += entries[i].size;
			if (i > 0U && total > PLUS_LOCAL_MAX_BACKUP_BYTES) {
				ret = paf::LocalFile::RemoveFile(entries[i].path);
				if (ret < 0)
					return ret;
				if (keep == entries.size())
					keep = i;
			}
		}
		if (keep < entries.size())
			entries.erase(entries.begin() + keep, entries.end());
	}

	if (outTotalSize != NULL) {
		SceUInt64 total = 0;
		for (SceSize i = 0; i < entries.size(); ++i)
			total += entries[i].size;
		*outTotalSize = (SceUInt32)total;
	}
	return 0;
}

/* 0x81031440 */
int plusLocalBackupCommit(const paf::string &tmpPath, const paf::string &titleId,
			  SceUInt32 size, SceUInt32 accountId)
{
	if (!paf::LocalFile::Exists(tmpPath.c_str()))
		return PLUS_LOCAL_ERR_NOT_FOUND;
	if (!plusLocalIsValidTitleId(titleId))
		return PLUS_LOCAL_ERR_BAD_TITLE_ID;

	paf::string fileName = paf::common::FormatString("%s_%08u_%08X.dat",
							 titleId.c_str(), size, accountId);
	paf::string backupDir;
	int ret = plusLocalGetBackupDir(backupDir);
	if (ret < 0)
		return ret;

	if (!paf::LocalFile::Exists(backupDir.c_str()))
		paf::Dir::CreateRecursive(backupDir.c_str(), 6);

	paf::string dstPath = backupDir + "/" + fileName;
	paf::string existingName;
	paf::string oldTmpPath;
	plusLocalFindBackupFile(backupDir, titleId, existingName);
	if (!existingName.empty()) {
		paf::string oldPath = backupDir + "/" + existingName;
		oldTmpPath = backupDir + "/_" + existingName;
		if (paf::LocalFile::Exists(oldTmpPath.c_str())) {
			ret = paf::LocalFile::RemoveFile(oldTmpPath.c_str());
			if (ret < 0)
				return ret;
		}
		ret = paf::LocalFile::RenameFile(oldPath.c_str(), oldTmpPath.c_str());
		if (ret < 0)
			return ret;
	}

	ret = paf::LocalFile::RenameFile(tmpPath.c_str(), dstPath.c_str());
	if (ret < 0)
		return ret;
	if (!oldTmpPath.empty()) {
		ret = paf::LocalFile::RemoveFile(oldTmpPath.c_str());
		if (ret < 0)
			return ret;
	}
	ret = plusLocalBackupPrune(NULL);
	return (ret < 0) ? ret : 0;
}

/* 0x810324e2 */
int plusLocalBackupGetSourceSize(const paf::string &titleId, int storageType,
				 SceUInt64 *outSize)
{
	*outSize = 0;
	if (storageType == 0)
		sceAppMgrUpdateSaveDataParam("grw0:savedata");

	char titleBuf[16];
	sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
	sce_paf_strncpy(titleBuf, titleId.c_str(), 9);
	if (vshAppMgrIsExclusiveProcessRunning(titleBuf) != 0)
		return PLUS_LOCAL_ERR_EXCLUSIVE;

	int mountMode = (storageType == 0) ? 1 : (storageType == 1) ? 2 : (storageType == 2) ? 3 : 0;
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	int ret = vshAppMgrCloudDataSrcMount(mountMode, titleBuf, mountPoint);
	if (ret < 0)
		return ret;

	if (vshAppMgrIsExclusiveProcessRunning(titleBuf) != 0) {
		ret = PLUS_LOCAL_ERR_EXCLUSIVE;
	} else {
		paf::string savePath;
		ret = plusLocalBackupGetSaveDataPath(storageType, titleId, savePath);
		if (ret >= 0)
			ret = plusCalcDirSize(savePath.c_str(), mountPoint, outSize, 0);
	}
	if (mountPoint[0] != '\0')
		sceAppMgrUmount(mountPoint);
	return ret;
}

/* 0x81032622 */
int plusLocalBackupCheckStatus(int storageType, const paf::string &titleId, bool *outMatches)
{
	*outMatches = false;
	if (!plusLocalIsValidTitleId(titleId))
		return PLUS_LOCAL_ERR_BAD_TITLE_ID;

	paf::string savePath;
	int ret = plusLocalBackupGetSaveDataPath(storageType, titleId, savePath);
	if (ret < 0)
		return ret;

	paf::LocalFileStat srcStat;
	sce_paf_memset(&srcStat, 0, sizeof(srcStat));
	ret = paf::LocalFile::Getstat(savePath.c_str(), &srcStat);
	if (ret < 0)
		return ret;

	PlusLocalBackupInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	ret = plusLocalBackupGetStat(titleId, &info);
	if (ret >= 0) {
		*outMatches = (srcStat.st_mtime.m_year == info.stat.st_mtime.m_year &&
			       srcStat.st_mtime.m_month == info.stat.st_mtime.m_month &&
			       srcStat.st_mtime.m_day == info.stat.st_mtime.m_day &&
			       srcStat.st_mtime.m_hour == info.stat.st_mtime.m_hour &&
			       srcStat.st_mtime.m_minute == info.stat.st_mtime.m_minute &&
			       srcStat.st_mtime.m_second == info.stat.st_mtime.m_second &&
			       srcStat.st_mtime.m_microsecond == info.stat.st_mtime.m_microsecond);
		return 0;
	}
	if (ret == PLUS_LOCAL_ERR_NOT_FOUND) {
		*outMatches = false;
		return 0;
	}
	return ret;
}

/* 0x810328c4 */
int plusLocalBackupGetAccountId(SceUInt32 *outAccountId)
{
	*outAccountId = 0;
	SceUInt8 keyBuf[24];
	sce_paf_memset(keyBuf, 0, sizeof(keyBuf));
	int ret = vshAppMgrCloudDataSetupKey(keyBuf);
	SceUInt32 accountId = 0;
	if (ret != 0) {
		if (ret == static_cast<int>(0x80800080)) {
			SceUInt64 offlineId = 0;
			SceUInt32 checkWord = 0;
			ret = vshAppMgrLocalBackupGetOfflineId(&offlineId, &checkWord);
			if (ret < 0)
				return ret;
			accountId = checkWord;
		} else if (ret < 0) {
			return ret;
		}
	}
	*outAccountId = accountId;
	return 0;
}
#endif
