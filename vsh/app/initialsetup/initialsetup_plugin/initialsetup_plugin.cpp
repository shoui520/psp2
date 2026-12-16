/*
 * initialsetup_plugin: plugin entry callbacks and exported plugin interface.
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include "initialsetup_plugin.h"

using namespace paf;

namespace {

InitialSetupApp *g_app = NULL;

void interfaceSetCallback(InitialSetupFinishCallback callback, void *userdata)
{
	if (g_app != NULL)
		g_app->SetCallback(callback, userdata);
}

int32_t interfaceClearInitializeBit()
{
	return InitialSetupData::Instance()->ClearInitializeBit();
}

void interfaceSetBackEnabled(bool enabled)
{
	if (g_app != NULL)
		g_app->SetBackEnabled(enabled);
}

void interfaceSetSkipEnabled(bool enabled)
{
	if (g_app != NULL)
		g_app->SetSkipEnabled(enabled);
}

void interfacePause()
{
	if (g_app != NULL)
		g_app->Pause();
}

void interfaceResume()
{
	if (g_app != NULL)
		g_app->Resume();
}

void interfaceNotifyEvent(const int32_t *event)
{
	if (g_app != NULL)
		g_app->NotifyEvent(event);
}

InitialSetupPluginInterface g_interface = {
	interfaceSetCallback,
	interfaceClearInitializeBit,
	interfaceSetBackEnabled,
	interfaceSetSkipEnabled,
	interfacePause,
	interfaceResume,
	interfaceNotifyEvent,
};

} /* namespace */

void initialsetup_plugin_set_param(Plugin::InitParam2 *param)
{
	param->surface_pool_size = 0x600000;
}

void initialsetup_plugin_init(Plugin *plugin)
{
	int32_t mode = static_cast<int32_t>(plugin->GetArg("mode", NULL));
	InitialSetupData::Instance()->Init();
	if (mode == 1) {
		initHttpLoader();
		initResourceLoader();
	}
	if (mode == 1 || mode == 2)
		g_app = InitialSetupApp::Create();
	if (g_app != NULL)
		g_app->Init(mode);
	plugin->SetInterface(1, &g_interface);
}

void initialsetup_plugin_start(Plugin *plugin)
{
	(void)plugin;
	if (g_app != NULL)
		g_app->Start();
}

void initialsetup_plugin_stop(Plugin *plugin)
{
	(void)plugin;
	if (g_app != NULL)
		g_app->Stop();
}

void initialsetup_plugin_exit(Plugin *plugin)
{
	int32_t mode = static_cast<int32_t>(plugin->GetArg("mode", NULL));
	InitialSetupData::Instance()->Term();
	if (mode == 1) {
		termHttpLoader();
		termResourceLoader();
	}
	if (g_app != NULL) {
		g_app->Exit();
		InitialSetupApp::Destroy();
		g_app = NULL;
	}
}
