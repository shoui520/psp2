/*
 * SceAuthResetPlugin (vs0:vsh/shell/auth_reset_plugin.suprx):
 * Module entry points, PAF plugin lifecycle hooks, and plugin interface table.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <module/module.h>
#include <plugin.h>
#include "auth_reset_plugin.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
}

using namespace paf;

struct AuthResetModuleCallbacks {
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
}

const char paf::s_empty_name[] = "";

static common::SharedPtr<AuthResetController> s_controller;

static int authResetInterfaceOpen(AuthResetDoneCallback doneCb, void *userdata)
{
	return s_controller->Open(doneCb, userdata);
}

static void authResetOnPageReady(int type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	s_controller->OnPageReady(type, handler, event, userdata);
}

static void authResetOnPageCreate(int type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	s_controller->OnPageCreate(type, handler, event, userdata);
}

static AuthResetPluginInterface s_pluginInterface = {
	authResetInterfaceOpen
};

static void authResetSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static void authResetInit(Plugin *plugin)
{
	s_controller = common::SharedPtr<AuthResetController>(new AuthResetController());
	s_controller->Init(plugin);
	plugin->SetInterface(1, &s_pluginInterface);

	static const InitEventFunctionEntry s_initEventTable[] = {
		{ IDParam(AUTH_RESET_PAGE_TOP),        authResetOnPageReady },
		{ IDParam(AUTH_RESET_BTN_CANCEL),      authResetOnPageCreate },
		{ IDParam(AUTH_RESET_BTN_DETAIL),      authResetOnPageCreate },
		{ IDParam(AUTH_RESET_PAGE_DETAIL),     authResetOnPageReady },
		{ IDParam(AUTH_RESET_BTN_DETAIL_BACK), authResetOnPageCreate },
		{ IDParam(AUTH_RESET_BTN_CONFIRM),     authResetOnPageCreate },
		{ IDParam(AUTH_RESET_PAGE_PROGRESS),   authResetOnPageReady },
		{ IDParam(0U),                         NULL }
	};

	plugin->SetInitEventHandler(s_initEventTable);
}

static void authResetStart(Plugin *plugin)
{
	s_controller->Start(plugin);
}

static void authResetStop(Plugin *plugin)
{
	s_controller->Stop(plugin);
}

static void authResetExit(Plugin *plugin)
{
	s_controller->Exit(plugin);
	s_controller.reset();
}

static AuthResetModuleCallbacks s_moduleCallbacks = {
	authResetSetParam,
	authResetInit,
	authResetStart,
	authResetStop,
	authResetExit
};

static __attribute__((noinline)) void authResetRegisterModule(Module *module)
{
	module->SetInterface(1, &s_moduleCallbacks);
}

static __attribute__((noinline)) void authResetRunInitArray(SceSize arglen)
{
	void (**init)(void);

	(void)arglen;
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

static __attribute__((noinline)) void authResetRunFini(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	authResetRunInitArray(arglen);
	authResetRegisterModule(*static_cast<Module *const *>(argp));
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	authResetRunFini(arglen, argp);
	return 0;
}
