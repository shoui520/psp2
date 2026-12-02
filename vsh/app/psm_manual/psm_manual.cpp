/*
 * ScePsmManual (vs0:app/NPXS10081/eboot.bin): PlayStation Mobile copyright/license viewer.
 * Mounts the calling PSM application's app data by title ID from AppMgr launch parameters,
 * runs the PAF framework with psm_manual_plugin.rco, and handles AppMgr lifecycle events.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <inputdevice/touchscreen/touchscreen.h>
#include <widget/core/environment.h>
#include <std/string>
#include <std/string.h>
#include "psm_manual.h"

struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

extern "C" {
int sceAppMgrGetAppParam(char *param);
int sceAppMgrAppDataMountById(int id, const char *titleId, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrDestroyAppByAppId(SceUID appId);
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);
}

/* process and main thread parameters exported through crt0's sceProcessParam */
extern "C" {
const char sceProcessName[] = "ScePsmManual";
const char sceUserMainThreadName[] = "ScePsmManualMain";
const int sceUserMainThreadPriority = 0x100000F3;
const unsigned int sceUserMainThreadStackSize = 0x40000;
}

using namespace paf;

namespace {

enum {
	PSM_MOUNT_ID = 106,
	PSM_ERROR_NO_FRAMEWORK = (int)0x801075C3,
	APPMGR_EVENT_ON_ACTIVATE = 0x10000001,
	APPMGR_EVENT_ON_DEACTIVATE = 0x10000002,
	APPMGR_EVENT_ON_QUIT = 0x20000001
};

Framework *g_framework;
char g_mountPoint[16];

void onCommonResourceLoaded()
{
}

void onAppMgrPoll(void *userdata)
{
	(void)userdata;

	int eventNum = 0;
	if (sceAppMgrReceiveEventNum(&eventNum) != 0 || eventNum <= 0)
		return;

	for (int i = 0; i < eventNum; i++) {
		SceAppMgrAppEvent event;
		sce_paf_memset(&event, 0, sizeof(event));
		if (sceAppMgrReceiveEvent(&event) != 0)
			break;

		switch (event.event) {
		case APPMGR_EVENT_ON_ACTIVATE:
			Framework::Instance()->GetEnvironmentInstance()->m_suspended = false;
			inputdevice::touchscreen::Unlock(0);
			break;
		case APPMGR_EVENT_ON_DEACTIVATE:
			Framework::Instance()->GetEnvironmentInstance()->m_suspended = true;
			inputdevice::touchscreen::Lock(0);
			break;
		case APPMGR_EVENT_ON_QUIT:
			Framework::Instance()->RequestShutdown();
			break;
		default:
			break;
		}
	}
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	char appParam[1024];
	sce_paf_memset(appParam, 0, sizeof(appParam));
	int ret = sceAppMgrGetAppParam(appParam);
	if (ret < 0)
		return ret;

	size_t len = sce_paf_strlen(appParam);
	ret = sceAppMgrAppDataMountById(PSM_MOUNT_ID, &appParam[len - 9], g_mountPoint);
	if (ret < 0)
		return ret;

	Framework::InitParam fwParam;
	fwParam.mode = Framework::Mode_Application;
	fwParam.surface_pool_size = 0x80000;
	fwParam.text_surface_pool_size = 0x80000;

	g_framework = new Framework(fwParam);
	if (g_framework == NULL) {
		sceAppMgrUmount(g_mountPoint);
		sceAppMgrDestroyAppByAppId(-2);
		return PSM_ERROR_NO_FRAMEWORK;
	}

	g_framework->LoadCommonResourceAsync(onCommonResourceLoaded);

	{
		Plugin::InitParam pluginParam;
		pluginParam.name = "psm_manual_plugin";
		pluginParam.resource_file = "vs0:/app/NPXS10081/psm_manual_plugin.rco";
		pluginParam.private_heap_size = 0x80000;
		pluginParam.caller_name = "__main__";
		pluginParam.set_param_func = psmManualSetParam;
		pluginParam.init_func = psmManualInit;
		pluginParam.start_func = psmManualStart;
		pluginParam.stop_func = psmManualStop;
		pluginParam.exit_func = psmManualExit;
		pluginParam.unload_callback = psmManualOnUnload;

		pluginParam.arguments["app_path"] = Plugin::Argument(g_mountPoint);

		Plugin::LoadAsync(pluginParam, psmManualOnLoadFinish, Plugin::LoadUnloadOption_None);
		common::MainThreadCallList::Register(onAppMgrPoll, NULL);
	}

	int runRet = g_framework->Run();
	if (runRet != 0) {
		common::MainThreadCallList::Unregister(onAppMgrPoll, NULL);
		if (g_framework != NULL) {
			delete g_framework;
			g_framework = NULL;
		}
		sceAppMgrUmount(g_mountPoint);
		sceAppMgrDestroyAppByAppId(-2);
		return runRet;
	}

	common::MainThreadCallList::Unregister(onAppMgrPoll, NULL);
	if (g_framework != NULL) {
		delete g_framework;
		g_framework = NULL;
	}
	sceAppMgrUmount(g_mountPoint);
	sceAppMgrDestroyAppByAppId(-2);
	return 0;
}
