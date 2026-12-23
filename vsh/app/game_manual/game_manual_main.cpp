/*
 * SceGameManual (vs0:app/NPXS10027/eboot.bin): starts the framework and the manual's plugin with
 * the path the application was launched with, and follows the application manager's events.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <common/main_thread_call_list.h>
#include <framework.h>
#include <inputdevice/touchscreen.h>
#include <kernel/processmgr.h>
#include <plugin.h>
#include <std/string>
#include <widget/core/environment.h>
#include "game_manual_plugin.h"

extern "C" {
int sceAppMgrGetAppParam(char *param);
int sceAppMgrDestroyAppByAppId(SceUID appId);
}

using namespace paf;

#define MANUAL_APP_ERROR_NO_MEMORY	((int)0x80101102)
#define MANUAL_APP_PARAM_SIZE		1024
#define MANUAL_APP_SELF			(-2)

#define APPMGR_EVENT_ON_ACTIVATE	0x10000001
#define APPMGR_EVENT_ON_DEACTIVATE	0x10000002
#define APPMGR_EVENT_REQUEST_QUIT	0x20000001

static Framework *s_framework;
/* the first activation, the launch's, is not a resume */
static bool s_firstActivate = true;

static void OnLoadFinish(Plugin *plugin)
{
}

static void OnUnload(void *userdata)
{
	sceKernelExitProcess(0);
}

static void PollAppEvent(void *userdata);

int main(int argc, char *argv[])
{
	char appParam[MANUAL_APP_PARAM_SIZE];

	int ret = sceAppMgrGetAppParam(appParam);
	if (ret < 0)
		return ret;

	Framework::InitParam frameworkParam;
	Framework::SampleInit(&frameworkParam);
	frameworkParam.mode = Framework::Mode_Application;
	frameworkParam.surface_pool_size = 0x80000;
	frameworkParam.text_surface_pool_size = 0x100000;
	frameworkParam.allow_button_control = true;

	s_framework = new Framework(frameworkParam);
	if (s_framework == NULL)
		return MANUAL_APP_ERROR_NO_MEMORY;
	s_framework->LoadCommonResourceAsync(NULL);

	Plugin::InitParam pluginParam;
	pluginParam.name = "game_manual_plugin";
	pluginParam.private_heap_size = 0x80000;
	pluginParam.resource_file = "vs0:app/NPXS10027/game_manual_plugin.rco";
	pluginParam.caller_name = "__main__";
	pluginParam.init_func = GameManualInit;
	pluginParam.start_func = GameManualStart;
	pluginParam.stop_func = GameManualStop;
	pluginParam.exit_func = GameManualExit;
	pluginParam.set_param_func = GameManualSetParam;
	pluginParam.arguments["game_path"] = Plugin::Argument(appParam);
	pluginParam.unload_callback = OnUnload;
	Plugin::LoadAsync(pluginParam, OnLoadFinish, Plugin::LoadUnloadOption_None);

	common::MainThreadCallList::Register(PollAppEvent, NULL);
	s_framework->Run();
	common::MainThreadCallList::Unregister(PollAppEvent, NULL);

	if (s_framework != NULL)
		delete s_framework;
	sceAppMgrDestroyAppByAppId(MANUAL_APP_SELF);
	return 0;
}

static void PollAppEvent(void *userdata)
{
	int eventNum = 0;

	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; i++) {
		SceAppMgrAppEvent event;

		sceAppMgrReceiveEvent(&event);
		if (event.eventId == APPMGR_EVENT_REQUEST_QUIT) {
			Plugin::UnloadAsync("game_manual_plugin", NULL,
					    Plugin::LoadUnloadOption_None);
		} else if (event.eventId == APPMGR_EVENT_ON_ACTIVATE) {
			if (s_firstActivate) {
				s_firstActivate = false;
			} else {
				Framework::Instance()->GetEnvironmentInstance()->m_suspended =
					false;
				inputdevice::touchscreen::Unlock(0);
			}
		} else if (event.eventId == APPMGR_EVENT_ON_DEACTIVATE) {
			Framework::Instance()->GetEnvironmentInstance()->m_suspended = true;
			inputdevice::touchscreen::Lock(0);
		}
	}
}
