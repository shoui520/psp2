/*
 * tel_reg_plugin.cpp: SceTelReg's module entry points, its PAF plugin callbacks and the
 * GUI page manager (3.650.011-CEX: 0x81000000..0x810009BB).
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
#include "gui/tel_reg_gui_mediator.h"
#include "common/tel_reg_job_queue.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_sync_object.h"

extern "C" {
#include <src/std/stdc++/atexit.h>
}

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::reg::gui;

namespace {

struct TelRegPluginCallbacks {
	void (*setParam)(paf::Plugin::InitParam2 *param);
	void (*init)(paf::Plugin *plugin);
	void (*start)(paf::Plugin *plugin);
	void (*stop)(paf::Plugin *plugin);
	void (*exit)(paf::Plugin *plugin);
};

/* the plugin's interface 1: SceTelReg exports nothing through it */
struct TelRegPluginInterface {
	void *reserved;
};

static bool s_initialized = false;
static int s_execMode = 0;
static TelRegGuiMediator *s_mediator = NULL;
static TelRegGuiAction *s_guiAction = NULL;
static TelRegGuiManager *s_guiManager = NULL;
static TelRegPluginInterface s_pluginInterface = { NULL };

} /* namespace */

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

/* 0x8100001C */
static void tel_reg_plugin_set_param(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x8100001E */
static void tel_reg_plugin_init(paf::Plugin *plugin)
{
	TelephonyResult ret;

	telTraceInitialize(paf::string("tel_reg_trace_config.ini"));
	plugin->SetInterface(1, &s_pluginInterface);
	ret = TelShellServiceClientWrapperFactory::CreateInstance(
		new (telGetAllocator()) TelSyncObject());
	if (ret.GetCode() == 0) {
		ret = TelNetCtrlAdapter::Initialize();
		if (ret.GetCode() == 0) {
			ret = TelRegJobQueue::Initialize();
			if (ret.GetCode() == 0) {
				int productCode = 3;

				ret = TelShellServiceClientWrapperFactory::GetInstance()->GetProductCode(
					&productCode);
				if (ret.GetCode() == 0) {
					bool exist = false;

					s_execMode = plugin->GetArg("exec_mode", &exist);
					if (!exist)
						s_execMode = 0;

					TelRegGuiType type = TelRegGuiUtil::GetGuiType(productCode, s_execMode);

					s_guiManager = new (telGetAllocator()) TelRegGuiManager(
						TelRegGuiUtil::CreateGuiFactory(type));
					if (s_guiManager == NULL) {
						ret.SetCode(TEL_ERR_NO_MEMORY);
					} else {
						s_guiAction = TelRegGuiUtil::CreateGuiAction(type, plugin,
							s_guiManager);
						if (s_guiAction == NULL) {
							ret.SetCode(TEL_ERR_NO_MEMORY);
						} else {
							s_mediator = new TelRegGuiMediator(plugin, s_guiAction);
							if (s_mediator == NULL) {
								ret.SetCode(TEL_ERR_NO_MEMORY);
							} else {
								ret = s_guiAction->Initialize();
								if (ret.GetCode() == 0) {
									ret = s_mediator->Initialize();
									if (ret.GetCode() != 0)
										TEL_TRACE("TelRegGuiMediator::Initialize "
											"error 0x%x\n", ret.GetCode());
								}
							}
						}
					}
				}
			}
		}
	}
	s_initialized = (ret.GetCode() == 0);
}

/* 0x8100035C */
static void tel_reg_plugin_start(paf::Plugin *plugin)
{
	TelephonyResult ret;

	if (!s_initialized) {
		plugin->Notify(2);
		return;
	}
	ret = TelTimerManager::Initialize();
	if (ret.GetCode() == 0) {
		ret = s_mediator->Start();
		if (ret.GetCode() != 0)
			TEL_TRACE("TelRegGuiMediator::Start error 0x%x\n", ret.GetCode());
	}
	if (ret.GetCode() != 0) {
		if (s_execMode != 0)
			plugin->Notify(2);
		else
			paf::Plugin::UnloadAsync(plugin, NULL, 0);
	}
}

/* 0x81000418 */
static void tel_reg_plugin_stop(paf::Plugin *plugin)
{
	TelephonyResult ret;

	(void)plugin;
	s_guiManager->Stop();
	if (s_mediator != NULL)
		s_mediator->StopThread();
}

/* 0x81000470 */
static void tel_reg_plugin_exit(paf::Plugin *plugin)
{
	TelephonyResult ret;

	(void)plugin;
	ret = TelRegJobQueue::Terminate();
	if (s_mediator != NULL)
		ret = s_mediator->Terminate();
	if (s_guiAction != NULL)
		ret = s_guiAction->Terminate();
	if (s_mediator != NULL)
		delete s_mediator;
	s_mediator = NULL;
	if (s_guiAction != NULL)
		delete s_guiAction;
	s_guiAction = NULL;
	if (s_guiManager != NULL)
		delete s_guiManager;
	s_guiManager = NULL;
	ret = TelNetCtrlAdapter::Terminate();
	ret = TelShellServiceClientWrapperFactory::DestroyInstance();
	ret = TelTimerManager::Terminate();
	telTraceTerminate();
}

static TelRegPluginCallbacks s_pluginCallbacks = {
	tel_reg_plugin_set_param,
	tel_reg_plugin_init,
	tel_reg_plugin_start,
	tel_reg_plugin_stop,
	tel_reg_plugin_exit
};

/* 0x81000580 */
static __attribute__((noinline)) void telRegSetModuleInterface(paf::Module *module)
{
	module->SetInterface(1, &s_pluginCallbacks);
}

/* 0x81000594 */
TelRegGuiManager::TelRegGuiManager(const paf::common::SharedPtr<TelRegGuiFactory> &factory)
	: m_factory(factory), m_stopped(false)
{
}

/* 0x810005EA */
TelRegGuiManager::~TelRegGuiManager()
{
}

/* 0x81000658 */
void TelRegGuiManager::CreateGui(uint32_t guiId, TelObserver *observer)
{
	if (m_factory.get() == NULL)
		return;

	TelRegGuiPage *page = m_factory->Create(guiId);

	if (page == NULL)
		return;
	m_guiMap[guiId] = paf::common::SharedPtr<Entry>(new (telGetAllocator()) Entry(page, observer));
}

/* 0x810007F6 */
void TelRegGuiManager::OpenGui(uint32_t guiId, TelObserver *observer, void *param)
{
	if (m_stopped)
		return;
	CreateGui(guiId, observer);
	if (m_guiMap.find(guiId) != m_guiMap.end())
		m_guiMap[guiId]->m_page->Open(param);
}

/* 0x81000882 */
void TelRegGuiManager::CloseGui(uint32_t guiId)
{
	if (m_stopped)
		return;
	if (m_guiMap.find(guiId) != m_guiMap.end()) {
		m_guiMap[guiId]->m_page->Close();
		m_guiMap.erase(guiId);
	}
}

/* 0x8100093E */
void TelRegGuiManager::UpdateGui(uint32_t guiId, void *param)
{
	if (m_stopped)
		return;
	if (m_guiMap.find(guiId) != m_guiMap.end())
		m_guiMap[guiId]->m_page->Update(param);
}

/* 0x81027734 */
static __attribute__((noinline)) void runInitArray(void)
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

/* 0x8102778A */
static __attribute__((noinline)) void runFini(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	runInitArray();
	telRegSetModuleInterface(*static_cast<paf::Module *const *>(argp));
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return 0;
}
