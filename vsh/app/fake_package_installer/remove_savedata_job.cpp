/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): Psp2SavedataJob base
 * class and Job_RemovePsp2Savedata (0x81008C68..0x81009FC4, FPKG/PSP2SD & REMVSD).
 */
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <std/string>
#include <std/vector>
#include "fpkg_common.h"

#define FPKG_SCE_DIR_EOF		((int)0x80AF5902)

static const char *const s_tempFolders[5] = {
	"ux0:temp/game/fpkginst_sdcp_raw",
	"ux0:temp/game/fpkginst_sdcp_del",
	"ux0:temp/game/fpkginst_sdcp_img",
	"ux0:temp/fakepkg",
	"ux0:pspemu/temp/fakepkg"
};

Psp2SavedataJob::Psp2SavedataJob(const char *name, const char *srcPath, const char *titleId,
				 int targetUid, int type, FpkgSavedataJobCallback callback)
	: paf::job::JobItem(name, NULL),
	  m_srcPath(srcPath),
	  m_titleId(titleId),
	  m_targetUid(targetUid),
	  m_progress(0.0f),
	  m_callback(callback),
	  m_type(type),
	  m_state(-1)
{
}

Psp2SavedataJob::~Psp2SavedataJob()
{
}

void Psp2SavedataJob::SetState(const int &state)
{
	m_state = state;
}

int32_t Psp2SavedataJob::Run()
{
	sceClibPrintf("[%4s/%6s: %-26s] Err(%d) base class.\n",
		      "FPKG", "PSP2SD", "Run", 50);
	return -1;
}

void Psp2SavedataJob::Finish(int32_t result)
{
	int outResult = result;
	if (IsCanceled())
		outResult = FPKG_ERROR_ABORTED;
	if (m_callback != NULL)
		m_callback(outResult, m_srcPath.c_str(), m_titleId.c_str(), &m_targetUid);
}

int Psp2SavedataJob::RemoveTempFolder(void)
{
	for (int i = 0; i < 5; i++) {
		if (paf::Dir::IsDirectory(s_tempFolders[i])) {
			int ret = FpkgDeleteDir(s_tempFolders[i]);
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) DeleteDir(temp) = 0x%08x, path = %s\n",
					      "FPKG", "PSP2SD", "RemoveTempFolder", 90,
					      ret, s_tempFolders[i]);
				return ret;
			}
		}
	}
	return CleanupTempFolder();
}

int Psp2SavedataJob::CleanupTempFolder(void)
{
	paf::Dir dir;
	int ret = dir.Open("ux0:temp/game");
	if (ret < 0) {
		if (ret == FPKG_SCE_DIR_EOF) {
			ret = 0;
		} else {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Dir::Open = 0x%08x\n",
				      "FPKG", "PSP2SD", "CleanupTempFolder", 114, ret);
		}
		return ret;
	}

	paf::DirEnt ent;
	for (;;) {
		ret = dir.Read(&ent);
		if (ret < 0) {
			if (ret == FPKG_SCE_DIR_EOF) {
				ret = 0;
			} else {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Dir::Read = 0x%08x\n",
					      "FPKG", "PSP2SD", "CleanupTempFolder", 128, ret);
			}
			break;
		}

		paf::string fullPath = paf::string("ux0:temp/game/") + ent.name;
		int rmRet;
		if (ent.type != 0)
			rmRet = paf::LocalFile::RemoveFile(fullPath.c_str());
		else
			rmRet = paf::Dir::RemoveRecursive(fullPath.c_str());
		if (rmRet < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) remove = 0x%08x, type = %d, path = %s\n",
				      "FPKG", "PSP2SD", "CleanupTempFolder", 143,
				      rmRet, ent.type, fullPath.c_str());
		}
	}

	dir.Close();
	return ret;
}


Job_RemovePsp2Savedata::Job_RemovePsp2Savedata(const char *titleId, int targetUid, FpkgSavedataJobCallback callback)
	: Psp2SavedataJob("Job_RemovePsp2Savedata", NULL, titleId, targetUid, 1, callback)
{
	int initState = 0;
	SetState(initState);
}

Job_RemovePsp2Savedata::~Job_RemovePsp2Savedata()
{
}

