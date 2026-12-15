/*
 * job_signup_check.cpp: Job_SignUpCheckAndSetting (0x8100E530..0x8100F09C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <kernel/threadmgr.h>
#include <thread/thread.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <appmgr.h>
#include <plugin.h>
#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/lsdb_keys.h>
#include "plugins.h"

#include "plus_jobs.h"

#define ONLINE_STORAGE_ERR_NO_TOPMENU	((int)0x80108103)
#define ONLINE_STORAGE_ERR_CALLBACK	((int)0x80108107)
#define ONLINE_STORAGE_ERR_LAUNCH	((int)0x80108108)
#define ONLINE_STORAGE_ERR_IO_SHORT	((int)0x8010810B)
#define POSIX_ERR_EEXIST		((int)0x80010011)
#define TOPMENU_PLUGIN_FUNC_ACTIVE_APP	46

extern "C" {
int sceAppMgrGetUserDirPath(int type, char *path, SceSize size);
int sceAppMgrLaunchAppByName2(const char *name, const char *param, PlusLaunchAppOptParam *opt);
int SceNpManager_B24FC028(int *outSignedUp);
}

struct SignUpAppStatusBuf {
	SceUInt8 header[0x38];
	SceInt32 running;
	SceUInt8 tail[0x44];
};

/* 0x8100F012 */
static int signUpParamGetCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	SceInt32 *flag = (SceInt32 *)common;
	if (flag != NULL)
		*flag = 1;
	return 0;
}

/* 0x8100F01C */
static int signUpLaunchCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	bool *errFlag = (bool *)common;
	if (errFlag != NULL && notifyArg < 0)
		*errFlag = true;
	return 0;
}

/* 0x8100E530 */
Job_SignUpCheckAndSetting::Job_SignUpCheckAndSetting(FinishCallback cb, const paf::string &titleId,
						     void *userData)
	: paf::job::JobItem("Job_SignUpCheckAndSetting", NULL),
	  m_callback(cb),
	  m_signedUp(0),
	  m_userData(userData),
	  m_cbDone(0),
	  m_cbError(false),
	  m_titleId(titleId)
{
}

/* 0x8100E580 / 0x8100E5B4 */
Job_SignUpCheckAndSetting::~Job_SignUpCheckAndSetting()
{
}

/* 0x8100E5EC */
void Job_SignUpCheckAndSetting::Cancel(void)
{
	paf::job::JobItem::Cancel();
}

/* 0x8100E5F4 */
int Job_SignUpCheckAndSetting::UpdateLiveAreaAccess(void)
{
	int err = 0;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;
	err = ret;

	paf::string dirPath(userDir);
	dirPath.append("/savedata_plus/cinfo");
	if (!paf::LocalFile::Exists(dirPath.c_str())) {
		int mk = paf::Dir::CreateRecursive(dirPath.c_str(), 6);
		if (mk != 0 && mk != POSIX_ERR_EEXIST)
			return mk;
	}

	paf::string filePath(dirPath);
	filePath.append("/la_access.dat");
	paf::common::SharedPtr<paf::File> file;
	if (!paf::LocalFile::Exists(filePath.c_str())) {
		file = paf::LocalFile::Open(filePath.c_str(), 0x203, 6, &err);
	} else {
		SceOff sz = paf::LocalFile::GetFileSize(filePath.c_str());
		if (sz >= 100)
			return err;
		file = paf::LocalFile::Open(filePath.c_str(), 0x103, 6, &err);
	}

	if (err < 0 && err != POSIX_ERR_EEXIST)
		return err;

	char entry[12];
	sce_paf_memset(entry, 0, 10);
	sce_paf_memcpy(entry, m_titleId.c_str(), 10);
	entry[sce_paf_strlen(entry)] = ',';
	int wr = file->Write(entry, 10);
	if (wr != 10)
		err = (wr < 0) ? wr : ONLINE_STORAGE_ERR_IO_SHORT;
	if (file.get() != NULL)
		file->Close();
	return err;
}

