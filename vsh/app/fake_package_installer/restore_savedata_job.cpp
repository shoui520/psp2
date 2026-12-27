/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): Job_RestorePsp2Savedata
 * (RESTSD, CEX 0x81015D04..0x810161DA / TOOL 0x81016344..0x810174A0) and RIF
 * filename helpers (RIFDAT, 0x810161DA..0x81016886).
 */
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <plugin.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <livespace_db/appinfo_sclient_g.h>
#include "fpkg_common.h"

#if FW_TYPE_TOOL
#include <module/module.h>
#include "tool_savedata.h"
extern "C" {
int SceBackupRestore_1D5DF024(float *outProgress);
int SceBackupRestore_341A830A(const char *srcPath, const char *category,
			      uint64_t *outSize, int mode);
int SceBackupRestore_9DD405DE(const char *srcPath, const char *category,
			      void *optList);
}
#endif

#define FPKG_RESTORE_TEMP_DIR		"ux0:temp/game/fpkginst_sdcp_img"
#define FPKG_RESTORE_MAX_UID		0x3F
#define FPKG_IO_DEVCTL_FREE_SPACE	0x3001


Job_RestorePsp2Savedata::Job_RestorePsp2Savedata(const char *srcPath, int targetUid,
						 FpkgSavedataJobCallback callback)
	: Psp2SavedataJob("Job_RestorePsp2Savedata", srcPath, NULL, targetUid, 0, callback),
	  m_bxceModule(NULL), m_brModule(NULL)
{
	int initState = 0;
	SetState(initState);
}

Job_RestorePsp2Savedata::~Job_RestorePsp2Savedata()
{
#if FW_TYPE_TOOL
	if (m_brModule != NULL) {
		operator delete(static_cast<void *>(m_brModule));
		m_brModule = NULL;
	}
	if (m_bxceModule != NULL) {
		operator delete(static_cast<void *>(m_bxceModule));
		m_bxceModule = NULL;
	}
#endif
}

void Job_RestorePsp2Savedata::GetProgress(float *outProgress)
{
	if (outProgress == NULL)
		return;
	float p = 0.0f;
	switch (m_state) {
	case -1:
		p = m_progress;
		break;
	case 0:
		p = 1.0f;
		break;
	case 1:
#if FW_TYPE_TOOL
		{
			float progress = 0.0f;
			int ret = SceBackupRestore_1D5DF024(&progress);
			if (ret < 0)
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) BRGetProgressOfRestoreHostFs = 0x%08x\n",
					      "FPKG", "RESTSD", "GetProgress", 518, ret);
			if (progress > 1.0f)
				progress = 1.0f;
			p = progress * 83.0f + 2.0f;
		}
#else
		p = 2.0f;
#endif
		break;
	case 2:
		p = 85.0f;
		break;
	case 3:
		p = 90.0f;
		break;
	case 4:
		p = 100.0f;
		break;
	default:
		break;
	}
	if (p < m_progress)
		p = m_progress;
	*outProgress = p;
	m_progress = p;
}

int Job_RestorePsp2Savedata::CheckTargetSavedataFormat(void)
{
	static const char *const kFiles[2] = {
		"/savedata.psvimg",
		"/savedata.psvmd"
	};
	for (int i = 0; i < 2; i++) {
		paf::string path = m_srcPath + paf::string(kFiles[i]);
		if (!paf::LocalFile::IsFile(path.c_str())) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Not Exist File: %s\n",
				      "FPKG", "RESTSD", "CheckTargetSavedataFormat", 265,
				      path.c_str());
			return FPKG_ERROR_FILE_NOT_FOUND;
		}
	}
	return 0;
}

#if FW_TYPE_TOOL
int Job_RestorePsp2Savedata::InitializeBackupRestore(void)
{
	if (m_bxceModule == NULL) {
		m_bxceModule = new paf::Module("vs0:sys/external/bXCe.suprx", 0, 0, 0);
	}
	if (m_brModule == NULL) {
		m_brModule = new paf::Module("vs0:vsh/common/backup_restore.suprx", 0, 0, 0);
	}
	if (m_bxceModule == NULL || m_brModule == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) load failed / bxce = 0x%08x, br = 0x%08x",
			      "FPKG", "RESTSD", "InitializeBackupRestore", 220,
			      m_bxceModule, m_brModule);
		if (m_brModule != NULL) {
			operator delete(static_cast<void *>(m_brModule));
			m_brModule = NULL;
		}
		if (m_bxceModule != NULL) {
			operator delete(static_cast<void *>(m_bxceModule));
			m_bxceModule = NULL;
		}
		return FPKG_ERROR_ALLOC_FAILED;
	}
	return 0;
}

