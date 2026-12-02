/*
 * SceComboPlay main entry point and PAF plugin lifecycle callbacks
 * (0x8100293C..0x81002B74).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include "comboplay.h"

extern "C" {
extern const char sceProcessName[] = "SceComboPlay";
extern const char sceUserMainThreadName[] = "SceComboPlayMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x8000;
extern const unsigned int sceLibcHeapSize = 0x40000;
}

using namespace paf;

namespace {

ComboPlayApp *s_app = NULL;

void onPluginLoad(Plugin *plugin)
{
	s_app = new ComboPlayApp(plugin);
	if (s_app != NULL)
		s_app->OnLoad(plugin);
}

void onPluginStart(Plugin *plugin)
{
	if (s_app != NULL)
		s_app->OnStart(plugin);
}

void onPluginStop(Plugin *plugin)
{
	if (s_app != NULL)
		s_app->OnStop(plugin);
}

void onPluginExit(Plugin *plugin)
{
	if (s_app != NULL) {
		s_app->OnExit(plugin);
		delete s_app;
		s_app = NULL;
	}
}

void onPluginLoaded(Plugin *plugin)
{
	(void)plugin;
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	Framework::InitParam fwParam;
	fwParam.surface_pool_size = 0x201400;
	fwParam.text_surface_pool_size = 0x80000;
	fwParam.option = Framework::Option_DisableInternalCallbackChecks;

	Framework *fw = new Framework(fwParam);
	if (fw != NULL) {
		fw->LoadCommonResourceSync(NULL);

		Plugin::InitParam pluginParam;
		pluginParam.name = "comboplay_plugin";
		pluginParam.resource_file = "vs0:app/NPXS10078/comboplay_plugin.rco";
		pluginParam.caller_name = "__main__";
		pluginParam.init_func = onPluginLoad;
		pluginParam.start_func = onPluginStart;
		pluginParam.stop_func = onPluginStop;
		pluginParam.exit_func = onPluginExit;

		Plugin::LoadSync(pluginParam, onPluginLoaded, 0);
		fw->Run();
		delete fw;
	}
	return 0;
}
