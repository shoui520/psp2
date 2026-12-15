/*
 * job_restore_local_backup.cpp: Job_RestoreLocalBackup (0x8100D50C..0x8100E248).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <job/job.h>
#include <appmgr.h>
#include <kernel/libkernel.h>

#include "plus_jobs.h"
#include "plus_savedata_exec.h"
#include "plus_local_backup.h"
#include "plus_file_copy.h"

#define ONLINE_STORAGE_ERR_INVALID_ARG		((int)0x80108103)
#define ONLINE_STORAGE_ERR_NO_SPACE		((int)0x8010810C)
#define ONLINE_STORAGE_ERR_NO_SAVEDATA_DIR	((int)0x8010810D)
#define APPMGR_ERR_LOCAL_BACKUP_NOT_FOUND	((int)0x8080008C)

extern "C" {
int sceAppMgrGetUserDirPath(int driveId, char *outPath, SceSize bufSize);
int vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *titleId, int flags);
}

static paf::Plugin *s_restorePlugin = NULL;
static paf::string s_restoreTitleId;

/* 0x8100E1E4 */
static void onRestoreLocalBackupFinished(int result)
{
	if (s_restorePlugin != NULL)
		s_restorePlugin->Notify(result);
	onlineStorageRequestUnload();
}

/* 0x8100E094 */
int onlineStorageInitRestoreTarget(const char *titleId)
{
	s_restoreTitleId = (titleId != NULL) ? titleId : "";
	return 0;
}

/* 0x8100E0B6 */
int onlineStorageStartRestoreJob(paf::Plugin *plugin, paf::job::JobQueue *queue)
{
	if (plugin == NULL || queue == NULL)
		return ONLINE_STORAGE_ERR_INVALID_ARG;

	s_restorePlugin = plugin;
	Job_RestoreLocalBackup *job = new Job_RestoreLocalBackup(s_restoreTitleId.c_str(),
								 onRestoreLocalBackupFinished);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (item.get() == NULL)
		return ONLINE_STORAGE_ERR_INVALID_ARG;
	return queue->Enqueue(item);
}

/* 0x8100D50C / 0x8100D540 */
Job_RestoreLocalBackup::Job_RestoreLocalBackup(const char *titleId, FinishCallback cb)
	: paf::job::JobItem("Job_RestoreLocalBackup", NULL),
	  m_titleId((titleId != NULL) ? titleId : ""),
	  m_callback(cb)
{
}

Job_RestoreLocalBackup::~Job_RestoreLocalBackup()
{
}

/* 0x8100D57A */
int Job_RestoreLocalBackup::CheckFreeSpaceForRestore(const char *saveDirName)
{
	PlusLocalBackupInfo info;
	paf::string dirStr(saveDirName);
	int ret = plusLocalBackupGetStat(dirStr, &info);
	if (ret < 0)
		return ret;

	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	SceUInt32 reqBytes = (SceUInt32)info.backupSize << 10;
	ret = plusGetDeviceSpace("ux0:", &maxSize, &freeSize);
	if (ret < 0)
		return ret;
	if ((SceUInt64)reqBytes > freeSize)
		return ONLINE_STORAGE_ERR_NO_SPACE;
	return 0;
}

/* 0x8100D6C2 */
int Job_RestoreLocalBackup::BuildRestoreDirPath(const int &kind, const char *saveDirName,
						paf::string *outPath)
{
	char userDir[32];
	sceClibMemset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;

	paf::string sub;
	if (kind == 1) {
		paf::string prefix("/savedata_plus/work/");
		paf::string name(saveDirName);
		sub = prefix + name;
	} else if (kind == 0) {
		paf::string prefix("/savedata/");
		paf::string name(saveDirName);
		sub = prefix + name;
	}

	if (outPath != NULL) {
		paf::string base(userDir);
		*outPath = base + sub;
	}
	return 0;
}

