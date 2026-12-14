/*
 * Module entry, PAF plugin lifecycle callbacks, and the SceAuthPlugin plugin
 * interface (0x81000000..0x8100031C). app_settings.suprx links the passcode plugin in and
 * loads it with these callbacks itself: it builds this file with AUTH_PLUGIN_LINKED_IN,
 * without the module entry.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <module/module.h>
#include <common/shared_ptr.h>
#include "auth_plugin.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
}

using namespace paf;

#ifndef AUTH_PLUGIN_LINKED_IN
extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

/* the lifecycle callbacks: this file's own when it is the module, the host's otherwise */
#define AUTH_PLUGIN_CALLBACK static
#else
#define AUTH_PLUGIN_CALLBACK
#endif

const char paf::s_empty_name[] = "";

static common::SharedPtr<AuthPlugin> s_authPlugin;

struct AuthPluginLifecycle {
	Plugin::SetParamFunction preInit;
	void (*init)(Plugin *plugin);
	void (*start)(Plugin *plugin);
	void (*stop)(Plugin *plugin);
	void (*term)(Plugin *plugin);
};

static int32_t AuthInterfaceStart(int16_t type, int16_t mode, AuthResultCallback cb,
				  void *userData)
{
	return s_authPlugin->StartAuth(type, mode, cb, userData);
}

static void AuthInterfaceCancel(void)
{
	s_authPlugin->CancelAuth();
}

static int32_t AuthInterfaceIsPasscodeSet(int16_t type, bool *out)
{
	return s_authPlugin->IsPasscodeSet(type, out);
}

static AuthPluginInterface s_authInterface = {
	AuthInterfaceStart,
	AuthInterfaceCancel,
	AuthInterfaceIsPasscodeSet
};

AUTH_PLUGIN_CALLBACK void AuthPluginPreInit(Plugin::InitParam2 *param)
{
}

AUTH_PLUGIN_CALLBACK void AuthPluginInit(Plugin *plugin)
{
	s_authPlugin = common::SharedPtr<AuthPlugin>(new AuthPlugin());
	s_authPlugin->Init(plugin);
	plugin->SetInterface(1, &s_authInterface);
}

AUTH_PLUGIN_CALLBACK void AuthPluginStart(Plugin *plugin)
{
	s_authPlugin->Start(plugin);
}

AUTH_PLUGIN_CALLBACK void AuthPluginStop(Plugin *plugin)
{
	s_authPlugin->Stop(plugin);
}

AUTH_PLUGIN_CALLBACK void AuthPluginTerm(Plugin *plugin)
{
	if (s_authPlugin.get() != NULL) {
		s_authPlugin->Term(plugin);
		s_authPlugin.reset();
	}
}

#ifndef AUTH_PLUGIN_LINKED_IN
static AuthPluginLifecycle s_pluginLifecycle = {
	AuthPluginPreInit,
	AuthPluginInit,
	AuthPluginStart,
	AuthPluginStop,
	AuthPluginTerm
};

static __attribute__((noinline)) void authPluginRunInitArray(void)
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

static __attribute__((noinline)) void authPluginRunFini(void)
{
	__cxa_finalize(&__dso_handle);
}

static __attribute__((noinline)) void authPluginRegisterModule(Module *mod)
{
	mod->SetInterface(1, &s_pluginLifecycle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	authPluginRunInitArray();
	authPluginRegisterModule(*(Module *const *)argp);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	authPluginRunFini();
	return 0;
}
#endif
