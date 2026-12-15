/*
 * tel_initial_check_plugin.cpp: module entry points and PAF plugin callbacks
 * for tel_initial_check_plugin.suprx (3.650.011-CEX: 0x81000000..0x810004d3).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/new>
#include <std/string>
#include <module/module.h>
#include <plugin.h>
#include "tel_common.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_sync_object.h"
#include "src/tel_init_gui.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
}

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::initial_check;

namespace {

struct TelInitPluginCallbacks {
	void (*setParam)(paf::Plugin::InitParam2 *param);
	void (*init)(paf::Plugin *plugin);
	void (*start)(paf::Plugin *plugin);
	void (*stop)(paf::Plugin *plugin);
	void (*exit)(paf::Plugin *plugin);
};

struct TelInitPluginInterface {
	void *reserved;
};

struct TelGeneralServiceNotifyVtable {
	void *reserved[81];
	TelephonyResult (*notifyPluginState)(void *self, const char *pluginName, int state);
};

struct TelGeneralServiceNotify {
	const TelGeneralServiceNotifyVtable *vtable;
};

struct TelPluginServiceGetter {
	void *reserved[3];
	TelGeneralServiceNotify *(*getGeneralService)(void);
};

static bool s_initialized = false;
static TelInitGuiMediator *s_mediator = NULL;
static TelInitGuiAction *s_guiAction = NULL;
static TelInitPluginInterface s_pluginInterface = { NULL };

static void *s_telPluginAllocator = NULL;

static __attribute__((noinline)) void telInitPluginAllocator(paf::Plugin *plugin)
{
	s_telPluginAllocator = plugin->m_private_heap;
}

static __attribute__((noinline)) void telTermPluginAllocator(void)
{
}

static void notifyTelephonyPluginState(int state)
{
	paf::Plugin *telPlugin = paf::Plugin::Find("telephony_plugin");

	if (telPlugin == NULL)
		return;
	TelPluginServiceGetter *iface =
		static_cast<TelPluginServiceGetter *>(telPlugin->GetInterface(1));

	if (iface == NULL || iface->getGeneralService == NULL)
		return;
	TelGeneralServiceNotify *service = iface->getGeneralService();

	if (service != NULL)
		service->vtable->notifyPluginState(service, "tel_initial_check_plugin", state);
}

} /* namespace */

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

static void tel_initial_check_plugin_set_param(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

static void tel_initial_check_plugin_init(paf::Plugin *plugin)
{
	TelephonyResult ret;

	telInitPluginAllocator(plugin);
	plugin->SetInterface(1, &s_pluginInterface);

	ret = TelShellServiceClientWrapperFactory::CreateInstance(
		new (telGetAllocator()) TelSyncObject());
	if (ret.GetCode() == 0) {
		ret = TelNetCtrlAdapter::Initialize();
		if (ret.GetCode() == 0) {
			ret = TelInitJobQueue::Initialize();
			if (ret.GetCode() == 0) {
				int productCode = 3;

				ret = TelShellServiceClientWrapperFactory::GetInstance()
					      ->GetProductCode(&productCode);
				if (ret.GetCode() == 0) {
					TelInitGuiActionFactory factory(productCode);

					s_guiAction = factory.Create(plugin);
					if (s_guiAction == NULL) {
						ret.SetCode(TEL_INIT_ERR_NO_MEMORY);
					} else {
						s_mediator = new (telGetAllocator())
							TelInitGuiMediator(plugin, s_guiAction);
						if (s_mediator == NULL) {
							ret.SetCode(TEL_INIT_ERR_NO_MEMORY);
						} else {
							ret = s_guiAction->Initialize();
							if (ret.GetCode() == 0)
								ret = s_mediator->Initialize();
						}
					}
				}
			}
		}
	}

	if (ret.GetCode() == 0)
		s_initialized = true;
}

static void tel_initial_check_plugin_start(paf::Plugin *plugin)
{
	if (!s_initialized) {
		paf::Plugin::UnloadAsync(plugin, NULL, 1);
		return;
	}

	notifyTelephonyPluginState(1);

	TelephonyResult ret = TelInitPsButtonUtil::CreateInstance();

	if (ret.GetCode() == 0) {
		ret = TelInitIndicatorUtil::CreateInstance();
		if (ret.GetCode() == 0) {
			ret = TelTimerManager::Initialize();
			if (ret.GetCode() == 0)
				ret = s_mediator->Start();
		}
	}

	if (ret.GetCode() != 0)
		paf::Plugin::UnloadAsync(plugin, NULL, 1);
}

static void tel_initial_check_plugin_stop(paf::Plugin *plugin)
{
	plugin->PageCloseAll();
	if (s_mediator != NULL)
		s_mediator->StopThread();
	TelInitIndicatorUtil::DestroyInstance();
	TelInitPsButtonUtil::DestroyInstance();
	notifyTelephonyPluginState(3);
}

static void tel_initial_check_plugin_exit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_mediator != NULL)
		s_mediator->Terminate();
	if (s_guiAction != NULL)
		s_guiAction->Terminate();
	TelInitJobQueue::Terminate();
	TelNetCtrlAdapter::Terminate();
	TelShellServiceClientWrapperFactory::DestroyInstance();
	TelTimerManager::Terminate();
	delete s_mediator;
	s_mediator = NULL;
	delete s_guiAction;
	s_guiAction = NULL;
	s_initialized = false;
	telTermPluginAllocator();
}

static TelInitPluginCallbacks s_pluginCallbacks = {
	tel_initial_check_plugin_set_param,
	tel_initial_check_plugin_init,
	tel_initial_check_plugin_start,
	tel_initial_check_plugin_stop,
	tel_initial_check_plugin_exit
};

static __attribute__((noinline)) void telInitSetModuleInterface(paf::Module *mod)
{
	mod->SetInterface(1, &s_pluginCallbacks);
}

static __attribute__((noinline)) void runInitArray(void)
{
	for (void (**fn)(void) = __start__Zpreinit_array; fn != __stop__Zpreinit_array; ++fn)
		(*fn)();
	for (void (**fn)(void) = __start__Zinit_array; fn != __stop__Zinit_array; ++fn)
		(*fn)();
}

static __attribute__((noinline)) void runFini(void)
{
	__cxa_finalize(__dso_handle);
}

extern "C" int module_start(SceSize args, const void *argp)
{
	(void)args;
	runInitArray();
	paf::Module *mod = static_cast<paf::Module *>(const_cast<void *>(argp));

	if (mod != NULL)
		telInitSetModuleInterface(mod);
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	runFini();
	return SCE_KERNEL_STOP_SUCCESS;
}
