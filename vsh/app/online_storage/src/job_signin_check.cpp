/*
 * job_signin_check.cpp: Job_SignInCheckAndSetting (0x8100E248..0x8100E530).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <kernel/threadmgr.h>
#include <thread/thread.h>
#include <appmgr.h>
#include <plugin.h>
#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/lsdb_keys.h>
#include "plugins.h"

#include "plus_jobs.h"

#define ONLINE_STORAGE_ERR_NO_TOPMENU	((int)0x80108103)
#define ONLINE_STORAGE_ERR_CALLBACK	((int)0x80108107)

extern "C" {
int sceAppMgrLaunchAppByName2(const char *name, const char *param, PlusLaunchAppOptParam *opt);
int SceNpManager_A775A452(void);
int SceNpManager_BF8921C8(int *outState);
}

struct TopmenuAppStatus {
	SceUInt8 header[0x38];
	SceInt32 running;
	SceUInt8 tail[0x44];
};

/* 0x8100E4A6 */
static int signInParamGetCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	SceInt32 *flag = (SceInt32 *)common;
	if (flag != NULL)
		*flag = 1;
	return 0;
}

/* 0x8100E4B0 */
static int signInLaunchCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	bool *errFlag = (bool *)common;
	if (errFlag != NULL && notifyArg < 0)
		*errFlag = true;
	return 0;
}

/* 0x8100E248 */
Job_SignInCheckAndSetting::Job_SignInCheckAndSetting(FinishCallback cb, void *userData)
	: paf::job::JobItem("Job_SignInCheckAndSetting", NULL),
	  m_callback(cb),
	  m_signedIn(false),
	  m_userData(userData),
	  m_cbDone(0),
	  m_cbError(false)
{
}

/* 0x8100E280 / 0x8100E29C */
Job_SignInCheckAndSetting::~Job_SignInCheckAndSetting()
{
}

/* 0x8100E2BC */
void Job_SignInCheckAndSetting::Cancel(void)
{
	paf::job::JobItem::Cancel();
}

/* 0x8100E2C4 */
int Job_SignInCheckAndSetting::Run(void)
{
	paf::Plugin *topmenu = paf::Plugin::Find("topmenu_plugin");
	if (topmenu == NULL)
		return ONLINE_STORAGE_ERR_NO_TOPMENU;
	ShellPluginInterface *topIf = (ShellPluginInterface *)topmenu->GetInterface(1);
	if (topIf == NULL)
		return ONLINE_STORAGE_ERR_NO_TOPMENU;

	int npState = SceNpManager_A775A452();
	if (npState > 0) {
		int accountFlag = 0;
		if (SceNpManager_BF8921C8(&accountFlag) == 0)
			m_signedIn = true;
	}
	if (m_signedIn)
		return npState;

	SceUID cbParam = sceKernelCreateCallback("SceOnlineStorageCbParamGet", 0,
						 signInParamGetCallback, &m_cbDone);
	SceUID cbLaunch = sceKernelCreateCallback("SceOnlineStorageCbLaunch", 0,
						  signInLaunchCallback, &m_cbError);
	if ((cbParam | cbLaunch) < 0) {
		if (cbParam >= 0)
			sceKernelDeleteCallback(cbParam);
		if (cbLaunch >= 0)
			sceKernelDeleteCallback(cbLaunch);
		if (cbParam < 0)
			return cbParam;
		return (cbLaunch < 0) ? cbLaunch : ONLINE_STORAGE_ERR_CALLBACK;
	}

	PlusLaunchAppOptParam opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.flags = 0x60000;
	opt.launchCallbackId = cbLaunch;
	opt.paramGetCallbackId = cbParam;
	opt.appAttr = -1;
	opt.appMode = 0;

	int ret = sceAppMgrLaunchAppByName2("NPXS10016", "signin", &opt);
	if (ret < 0) {
		sceKernelDeleteCallback(cbParam);
		sceKernelDeleteCallback(cbLaunch);
		return ret;
	}

	paf::thread::Sleep(500);
	for (;;) {
		sceKernelCheckCallback();
		if (m_cbDone != 0 || m_cbError || IsCanceled())
			break;
		paf::thread::Sleep(16);
	}
	sceKernelDeleteCallback(cbParam);
	sceKernelDeleteCallback(cbLaunch);

	if (m_cbError || IsCanceled())
		return 0;

	topIf->func[TOPMENU_PLUGIN_FUNC_GAME_RELEASE]();
	TopmenuAppStatus status;
	while (sceAppMgrGetStatusByName("NPXS10016", &status) == 0 && !IsCanceled() && status.running != 0)
		paf::thread::Sleep(16);

	paf::thread::Sleep(500);
	topIf->func[TOPMENU_PLUGIN_FUNC_GAME_HOLD]();

	npState = SceNpManager_A775A452();
	if (npState > 0)
		m_signedIn = true;
	return npState;
}

/* 0x8100E48E */
void Job_SignInCheckAndSetting::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_signedIn, m_userData);
}
