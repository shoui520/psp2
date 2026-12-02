/*
 * Module entry, PAF plugin lifecycle callbacks, and the SceAuthPlugin plugin
 * interface (0x81000000..0x8100031C).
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

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

const char paf::s_empty_name[] = "";

static common::SharedPtr<AuthPlugin> s_authPlugin;

struct AuthPluginLifecycle {
	void (*preInit)(Plugin *plugin);
	void (*init)(Plugin *plugin);
	void (*start)(Plugin *plugin);
	void (*stop)(Plugin *plugin);
	void (*term)(Plugin *plugin);
};

struct AuthPluginInterface {
	int32_t (*startAuth)(int16_t type, int16_t mode, AuthResultCallback cb, void *userData);
	void (*cancelAuth)(void);
	int32_t (*isPasscodeSet)(int16_t type, bool *out);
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

static void AuthPluginPreInit(Plugin *plugin)
{
}

static void AuthPluginInit(Plugin *plugin)
{
	s_authPlugin = common::SharedPtr<AuthPlugin>(new AuthPlugin());
	s_authPlugin->Init(plugin);
	plugin->SetInterface(1, &s_authInterface);
}

static void AuthPluginStart(Plugin *plugin)
{
	s_authPlugin->Start(plugin);
}

static void AuthPluginStop(Plugin *plugin)
{
	s_authPlugin->Stop(plugin);
}

static void AuthPluginTerm(Plugin *plugin)
{
	if (s_authPlugin.get() != NULL) {
		s_authPlugin->Term(plugin);
		s_authPlugin.reset();
	}
}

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