/* 0x8100DA88 */
int Job_RestoreLocalBackup::Run(void)
{
	paf::string saveDirName;
	int ret = onlineStorageGetParentTitleId(m_titleId.c_str(), &saveDirName);
	if (ret < 0)
		return ret;
	if (saveDirName.empty())
		return ONLINE_STORAGE_ERR_NO_SAVEDATA_DIR;

	paf::string tmpPrefix("ux0:temp/game/TMP_");
	paf::string tmpPath = tmpPrefix + saveDirName;
	if (paf::Dir::IsDirectory(tmpPath.c_str())) {
		int rm = paf::Dir::RemoveRecursive(tmpPath.c_str());
		if (rm < 0 && ret == 0)
			ret = rm;
	}

	paf::string workPath;
	int kindWork = 1;
	int wr = BuildRestoreDirPath(kindWork, saveDirName.c_str(), &workPath);
	if (wr >= 0) {
		if (paf::Dir::IsDirectory(workPath.c_str())) {
			int rm = paf::Dir::RemoveRecursive(workPath.c_str());
			if (rm < 0 && ret == 0)
				ret = rm;
		}
	} else if (ret == 0) {
		ret = wr;
	}

	paf::string savePath;
	int kindSave = 0;
	int sr = BuildRestoreDirPath(kindSave, saveDirName.c_str(), &savePath);
	if (sr < 0 && ret == 0)
		ret = sr;
	if (ret < 0)
		return ret;

	ret = CheckFreeSpaceForRestore(saveDirName.c_str());
	if (ret < 0)
		return ret;

	ret = plusRestoreLocalBackup(saveDirName.c_str(), NULL, NULL, NULL);
	if (ret < 0) {
		if (paf::Dir::IsDirectory(workPath.c_str()))
			paf::Dir::RemoveRecursive(workPath.c_str());
		return ret;
	}

	bool createdTempGame = false;
	if (!paf::Dir::IsDirectory("ux0:temp/game")) {
		ret = paf::Dir::CreateRecursive("ux0:temp/game", 6);
		if (ret < 0) {
			if (paf::Dir::IsDirectory(workPath.c_str()))
				paf::Dir::RemoveRecursive(workPath.c_str());
			return ret;
		}
		createdTempGame = true;
	}

	if (paf::Dir::IsDirectory(savePath.c_str())) {
		ret = onlineStorageRenameFileIfExists(savePath.c_str(), tmpPath.c_str());
		if (ret < 0) {
			onlineStorageRenameFileIfExists(tmpPath.c_str(), savePath.c_str());
			paf::Dir::RemoveRecursive(workPath.c_str());
			return ret;
		}
	}

	ret = onlineStorageRenameFileIfExists(workPath.c_str(), savePath.c_str());
	if (ret < 0) {
		paf::Dir::RemoveRecursive(savePath.c_str());
		onlineStorageRenameFileIfExists(tmpPath.c_str(), savePath.c_str());
		paf::Dir::RemoveRecursive(workPath.c_str());
		return ret;
	}

	char shortId[16];
	sceClibMemset(shortId, 0, sizeof(shortId));
	sce_paf_strncpy(shortId, saveDirName.c_str(), 10);
	int rmTarget = vshAppMgrSaveDataLocalBackupTargetRemoveItem(shortId, 0);
	if (rmTarget < 0 && rmTarget != APPMGR_ERR_LOCAL_BACKUP_NOT_FOUND) {
		paf::Dir::RemoveRecursive(savePath.c_str());
		onlineStorageRenameFileIfExists(tmpPath.c_str(), savePath.c_str());
		return rmTarget;
	}

	if (paf::Dir::IsDirectory(tmpPath.c_str()))
		paf::Dir::RemoveRecursive(tmpPath.c_str());
	if (createdTempGame)
		paf::Dir::RemoveRecursive("ux0:temp/game");
	return 0;
}

/* 0x8100E086 */
void Job_RestoreLocalBackup::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result);
}
