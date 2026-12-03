/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Module entry points, PAF plugin lifecycle hooks, and plugin interface table.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <module/module.h>
#include <plugin.h>
#include "impose_net_plugin.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
}

using namespace paf;

struct ImposeNetModuleCallbacks {
	void (*setParam)(Plugin::InitParam2 *param);
	void (*init)(Plugin *plugin);
	void (*start)(Plugin *plugin);
	void (*stop)(Plugin *plugin);
	void (*exit)(Plugin *plugin);
};

struct ImposeNetPluginInterface {
	int32_t (*open)(ImposeNetDoneCallback doneCb, void *userdata);
	int32_t (*close)(void);
};

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

const char paf::s_empty_name[] = "";

static ImposeNetController *s_controller = NULL;

static const InitEventFunctionEntry s_initEventTable[] = {
	{ IDParam(0U), NULL }
};

static int32_t imposeNetInterfaceOpen(ImposeNetDoneCallback doneCb, void *userdata)
{
	if (doneCb == NULL || s_controller->m_execMode >= 2U)
		return IMPOSE_NET_ERR_INVALID_PARAM;

	s_controller->StartFlow(doneCb, userdata);
	return 0;
}

static int32_t imposeNetInterfaceClose(void)
{
	s_controller->m_resultCode = IMPOSE_NET_ERR_ABORTED;
	s_controller->BeginClose();
	return 0;
}

static ImposeNetPluginInterface s_pluginInterface = {
	imposeNetInterfaceOpen,
	imposeNetInterfaceClose
};

static void imposeNetSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = 50;
}

static void imposeNetInit(Plugin *plugin)
{
	ImposeNetUtilSetPlugin(plugin);
	if (s_controller == NULL)
		s_controller = new ImposeNetController();

	s_controller->Init(plugin);

	int32_t memblockAddr = plugin->GetArg("memblockaddr", NULL);

	if (memblockAddr != 0)
		s_controller->m_memblockAddr = reinterpret_cast<void *>(memblockAddr);

	plugin->SetInterface(1, &s_pluginInterface);
	plugin->SetInitEventHandler(s_initEventTable);
}

static void imposeNetStart(Plugin *plugin)
{
	s_controller->Start(plugin);
}

static void imposeNetStop(Plugin *plugin)
{
	s_controller->Stop(plugin);
}

static void imposeNetExit(Plugin *plugin)
{
	if (s_controller != NULL) {
		s_controller->Exit(plugin);
		delete s_controller;
		s_controller = NULL;
	}
	ImposeNetUtilClearPlugin();
}

static ImposeNetModuleCallbacks s_moduleCallbacks = {
	imposeNetSetParam,
	imposeNetInit,
	imposeNetStart,
	imposeNetStop,
	imposeNetExit
};

static __attribute__((noinline)) void imposeNetRegisterModule(Module *module)
{
	module->SetInterface(1, &s_moduleCallbacks);
}

static __attribute__((noinline)) void imposeNetRunInitArray(void)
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

static __attribute__((noinline)) void imposeNetRunFini(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	sceClibPrintf("[ImposeNetPlugin] Module Start!\n");
	imposeNetRunInitArray();
	imposeNetRegisterModule(*static_cast<Module *const *>(argp));
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	sceClibPrintf("[ImposeNetPlugin] Module Stop!\n");
	imposeNetRunFini();
	return 0;
}