void Job_RemovePsp2Savedata::GetProgress(float *outProgress)
{
	if (outProgress == NULL)
		return;

	float val = m_progress;
	if (m_state >= 0) {
		if (m_state == 0)
			val = 1.0f;
		else if (m_state == 1)
			val = 2.0f;
		else if (m_state == 2)
			val = 100.0f;
		else
			val = m_progress;
	}
	if (val < m_progress)
		val = m_progress;
	*outProgress = val;
	m_progress = val;
}

static const unsigned int s_sharedSavedataKeys[8] = {
	0x10954174U,
	0xC79BFEECU,
	0xCA9C03A5U,
	0xC99C0212U,
	0xC49BFA33U,
	0xC39BF8A0U,
	0xC69BFD59U,
	0xC59BFBC6U
};

int Job_RemovePsp2Savedata::CheckUr0UserDirSingleUser(int *uid)
{
	char path[0x104];
	sceClibMemset(path, 0, sizeof(path));
	if (*uid == -1) {
		int ret = sceAppMgrGetUserDirPath(1, path, sizeof(path));
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrGetUserDirPath(ur0:) = 0x%08x\n",
				      "FPKG", "REMVSD", "CheckUr0UserDirSingleUser", 164, ret);
			return ret;
		}
	} else {
		sceClibSnprintf(path, sizeof(path) - 1, "%s/%02u", "ur0:user",
				static_cast<unsigned int>(*uid));
	}
	if (!paf::Dir::IsDirectory(path)) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) path = %s\n",
			      "FPKG", "REMVSD", "CheckUr0UserDirSingleUser", 173, path);
		return FPKG_ERROR_INVALID_UID;
	}
	return 0;
}

int Job_RemovePsp2Savedata::CheckTargetAppInstalled(const char *titleId)
{
	AppInfoSClientG client;
	int ret = client.Initialize();
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) AppInfoSearchClient::Initialize = 0x%08x\n",
			      "FPKG", "REMVSD", "CheckTargetAppInstalled", 330, ret);
		return ret;
	}

	LsdbQueryCondition cond;
	cond.key = 0;
	cond.op = LSDB_QUERY_OP_EQUAL;
	cond.mask = 0;
	cond.next = NULL;
	cond.values.push_back(LsdbValue(titleId));

	paf::vector<paf::string> results;
	for (int i = 0; i < 8 && results.empty(); i++) {
		cond.key = s_sharedSavedataKeys[i];
		ret = client.FindTitles(&cond, &results, 0);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) AppInfoSearchClient::Search = 0x%08x, key = 0x%08x\n",
				      "FPKG", "REMVSD", "CheckTargetAppInstalled", 357,
				      ret, s_sharedSavedataKeys[i]);
			return ret;
		}
	}

	if (results.empty()) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) app[%s] (and relation app) is not installed.\n",
			      "FPKG", "REMVSD", "CheckTargetAppInstalled", 363, titleId);
		return FPKG_ERROR_INVALID_TITLE_ID_SD;
	}
	return 0;
}

int Job_RemovePsp2Savedata::CallRemoveUnit(const char *titleId, int uid)
{
	int target;
	unsigned int outUid = 0;
	if (uid == -1) {
		target = 2;
	} else if (uid == -2) {
		target = 3;
	} else {
		target = 1;
		outUid = static_cast<unsigned int>(uid);
	}

	int ret = scePromoterUtilityRemoveSavedata(titleId, target, outUid);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) scePromoterUtilityRemoveSavedata = 0x%08x, tid = %s, target = %d, uid = %u\n",
			      "FPKG", "REMVSD", "CallRemoveUnit", 203,
			      ret, titleId, target, outUid);
		return ret;
	}
	return 0;
}

void GetTargetTopPath(const char *titleId, int *uid, paf::string *outPath)
{
	paf::string result;
	if (sceClibStrcmp(titleId, "RAWDELETE") == 0) {
		result = "ux0:data/savedata";
	} else {
		char userDir[0x20];
		sceClibMemset(userDir, 0, sizeof(userDir));
		if (*uid == -1) {
			int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrGetUserDirPath(ux0:) = 0x%08x\n",
					      "FPKG", "REMVSD", "GetTargetTopPath", 308, ret);
			}
		} else {
			sceClibSnprintf(userDir, sizeof(userDir), "%s/%02u", "ux0:user", *uid);
		}
		result = paf::string(userDir) + "/" + "savedata" + "/" + paf::string(titleId);
	}
	if (outPath != NULL)
		*outPath = result;
}