int Job_RestorePsp2Savedata::CheckStorageSpace(const char *srcPath)
{
	struct {
		uint64_t freeSize;
		uint64_t maxSize;
		uint64_t clusterSize;
	} devInfo;
	sceClibMemset(&devInfo, 0, sizeof(devInfo));

	int ret = sceIoDevctl("ux0:", FPKG_IO_DEVCTL_FREE_SPACE, NULL, 0,
			      &devInfo, sizeof(devInfo));
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoDevCtl = 0x%08x\n",
			      "FPKG", "RESTSD", "CheckStorageSpace", 283, ret);
		return ret;
	}

	uint64_t decompSize = 0;
	ret = SceBackupRestore_341A830A(srcPath, "savedata", &decompSize, 0);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) BRGetDecompressedSizeHostFs = 0x%08x\n",
			      "FPKG", "RESTSD", "CheckStorageSpace", 290, ret);
		return ret;
	}

	if (devInfo.maxSize < decompSize) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) size_storage = %llu, size_decompressed = %llu\n",
			      "FPKG", "RESTSD", "CheckStorageSpace", 295,
			      devInfo.maxSize, decompSize);
		return FPKG_ERROR_NO_SPACE;
	}
	return 0;
}

int Job_RestorePsp2Savedata::FindFileRecursive(const char *dirPath, const char *targetName,
					       paf::string *outPath)
{
	paf::Dir dir;
	int ret = dir.Open(dirPath);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Open = 0x%08x, path = %s\n",
			      "FPKG", "RESTSD", "FindFileRecursive", 611, ret, dirPath);
	} else {
		paf::DirEnt ent;
		for (;;) {
			ret = dir.Read(&ent);
			if (ret < 0) {
				if (ret == SCE_PAF_ERROR_DIR_NO_MORE_ENTRY)
					ret = 0;
				else
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Read = 0x%08x, path = %s\n",
						      "FPKG", "RESTSD", "FindFileRecursive", 623, ret, dirPath);
				break;
			}
			if (ent.type == paf::DirEnt::Type_Dir) {
				ret = FindFileRecursive((paf::string(dirPath) + "/" + ent.name).c_str(),
							targetName, outPath);
				if (ret < 0 || (outPath != NULL && !outPath->empty()))
					break;
			} else if (ent.type == paf::DirEnt::Type_File && ent.name == paf::string(targetName)) {
				if (outPath != NULL)
					*outPath = paf::string(dirPath) + "/" + ent.name;
				ret = 0;
				break;
			}
		}
	}
	dir.Close();
	return ret;
}

int Job_RestorePsp2Savedata::GetTitleIdFromParamSfo(const char *sfoPath,
						    paf::string *outTitleId,
						    bool verifySigned)
{
	FpkgParamSfoUtil util;
	int ret = util.Load(sfoPath, verifySigned);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ParamSfoUtil::Load = 0x%08x, path = %s\n",
			      "FPKG", "RESTSD", "GetTitleIdFromParamSfo", 569,
			      ret, sfoPath);
		return ret;
	}

	const char *val = NULL;
	int getRet = util.GetValue("PARENT_DIRECTORY", &val);
	if (getRet >= 0) {
		if (outTitleId != NULL)
			*outTitleId = paf::string(val != NULL ? val : "");
	} else {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ParamSfoUtil::GetValue = 0x%08x\n",
			      "FPKG", "RESTSD", "GetTitleIdFromParamSfo", 577,
			      getRet);
	}

	int unloadRet = util.Unload();
	if (getRet < 0)
		return getRet;
	if (unloadRet < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ParamSfoUtil::Unload = 0x%08x\n",
			      "FPKG", "RESTSD", "GetTitleIdFromParamSfo", 592,
			      unloadRet);
		return unloadRet;
	}
	return 0;
}

