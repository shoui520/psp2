/*
 * online_storage_plugin.cpp: SceOnlineStoragePlugin module entry points and PAF plugin lifecycle
 * (0x81000000..0x810002C8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <module/module.h>
#include <plugin.h>
#include <job/job.h>
#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/lsdb_keys.h>
#include "plugins.h"

#include "src/online_storage_types.h"
#include "src/online_storage_controller.h"

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

void __cxa_finalize(void *dso);
}

static paf::job::JobQueue *s_jobQueue = NULL;
static int s_operateMode = 0;

static void onlineStorageRunInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

static void onlineStorageRunFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}

/* 0x8100001C */
static void onlineStoragePluginSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x8100001E */
static void onlineStoragePluginInit(paf::Plugin *plugin)
{
	const char *titleId = (const char *)(intptr_t)(int)plugin->GetArg("title_id", NULL);

	bool hasMode = false;
	s_operateMode = (int)plugin->GetArg("operate_mode", &hasMode);
	if (!hasMode)
		s_operateMode = 0;

	paf::job::JobQueue::Option opt;
	opt.priority = 0x100000FBu;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	s_jobQueue = new paf::job::JobQueue("SceOnlineStoragePluginJobQueue", &opt);

	if (s_operateMode > 0) {
		if (s_operateMode <= 1)
			onlineStorageInitRestoreTarget(titleId);
	} else if (s_operateMode >= 0) {
		OnlineStorageController *ctrl = OnlineStorageController::Create(plugin, titleId);
		if (ctrl != NULL)
			ctrl->SetJobQueue(s_jobQueue);
	}
}

/* 0x8100014C */
static void onlineStoragePluginStart(paf::Plugin *plugin)
{
	paf::Plugin *gamePlugin = paf::Plugin::Find("game_plugin");
	if (gamePlugin != NULL) {
		ShellPluginInterface *gameIf = (ShellPluginInterface *)gamePlugin->GetInterface(1);
		if (gameIf != NULL) {
			typedef void (*SetBusyFn)(int busy);
			((SetBusyFn)gameIf->func[10])(1);
		}
	}

	if (s_operateMode > 0) {
		if (s_operateMode <= 1) {
			int ret = onlineStorageStartRestoreJob(plugin, s_jobQueue);
			if (ret >= 0)
				return;
			if (plugin != NULL)
				plugin->Notify(ret);
		}
		onlineStorageRequestUnload();
	} else if (s_operateMode >= 0) {
		OnlineStorageController *ctrl = OnlineStorageController::Instance();
		if (ctrl != NULL)
			ctrl->Start();
		else
			onlineStorageRequestUnload();
	} else {
		onlineStorageRequestUnload();
	}
}

/* 0x810001CE */
static void onlineStoragePluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (OnlineStorageController::Instance() != NULL)
		OnlineStorageController::Stop();

	paf::Plugin *gamePlugin = paf::Plugin::Find("game_plugin");
	if (gamePlugin != NULL) {
		ShellPluginInterface *gameIf = (ShellPluginInterface *)gamePlugin->GetInterface(1);
		if (gameIf != NULL) {
			typedef void (*SetBusyFn)(int busy);
			((SetBusyFn)gameIf->func[10])(0);
		}
	}
}

/* 0x81000202 */
static void onlineStoragePluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_jobQueue != NULL) {
		s_jobQueue->WaitEmpty();
		delete s_jobQueue;
		s_jobQueue = NULL;
	}
	if (OnlineStorageController::Instance() != NULL)
		OnlineStorageController::Destroy();
}

static void *s_pluginInterfaceTable[5] = {
	(void *)onlineStoragePluginSetParam,
	(void *)onlineStoragePluginInit,
	(void *)onlineStoragePluginStart,
	(void *)onlineStoragePluginStop,
	(void *)onlineStoragePluginExit
};

/* 0x81000246 */
static void onlineStorageRegisterInterface(paf::Module *module)
{
	module->SetInterface(1, s_pluginInterfaceTable);
}

extern "C" {

/* 0x81000000 */
int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	onlineStorageRunInitArray();
	onlineStorageRegisterInterface(*(paf::Module *const *)argp);
	return 0;
}

/* 0x81000012 */
int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	onlineStorageRunFiniArray();
	return 0;
}

}
