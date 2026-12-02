/*
 * SceTelRegMain: tel_reg_main plugin lifecycle, AppMgr event polling, and
 * TelRegPluginLoader implementation.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <versatileparam/idparam.h>
#include "tel_reg_main.h"
#include "tel_reg_plugin_loader_sm.h"

using namespace paf;

extern "C" {
int sceAppMgrReceiveEventNum(int *num);
int sceAppMgrReceiveEvent(void *event);
}

namespace {

enum {
	RES_PAGE_TEL_REG_MAIN = 0x9573096E,
	APPMGR_EVENT_ON_RESUME = 0x10000003,
	APPMGR_EVENT_ON_OTHER = 0x20000001
};

struct AppMgrEvent {
	uint32_t eventId;
	uint32_t data[15];
};

static void onTelRegPluginLoaded(Plugin *plugin);
static void onTelRegPluginUnloaded(void *userdata);
static void onTelRegPluginNotify(int32_t event, void *userdata);

static TelRegPluginLoader s_pluginLoader(onTelRegPluginLoaded,
					 onTelRegPluginUnloaded,
					 onTelRegPluginNotify);
static TelRegPluginLoaderStateMachineContext s_loaderContext(s_pluginLoader);

static void onTelRegPluginLoaded(Plugin *plugin)
{
	g_messageDialogListener.PluginOnStart(plugin);
	s_loaderContext.Loaded();
}

static void onTelRegPluginUnloaded(void *userdata)
{
	(void)userdata;
	g_messageDialogListener.PluginOnStart(NULL);
	s_loaderContext.Unloaded();
}

static void onTelRegPluginNotify(int32_t event, void *userdata)
{
	(void)event;
	(void)userdata;
	s_loaderContext.StartUnload();
}

static void onMainThreadUpdate(void *userdata)
{
	(void)userdata;
	int eventNum;

	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; ++i) {
		AppMgrEvent event;
		sceAppMgrReceiveEvent(&event);
		switch (event.eventId) {
		case APPMGR_EVENT_ON_RESUME:
			s_loaderContext.Resume();
			break;
		case APPMGR_EVENT_ON_OTHER:
			break;
		default:
			break;
		}
	}
}

} /* namespace */

void telRegMainOnSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

void telRegMainOnInit(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Register(onMainThreadUpdate, NULL);

	int targetOp = 0;
	if (telClientGetProductTargetOperator(&targetOp) == 0 &&
	    targetOp != 1 && targetOp != 2 && targetOp != 5) {
		telClientStartApnListDownload();
	}
}

void telRegMainOnStart(Plugin *plugin)
{
	Plugin::PageOpenParam openParam;
	openParam.event_handler_table = NULL;
	plugin->PageOpen(IDParam("", RES_PAGE_TEL_REG_MAIN), openParam);
	s_loaderContext.StartLoad();
}

void telRegMainOnStop(Plugin *plugin)
{
	plugin->PageCloseAll();
}

void telRegMainOnExit(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(onMainThreadUpdate, NULL);
}

TelRegPluginLoader::TelRegPluginLoader(Plugin::LoadFinishCallback onLoaded,
				       Plugin::UnloadCallback onUnloaded,
				       Plugin::NotifyCallback onNotify)
	: m_onLoaded(onLoaded),
	  m_onUnloaded(onUnloaded),
	  m_onNotify(onNotify),
	  m_pendingUnload(false)
{
}

TelRegPluginLoader::~TelRegPluginLoader()
{
}

void TelRegPluginLoader::LoadPlugin()
{
	Plugin::InitParam param;

	param.name = "tel_reg_plugin";
	param.resource_file = "vs0:app/NPXS10021/tel_reg_plugin.rco";
	param.module_file = "vs0:app/NPXS10021/tel_reg.suprx";
	param.module_interface_version = 1;
	param.module_option = 1;
	param.option = Plugin::Option_WaitWidgetActuallyDestroyed;
	param.notify_callback = m_onNotify;
	param.unload_callback = m_onUnloaded;
	Plugin::LoadAsync(param, m_onLoaded, Plugin::LoadUnloadOption_DontLockInputDevice);
}

void TelRegPluginLoader::UnloadPlugin()
{
	Plugin::UnloadAsync("tel_reg_plugin", NULL, Plugin::LoadUnloadOption_DontLockInputDevice);
}

void TelRegPluginLoader::SetPendingUnload(bool pending)
{
	m_pendingUnload = pending;
}

bool TelRegPluginLoader::IsPendingUnload() const
{
	return m_pendingUnload;
}
