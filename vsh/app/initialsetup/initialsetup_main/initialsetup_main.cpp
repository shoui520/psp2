/*
 * SceInitialSetup: entry point, process parameters, PAF framework initialization and the
 * first-boot plugin's loading. The application's event pump hands the application manager's
 * events to initialsetup_plugin.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <allocator/pool_allocator.h>
#include <common/main_thread_call_list.h>
#include <graphics/drawobj/effect_path.h>
#include <std/new>
#include <std/stdlib.h>
#include <shell_svc/shell_util.h>
#include "app_common_net.h"
#include "app_common_webview_listener.h"
#include "initialsetup_message_dialog_listener.h"
#include "initialsetup_main.h"

using namespace paf;

extern "C" {
void ScePafWebMapView_5E7D0BE7(void);
int SceShellUtil_5C5373B9(void);

extern const char sceProcessName[] = "SceInitialSetup";
extern const char sceUserMainThreadName[] = "SceInitialSetupMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x40000;
unsigned int sceLibcHeapExtendedAlloc = 1;
unsigned int sceLibcHeapSize = 0x6000000;
}

InitialSetupMessageDialogListener g_messageDialogListener;

namespace {

Module *s_webMapViewModule = NULL;
AppCommonWebViewListener *s_webViewListener;
AppCommonWebViewDataListener *s_webViewDataListener;

void onMainThreadCall(void *userdata);
void onFirstbootPluginUnloaded(void *userdata);

void initialSetupMain(void)
{
	s_webMapViewModule = new Module("vs0:/sys/external/libpaf_web_map_view.suprx", NULL, 0, NULL);
	if (s_webMapViewModule == NULL)
		return;

	s_webViewListener = new AppCommonWebViewListener();
	s_webViewDataListener = new AppCommonWebViewDataListener();

	memory::PoolAllocator *netPool =
		new memory::PoolAllocator(NULL, 0x200000, 32, "initialsetup", NULL);

	AppCommonNetInitParam netParam;
	netParam.netMemory = netPool->Alloc();
	netParam.netMemSize = 0x200000;
	netParam.netFlags = 0;
	netParam.sslMemSize = 0x100000;
	netParam.httpMemSize = 0x100000;
	appCommonNetSetParam(&netParam);
	appCommonNpInit();

	if (sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT) != 0)
		sce_paf_printf_dummy();
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG) != 0)
		sce_paf_printf_dummy();

	s_webViewListener->SetMiniWebCore();
	s_webViewListener->SetMemorySize(0x600000);

	Framework::InitParam fwParam;
	fwParam.mode = Framework::Mode_Normal;
	fwParam.graph_heap_size_on_main_memory = 0;
	fwParam.graph_heap_size_on_video_memory = 0xA00000;
	fwParam.text_surface_pool_size = 0x100000;
	fwParam.webview_listener = s_webViewListener;
	fwParam.listener_E638AA1F = s_webViewDataListener;
	fwParam.message_dialog_listener = &g_messageDialogListener;

	Framework *framework = new Framework(fwParam);

	ScePafWebMapView_5E7D0BE7();
	appCommonTilebackendInit("SceInitialSetup", 0x900000, 896, 448,
				 static_cast<SceKernelMemBlockType>(0x0C208060));
	initialSetupRegisterRendererFactory(framework);
	initialSetupRegisterDrawHook(framework);
	framework->LoadCommonResourceAsync(NULL);
	ScePafToplevel_397DD062(framework, "vs0:data/internal/effects", 31);

	Plugin::InitParam param;
	param.name = "firstboot_plugin";
	param.resource_file = "vs0:vsh/initialsetup/firstboot_plugin.rco";
	param.caller_name = "__main__";
	param.set_param_func = firstboot_plugin_set_param;
	param.init_func = firstboot_plugin_init;
	param.start_func = firstboot_plugin_start;
	param.stop_func = firstboot_plugin_stop;
	param.exit_func = firstboot_plugin_exit;
	param.draw_priority = 140;
	param.unload_callback = onFirstbootPluginUnloaded;
	Plugin::LoadAsync(param, NULL, Plugin::LoadUnloadOption_None);

	common::MainThreadCallList::Register(onMainThreadCall, NULL);
	framework->Run();

	if (s_webViewListener != NULL)
		delete s_webViewListener;
	if (s_webViewDataListener != NULL)
		delete s_webViewDataListener;
	if (s_webMapViewModule != NULL)
		delete s_webMapViewModule;
	if (framework != NULL)
		delete framework;

	sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
	appCommonTilebackendTerm();
	appCommonNpTerm();
}

} /* namespace */

int main(void)
{
	sceShellUtilInitEvents(0);
	initialSetupMain();
	SceShellUtil_5C5373B9();
	return 0;
}

namespace {

/* the application manager's events, for initialsetup_plugin's controller */
void onMainThreadCall(void *userdata)
{
	(void)userdata;

	int eventNum;
	SceAppMgrAppEvent event;

	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; i++) {
		sceAppMgrReceiveEvent(&event);
		Plugin *plugin = Plugin::Find("initialsetup_plugin");
		if (plugin == NULL)
			continue;
		InitialSetupPluginInterface *iface =
			static_cast<InitialSetupPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL)
			iface->notifyEvent(reinterpret_cast<const int32_t *>(&event));
	}
}

/* the first-boot plugin gone: initial setup is over */
void onFirstbootPluginUnloaded(void *userdata)
{
	(void)userdata;
	sceAppMgrDestroyAppByName(NULL);
}

} /* namespace */