/* 0x8100ED80 */
int Job_SignUpCheckAndSetting::Run(void)
{
	UpdateLiveAreaAccess();

	paf::Plugin *topmenu = paf::Plugin::Find("topmenu_plugin");
	if (topmenu == NULL)
		return ONLINE_STORAGE_ERR_NO_TOPMENU;
	ShellPluginInterface *topIf = (ShellPluginInterface *)topmenu->GetInterface(1);
	if (topIf == NULL)
		return ONLINE_STORAGE_ERR_NO_TOPMENU;

	paf::thread::RMutex::main_thread_mutex.Lock();
	int signedUp = 0;
	SceNpManager_B24FC028(&signedUp);
	m_signedUp = (signedUp != 0) ? 1 : 0;
	paf::thread::RMutex::main_thread_mutex.Unlock();
	if (m_signedUp != 0)
		return 0;

	paf::thread::Sleep(500);
	SignUpAppStatusBuf status;
	bool wasSettingsRunning = (sceAppMgrGetStatusByName("NPXS10018", &status) == 0);

	SceUID cbParam = sceKernelCreateCallback("SceShellCheckSignUpCallBack", 0,
						 signUpParamGetCallback, &m_cbDone);
	SceUID cbLaunch = sceKernelCreateCallback("SceShellCheckSignUpCallBack2", 0,
						  signUpLaunchCallback, &m_cbError);
	if ((cbParam | cbLaunch) < 0) {
		if (cbParam >= 0)
			sceKernelDeleteCallback(cbParam);
		if (cbLaunch >= 0)
			sceKernelDeleteCallback(cbLaunch);
		return ONLINE_STORAGE_ERR_CALLBACK;
	}

	PlusLaunchAppOptParam opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.flags = 0x20000;
	opt.launchCallbackId = cbLaunch;
	opt.paramGetCallbackId = cbParam;
	opt.appAttr = -1;
	opt.appMode = 0;

	int ret = sceAppMgrLaunchAppByName2("NPXS10016", "signin", &opt);
	if (ret != 0) {
		sceKernelDeleteCallback(cbParam);
		sceKernelDeleteCallback(cbLaunch);
		return ONLINE_STORAGE_ERR_LAUNCH;
	}

	for (;;) {
		sceKernelCheckCallback();
		if (m_cbDone != 0 || m_cbError || IsCanceled())
			break;
		paf::thread::Sleep(16);
	}
	sceKernelDeleteCallback(cbParam);
	sceKernelDeleteCallback(cbLaunch);

	if (!m_cbError && !IsCanceled() && !wasSettingsRunning) {
		while (sceAppMgrGetStatusByName("NPXS10016", &status) == 0 && !IsCanceled())
			paf::thread::Sleep(16);

		if (!IsCanceled()) {
			typedef const char *(*GetActiveAppFn)(void);
			GetActiveAppFn getActiveApp = (GetActiveAppFn)topIf->func[TOPMENU_PLUGIN_FUNC_ACTIVE_APP];
			const char *activeApp = getActiveApp();
			if (sce_paf_strncmp(activeApp, "NPXS10018", sce_paf_strlen("NPXS10018")) == 0) {
				while (sceAppMgrGetStatusByName("NPXS10018", &status) != 0 || status.running == 0) {
					if (IsCanceled())
						return 0;
					paf::thread::Sleep(16);
				}
				topIf->func[TOPMENU_PLUGIN_FUNC_GAME_RELEASE]();
				while (sceAppMgrGetStatusByName("NPXS10018", &status) == 0 && !IsCanceled() && status.running != 0)
					paf::thread::Sleep(16);
				paf::thread::Sleep(500);
				topIf->func[TOPMENU_PLUGIN_FUNC_GAME_HOLD]();
			}
			paf::thread::RMutex::main_thread_mutex.Lock();
			int check = 0;
			SceNpManager_B24FC028(&check);
			m_signedUp = (check != 0) ? 1 : 0;
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
	}
	return 0;
}

/* 0x8100EFFC */
void Job_SignUpCheckAndSetting::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_signedUp, m_userData);
}