int Job_RestorePsp2Savedata::GetSavedataId(const char *sfoPath, paf::string *outTitleId)
{
	paf::string titleId;
	int ret = GetTitleIdFromParamSfo(sfoPath, &titleId, false);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) GetTitleIdFromParamSfo = 0x%08x\n",
			      "FPKG", "RESTSD", "GetSavedataId", 466, ret);
		return ret;
	}
	if (titleId.empty()) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) title_id is empty.\n",
			      "FPKG", "RESTSD", "GetSavedataId", 471);
		return FPKG_ERROR_INVALID_TITLE_ID_SD;
	}

	size_t pos = titleId.find("/", 0, 1);
	if (pos == 0)
		titleId.erase(pos, 1);
	pos = titleId.rfind("/", paf::string::npos, 1);
	if (pos == titleId.size() - 1)
		titleId.erase(pos, 1);
	if (outTitleId != NULL)
		*outTitleId = titleId;
	return 0;
}

int Job_RestorePsp2Savedata::MoveSaveData(void)
{
	paf::string savedataId;
	{
		paf::string path;
		int ret = FindFileRecursive(FPKG_RESTORE_TEMP_DIR, "param.sfo", &path);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** 0x%08x\n",
				      "FPKG", "RESTSD", "MoveSaveData", 346, ret);
			return ret;
		}
		if (path.empty()) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** not found %s in %s.\n",
				      "FPKG", "RESTSD", "MoveSaveData", 350, "param.sfo", FPKG_RESTORE_TEMP_DIR);
			return FPKG_ERROR_FILE_NOT_FOUND;
		}
		size_t pos = path.rfind("sce_sys/param.sfo", paf::string::npos, sce_paf_strlen("sce_sys/param.sfo"));
		if (pos != paf::string::npos)
			path.erase(pos, paf::string::npos);
		ret = GetSavedataId(path.c_str(), &savedataId);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** 0x%08x\n",
				      "FPKG", "RESTSD", "MoveSaveData", 367, ret);
			return ret;
		}
	}

	LsdbAppInfoPtr appInfo(new LsdbAppInfo);
	int ret = FpkgToolGetSaveDataSharingAppInfoFromDB(savedataId.c_str(), &appInfo);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) GetSaveDataSharingAppInfoFromDB = 0x%08x (tid : %s)\n",
			      "FPKG", "RESTSD", "MoveSaveData", 380, ret, savedataId.c_str());
		if (ret == FPKG_ERROR_DB_NOT_FOUND) {
			m_titleId = savedataId;
			return FPKG_ERROR_SAVEDATA_NOT_FOUND;
		}
		return ret;
	}

	const LsdbValue &value = (*appInfo)[FPKG_LSDB_KEY_SHARED_SAVEDATA];
	const char *name = value.type == LSDB_VALUE_TEXT && value.text != NULL ? value.text->c_str() : "";
	if (name == NULL || *name == '\0') {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Related App is not found. (tid = %s)\n",
			      "FPKG", "RESTSD", "MoveSaveData", 391, savedataId.c_str());
		return FPKG_ERROR_DB_NOT_FOUND;
	}

	char userDir[32];
	sceClibMemset(userDir, 0, sizeof(userDir));
	if (m_targetUid == -1) {
		ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	} else {
		sceClibSnprintf(userDir, sizeof(userDir), "%s/%02u", "ux0:user", m_targetUid);
		ret = paf::Dir::IsDirectory(userDir) ? 0 : FPKG_ERROR_INVALID_UID;
	}
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrGetUserDirPath error 0x%08x, path = %s\n",
			      "FPKG", "RESTSD", "MoveSaveData", 422, ret, userDir);
		return ret;
	}

	char src[260], dst[260];
	sceClibMemset(src, 0, sizeof(src));
	sceClibSnprintf(src, sizeof(src), "%s/%s/savedata/%s", FPKG_RESTORE_TEMP_DIR, name, name);
	sceClibMemset(dst, 0, sizeof(dst));
	sceClibSnprintf(dst, sizeof(dst), "%s/savedata/%s", userDir, name);
	ret = FpkgMoveContent(src, dst);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) MoveContent = 0x%08x, src = %s, dst = %s\n",
			      "FPKG", "RESTSD", "MoveSaveData", 442, ret, src, dst);
		return ret;
	}
	if (paf::Dir::IsDirectory(FPKG_RESTORE_TEMP_DIR)) {
		ret = paf::Dir::RemoveRecursive(FPKG_RESTORE_TEMP_DIR);
		if (ret < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive = 0x%08x, path = %s\n",
				      "FPKG", "RESTSD", "MoveSaveData", 451, ret, FPKG_RESTORE_TEMP_DIR);
	}
	return 0;
}
#endif

