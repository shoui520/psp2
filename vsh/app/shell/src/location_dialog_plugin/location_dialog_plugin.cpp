/*
 * SceLocationPlugin (vs0:vsh/shell/location_dialog_plugin.suprx): module entry points,
 * PAF plugin lifecycle hooks, and interface vtable.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/new>
#include <module/module.h>
#include <plugin.h>
#include "location_dialog_plugin.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
}

using namespace paf;

struct LocationPluginModuleCallbacks {
	void (*setParam)(Plugin::InitParam2 *param);
	void (*init)(Plugin *plugin);
	void (*start)(Plugin *plugin);
	void (*stop)(Plugin *plugin);
	void (*exit)(Plugin *plugin);
};

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

extern const SceModuleThreadParam sce_module_start_thread_parameter = {
	4, 0x6A, 0x2000, 0, 0
};
extern const SceModuleThreadParam sce_module_stop_thread_parameter = {
	4, 0x6A, 0x2000, 0, 0
};
}

const char paf::s_empty_name[] = "";

static LocationDialogController *s_controller = NULL;

static InitEventFunctionEntry s_initEventTable[1] = {
	{ IDParam(0u), NULL }
};

static int locationInterfaceOpen(LocationDialogDoneFn doneCb, LocationDialogEntry *entry)
{
	if (doneCb == NULL)
		return 3;
	if (s_controller == NULL)
		return 4;
	LocationDialogController::Open(doneCb, entry);
	return 0;
}

static int locationInterfaceDismiss(void)
{
	if (s_controller == NULL)
		return 4;
	LocationDialogController::Cancel();
	return 0;
}

static LocationDialogPluginInterface s_pluginInterface = {
	locationInterfaceOpen,
	locationInterfaceDismiss,
	LocationDialogController::Open,
	LocationDialogController::Show,
	LocationDialogController::GetResult,
	LocationDialogController::GetStatus,
	LocationDialogController::Abort,
	LocationDialogController::Cancel,
	LocationDialogController::Suspend,
	LocationDialogController::Close
};

static void locationPluginSetParam(Plugin::InitParam2 *param)
{
	if (param != NULL)
		param->draw_priority = 0;
}

static void locationPluginInit(Plugin *plugin)
{
	if (plugin == NULL)
		return;
	if (s_controller == NULL)
		s_controller = new LocationDialogController();
	if (s_controller != NULL) {
		s_controller->SetPlugin(plugin);
		plugin->SetInterface(1, &s_pluginInterface);
		plugin->SetInitEventHandler(s_initEventTable);
	}
}

static void locationPluginStart(Plugin *plugin)
{
	if (plugin != NULL && s_controller != NULL)
		s_controller->Start(plugin);
}

static void locationPluginStop(Plugin *plugin)
{
	if (plugin != NULL && s_controller != NULL)
		s_controller->Stop(plugin);
}

static void locationPluginExit(Plugin *plugin)
{
	if (plugin != NULL && s_controller != NULL) {
		s_controller->Exit(plugin);
		if (s_controller != NULL)
			delete s_controller;
		s_controller = NULL;
	}
}

static LocationPluginModuleCallbacks s_moduleCallbacks = {
	locationPluginSetParam,
	locationPluginInit,
	locationPluginStart,
	locationPluginStop,
	locationPluginExit
};

static __attribute__((noinline)) void locationPluginRunInitArray(void)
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

static __attribute__((noinline)) void locationPluginRunFini(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	sceClibPrintf("[LocationPlugin] Module Start!\n");
	locationPluginRunInitArray();
	(*static_cast<Module *const *>(argp))->SetInterface(1, &s_moduleCallbacks);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	sceClibPrintf("[LocationPlugin] Module Stop!\n");
	locationPluginRunFini();
	return 0;
}