int Job_RemovePsp2Savedata::RemovePsp2RawSavedata(void)
{
	paf::string dirPath;
	GetTargetTopPath(m_titleId.c_str(), &m_targetUid, &dirPath);
	if (!paf::Dir::IsDirectory(dirPath.c_str())) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Target User Directory is not found : path = %s\n",
			      "FPKG", "REMVSD", "RemovePsp2RawSavedata", 219, dirPath.c_str());
		return FPKG_ERROR_DB_NOT_FOUND;
	}

	char dst[0x104];
	sceClibMemset(dst, 0, sizeof(dst));
	int ret = FpkgMoveContent(dirPath.c_str(), "ux0:temp/game/fpkginst_sdcp_del");
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RenameFile = 0x%08x, src = %s, dst = %s\n",
			      "FPKG", "REMVSD", "RemovePsp2RawSavedata", 230,
			      ret, dirPath.c_str(), "ux0:temp/game/fpkginst_sdcp_del");
		return ret;
	}

	ret = FpkgDeleteDir("ux0:temp/game/fpkginst_sdcp_del");
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) DeleteDir = 0x%08x, src = %s\n",
			      "FPKG", "REMVSD", "RemovePsp2RawSavedata", 235,
			      ret, "ux0:temp/game/fpkginst_sdcp_del");
		return ret;
	}
	return 0;
}

int32_t Job_RemovePsp2Savedata::Run()
{
	int state = 0;
	SetState(state);

	int ret = RemoveTempFolder();
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
			      "FPKG", "REMVSD", "Run", 74, ret);
		state = -1;
		SetState(state);
		return ret;
	}

	if (m_targetUid != -1 && m_targetUid != -2 &&
	    static_cast<unsigned int>(m_targetUid) >= 0x40U) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) uid = %u\n",
			      "FPKG", "REMVSD", "Run", 83, m_targetUid);
		state = -1;
		SetState(state);
		return FPKG_ERROR_INVALID_UID;
	}

	if (FpkgValidateTitleId(m_titleId.c_str()) >= 0) {
		ret = CheckTargetAppInstalled(m_titleId.c_str());
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CheckTargetAppInstalled = 0x%08x, tid = %s\n",
				      "FPKG", "REMVSD", "Run", 101, ret, m_titleId.c_str());
			state = -1;
			SetState(state);
			return ret;
		}
	} else if (sce_paf_strcmp(m_titleId.c_str(), "RAWDELETE") != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) tid = %s\n",
			      "FPKG", "REMVSD", "Run", 92, m_titleId.c_str());
		state = -1;
		SetState(state);
		return FPKG_ERROR_INVALID_PARAM;
	}

	if (static_cast<unsigned int>(m_targetUid) < 0x40U &&
	    sce_paf_strcmp(m_titleId.c_str(), "RAWDELETE") != 0) {
		ret = CheckUr0UserDirSingleUser(&m_targetUid);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CheckUr0UserDirSingleUser = 0x%08x, uid = %d\n",
				      "FPKG", "REMVSD", "Run", 112, ret, m_targetUid);
			state = -1;
			SetState(state);
			return ret;
		}
	}

	state = 1;
	SetState(state);

	if (sce_paf_strcmp(m_titleId.c_str(), "RAWDELETE") != 0)
		ret = CallRemoveUnit(m_titleId.c_str(), m_targetUid);
	else
		ret = RemovePsp2RawSavedata();

	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CallRemoveUnit/RemovePsp2RawSavedata = 0x%08x, uid = %u, tid = %s\n",
			      "FPKG", "REMVSD", "Run", 130, ret, m_targetUid, m_titleId.c_str());
		state = -1;
		SetState(state);
		return ret;
	}

	CleanupTempFolder();
	state = 2;
	SetState(state);
	paf::thread::Sleep(1500);
	return 0;
}

void Job_RemovePsp2Savedata::Finish(int32_t result)
{
	sceClibPrintf("[%4s/%6s: %-26s] result = 0x%08x\n",
		      "FPKG", "REMVSD", "Finish", result);
	Psp2SavedataJob::Finish(result);
}