int32_t Job_RestorePsp2Savedata::Run()
{
	SetState(0);
	int ret = RemoveTempFolder();
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
			      "FPKG", "RESTSD", "Run", 83, ret);
		SetState(-1);
		return ret;
	}

	if (m_targetUid != -1 && (m_targetUid < 0 || m_targetUid > FPKG_RESTORE_MAX_UID)) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) uid = %u\n",
			      "FPKG", "RESTSD", "Run", 91, m_targetUid);
		SetState(-1);
		return FPKG_ERROR_INVALID_UID;
	}

	if (!paf::Dir::IsDirectory(m_srcPath.c_str())) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) path \"%s\" is not found.\n",
			      "FPKG", "RESTSD", "Run", 96, m_srcPath.c_str());
		SetState(-1);
		return FPKG_ERROR_DIR_NOT_FOUND;
	}

	ret = CheckTargetSavedataFormat();
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CheckTargetSavedataFormat = 0x%08x\n",
			      "FPKG", "RESTSD", "Run", 104, ret);
		SetState(-1);
		return ret;
	}

#if FW_TYPE_TOOL
	ret = InitializeBackupRestore();
#else
	ret = FPKG_ERROR_RESTORE_UNSUPPORTED;
#endif
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) InitializeBR = 0x%08x\n",
			      "FPKG", "RESTSD", "Run", 112, ret);
		SetState(-1);
		return ret;
	}

#if FW_TYPE_TOOL
	ret = CheckStorageSpace(m_srcPath.c_str());
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CheckStorageSpace = 0x%08x\n",
			      "FPKG", "RESTSD", "Run", 120, ret);
		SetState(-1);
		if (m_brModule != NULL) {
			operator delete(static_cast<void *>(m_brModule));
			m_brModule = NULL;
		}
		if (m_bxceModule != NULL) {
			operator delete(static_cast<void *>(m_bxceModule));
			m_bxceModule = NULL;
		}
		int rmRet = RemoveTempFolder();
		if (rmRet < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
				      "FPKG", "RESTSD", "Run", 130, rmRet);
		return ret;
	}

	SetState(1);

	struct {
		const char *path;
		const char *imagePath;
		const SceMode *dirModes;
		SceUInt32 reserved;
		void *skipList;
		void *psidBoundList;
		int enabled;
		int (*fpBefore)(bool *abort);
		int (*fpFinal)(bool *abort, int result);
		int (*fpRestoreBefore)(int attr);
		int (*fpRestoreFinal)(int attr, int result);
	} restoreTarget;
	sce_paf_memset(&restoreTarget, 0, sizeof(restoreTarget));
	restoreTarget.imagePath = "ux0:temp/game";
	restoreTarget.enabled = 1;
	void *optList[2] = { &restoreTarget, NULL };
	void **optPtr = optList;

	ret = SceBackupRestore_9DD405DE(m_srcPath.c_str(), "savedata", &optPtr);
	if (ret >= 0) {
		SetState(2);
	} else {
		SetState(-1);
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RestoreSaveData = 0x%08x\n",
			      "FPKG", "RESTSD", "Run", 143, ret);
	}

	if (m_brModule != NULL) {
		operator delete(static_cast<void *>(m_brModule));
		m_brModule = NULL;
	}
	if (m_bxceModule != NULL) {
		operator delete(static_cast<void *>(m_bxceModule));
		m_bxceModule = NULL;
	}
	if (ret < 0) {
		int rmRet = RemoveTempFolder();
		if (rmRet < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
				      "FPKG", "RESTSD", "Run", 166, rmRet);
		return ret;
	}

	SetState(3);
	ret = MoveSaveData();
	if (ret < 0) {
		SetState(-1);
		int rmRet = RemoveTempFolder();
		if (rmRet < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
				      "FPKG", "RESTSD", "Run", 182, rmRet);
		return ret;
	}

	CleanupTempFolder();
	SetState(4);
	paf::thread::Sleep(1500);
	return 0;
#else
	return ret;
#endif
}

void Job_RestorePsp2Savedata::Finish(int32_t result)
{
	sceClibPrintf("[%4s/%6s: %-26s] result = 0x%08x\n",
		      "FPKG", "RESTSD", "Finish", result);
	Psp2SavedataJob::Finish(result);
}
