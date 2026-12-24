/*
 * ScePsnMail (vs0:app/NPXS10014/eboot.bin): entry point, process parameters,
 * PAF framework initialization, and psn_mail_plugin lifecycle callbacks.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <std/new>
#include "psn_mail_main/psn_mail_plugin.h"
#include "common/include/mail_dialog.h"
#include "common/include/mail_types.h"

using namespace paf;

extern "C" {
extern const char sceProcessName[] = "ScePsnMail";
extern const char sceUserMainThreadName[] = "SceMailClientPSNMailMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x8000;
extern const unsigned int sce_process_preload_disabled = 0x00210000;
}

static void onCommonResourceLoaded(void)
{
}

static void onPluginLoaded(Plugin *plugin)
{
	(void)plugin;
}

static void onPluginStart(Plugin *plugin)
{
	mail::PsnMailPlugin *app = new mail::PsnMailPlugin(plugin);
	mail::PsnMailPlugin::s_instance = app;
	if (app != NULL && app->Initialize() != 0) {
		mail::ErrorDialog *dialog = new mail::ErrorDialog(mail::MAIL_ERROR_INIT_FAILED, 0, 0, NULL);
		if (dialog != NULL)
			dialog->OpenDirect();
	}
}

static void onPluginStop(Plugin *plugin)
{
	mail::PsnMailPlugin::s_instance->Finalize();
	if (plugin != NULL)
		plugin->PageCloseAll();
}

static void onPluginExit(Plugin *plugin)
{
	(void)plugin;
	delete mail::PsnMailPlugin::s_instance;
	mail::PsnMailPlugin::s_instance = NULL;
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	Framework::InitParam fwParam;
	Framework::SampleInit(&fwParam);
	fwParam.mode = Framework::Mode_Application;
	fwParam.allow_button_control = true;
	fwParam.surface_pool_size = 0x380000;
	fwParam.screen_orientation_mode = 7;

	Framework *fw = new Framework(fwParam);
	if (fw != NULL) {
		fw->LoadCommonResourceAsync(onCommonResourceLoaded);

		Plugin::InitParam pluginParam;
		pluginParam.name = "psn_mail_plugin";
		pluginParam.resource_file = "vs0:app/NPXS10014/psn_mail_plugin.rco";
		pluginParam.caller_name = "__main__";
		pluginParam.start_func = onPluginStart;
		pluginParam.stop_func = onPluginStop;
		pluginParam.exit_func = onPluginExit;
		pluginParam.option = Plugin::Option_RememberSurface |
				     Plugin::Option_WaitWidgetActuallyDestroyed;

		Plugin::LoadAsync(pluginParam, onPluginLoaded, 0);
		fw->Run();
		delete fw;
	}

	return 0;
}
