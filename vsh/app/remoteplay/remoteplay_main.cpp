/*
 * Remote Play (vs0:app/NPXS10012/eboot.bin): starts the framework and the application's plugin,
 * and passes the application manager's events on to it.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <libsysmodule.h>
#include <common/main_thread_call_list.h>
#include <framework.h>
#include <plugin.h>
#include <std/string>
#include "remoteplay_plugin/remoteplay_plugin.h"

using namespace paf;

/* the application manager asks the application to end */
#define APPMGR_EVENT_REQUEST_QUIT	0x20000001

static Plugin *s_plugin;
static RemotePlayInterface *s_interface;
static Framework *s_framework;

void RequestShutdown()
{
	if (s_framework != NULL)
		s_framework->RequestShutdown();
}

bool IsShutdownRequested()
{
	bool requested = true;

	if (s_framework != NULL)
		requested = s_framework->IsShutdownRequested();
	return requested;
}

static void OnLoadFinish(Plugin *plugin);
static void PollAppEvent(void *userdata);

int main()
{
	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	if (ret != 0)
		return ret;

	Framework::InitParam frameworkParam;
	frameworkParam.screen_width = 960;
	frameworkParam.screen_height = 544;
	frameworkParam.mode = Framework::Mode_Application;
	frameworkParam.surface_pool_size = 0x201400;
	frameworkParam.text_surface_pool_size = 0x80000;
	frameworkParam.sound_mode = 0;
	frameworkParam.allow_button_control = true;

	s_framework = new Framework(frameworkParam);
	if (s_framework == NULL)
		return -1;
	s_framework->LoadCommonResourceSync(NULL);

	Plugin::InitParam pluginParam;
	pluginParam.name = "remoteplay_plugin";
	pluginParam.resource_file = "vs0:app/NPXS10012/remoteplay_plugin.rco";
	pluginParam.caller_name = "__main__";
	pluginParam.init_func = RemotePlayInit;
	pluginParam.start_func = RemotePlayStart;
	pluginParam.stop_func = RemotePlayStop;
	pluginParam.exit_func = RemotePlayExit;
	pluginParam.set_param_func = RemotePlaySetParam;
	Plugin::LoadSync(pluginParam, OnLoadFinish, Plugin::LoadUnloadOption_None);

	common::MainThreadCallList::Register(PollAppEvent, NULL);
	s_framework->Run();
	common::MainThreadCallList::Unregister(PollAppEvent, NULL);

	if (s_framework != NULL)
		delete s_framework;
	return 0;
}

static void OnLoadFinish(Plugin *plugin)
{
	s_plugin = plugin;
}

static void PollAppEvent(void *userdata)
{
	int eventNum;

	sceAppMgrReceiveEventNum(&eventNum);
	if (eventNum == 0)
		return;

	for (int i = 0; i < eventNum; i++) {
		SceAppMgrAppEvent event;

		sceAppMgrReceiveEvent(&event);
		if (event.eventId == APPMGR_EVENT_REQUEST_QUIT)
			RequestShutdown();
		if (s_interface == NULL) {
			if (s_plugin == NULL)
				s_plugin = Plugin::Find("remoteplay_plugin");
			if (s_plugin != NULL)
				s_interface = static_cast<RemotePlayInterface *>(
					s_plugin->GetInterface(0));
		}
		if (s_interface != NULL)
			s_interface->onAppEvent(&event);
	}
}
