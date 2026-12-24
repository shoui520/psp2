/*
 * SceKidsApp (vs0:app/NPXS10094/eboot.bin), Parental Controls: the entry point, which runs PAF
 * with kids_app_plugin and passes the application manager's events on to it.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <common/main_thread_call_list.h>
#include <appmgr.h>
#include <framework.h>
#include <plugin.h>
#include "kids_app_plugin.h"

using namespace paf;

extern "C" {
int sceAppMgrDestroyAppByAppId(int appId);
int sceAppMgrGetAppParam(char *param);

extern const char sceProcessName[] = "SceKidsApp";
extern const char sceUserMainThreadName[] = "SceKidsAppMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x8000;
}

#define KIDS_APP_RESOURCE		"vs0:app/NPXS10094/kids_app_plugin.rco"
#define KIDS_APP_CALLER			"__main__"
#define KIDS_APP_SURFACE_POOL_SIZE	0x100000
#define KIDS_APP_TEXT_STYLE		7
#define APP_PARAM_SIZE			0x400
/* the application manager's events of its own: the application is to quit, or launched again with
   another command; 0x20000010 the plugin leaves alone (names ours) */
#define APP_EVENT_QUIT_REQUEST		0x20000001
#define APP_EVENT_RELAUNCH		0x20000004
#define APP_EVENT_SYSTEM		0x20000010
/* the calling application itself */
#define APP_ID_SELF			(-2)
/* the plugin's notification that it is done */
#define KIDS_APP_NOTIFY_EXIT		1

/* the command the application was launched with */
class LaunchCommand {
public:
	string m_text;
};

static LaunchCommand s_command;

/* the command the application manager keeps for it */
static inline void ReadCommand()
{
	char param[APP_PARAM_SIZE] = { '\0' };

	if (sceAppMgrGetAppParam(param) == 0) {
		param[APP_PARAM_SIZE - 1] = '\0';
		if (param[0] != '\0')
			s_command.m_text = param;
	}
}

static inline KidsAppInterface *GetInterface()
{
	Plugin *plugin = Plugin::Find(KIDS_APP_PLUGIN_NAME);

	if (plugin == NULL)
		return NULL;
	return (KidsAppInterface *)plugin->GetInterface(KIDS_APP_PLUGIN_INTERFACE);
}

static void OnCommonResourceLoaded(void);
static void OnFrame(void *userdata);
static void OnPluginLoaded(Plugin *plugin);
static void OnPluginUnloaded(const char *name);
static void OnPluginNotify(int32_t event, void *userdata);

int main(int argc, char *argv[])
{
	ReadCommand();

	Framework::InitParam param;

	Framework::SampleInit(&param);
	param.mode = Framework::Mode_Application;
	param.surface_pool_size = KIDS_APP_SURFACE_POOL_SIZE;
	param.allow_button_control = true;
	param.text_style = KIDS_APP_TEXT_STYLE;

	Framework *framework = new Framework(param);

	if (framework != NULL) {
		framework->LoadCommonResourceAsync(OnCommonResourceLoaded);
		common::MainThreadCallList::Register(OnFrame, NULL);
		{
			Plugin::InitParam pluginParam;

			pluginParam.name = KIDS_APP_PLUGIN_NAME;
			pluginParam.resource_file = KIDS_APP_RESOURCE;
			pluginParam.caller_name = KIDS_APP_CALLER;
			pluginParam.init_func = KidsAppPluginInit;
			pluginParam.start_func = KidsAppPluginStart;
			pluginParam.stop_func = KidsAppPluginStop;
			pluginParam.exit_func = KidsAppPluginExit;
			pluginParam.notify_callback = OnPluginNotify;
			if (Plugin::Find(KIDS_APP_PLUGIN_NAME) == NULL)
				Plugin::LoadAsync(pluginParam, OnPluginLoaded, 0);
		}
		framework->Run();

		Plugin *plugin = Plugin::Find(KIDS_APP_PLUGIN_NAME);

		if (plugin != NULL)
			Plugin::UnloadAsync(plugin, OnPluginUnloaded, 0);
		common::MainThreadCallList::Unregister(OnFrame, NULL);
		delete framework;
	}
	return 0;
}

static void OnCommonResourceLoaded(void)
{
}

/* the application manager's events */
static void OnFrame(void *userdata)
{
	int count = 0;

	sceAppMgrReceiveEventNum(&count);
	for (int i = 0; i < count; ++i) {
		SceAppMgrAppEvent event;

		sceAppMgrReceiveEvent(&event);
		switch ((int)event.eventId) {
		case SCE_APPMGR_SYSTEMEVENT_ON_RESUME:
			if (!Framework::Instance()->IsShutdownRequested()) {
				KidsAppInterface *interface = GetInterface();

				if (interface != NULL)
					interface->resume();
			}
			break;
		case APP_EVENT_QUIT_REQUEST:
			Framework::Instance()->RequestShutdown();
			break;
		case APP_EVENT_RELAUNCH: {
			KidsAppInterface *interface = GetInterface();

			if (interface != NULL) {
				ReadCommand();
				interface->relaunch(s_command.m_text.c_str());
				s_command.m_text.clear();
			}
			break;
		}
		case APP_EVENT_SYSTEM: {
			KidsAppInterface *interface = GetInterface();

			if (interface != NULL)
				interface->onSystemEvent();
			break;
		}
		default:
			break;
		}
	}
}

static void OnPluginLoaded(Plugin *loaded)
{
	KidsAppInterface *interface = GetInterface();

	if (interface != NULL) {
		ReadCommand();
		interface->launch(s_command.m_text.c_str());
	}
	Framework::Instance();
}

static void OnPluginUnloaded(const char *name)
{
	Framework::Instance();
}

static void OnPluginNotify(int32_t event, void *userdata)
{
	if (event == KIDS_APP_NOTIFY_EXIT)
		sceAppMgrDestroyAppByAppId(APP_ID_SELF);
}
