/*
 * SceTelRegMain: entry point, process parameters, PAF framework initialization,
 * WebView / WebUI plugin setup, and tel_reg_main plugin loading.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sysmodule/sysmodule.h>
#include <framework.h>
#include <plugin.h>
#include <module/module.h>
#include <memory/pool_allocator.h>
#include <std/new>
#include "app_common_net.h"
#include "app_common_message_dialog_listener.h"
#include "app_common_webview_listener.h"
#include "tel_reg_main.h"

using namespace paf;

extern "C" {
void ScePafWebMapView_5E7D0BE7(void);
void SceWebUIPlugin_93C92A4A(Plugin::InitParam2 *param);
void SceWebUIPlugin_07F112B1(Plugin *plugin);
void SceWebUIPlugin_9CD848A2(Plugin *plugin);
void SceWebUIPlugin_D480614B(Plugin *plugin);
void SceWebUIPlugin_12EDFFFD(Plugin *plugin);

extern const char sceProcessName[] = "SceTelReg";
extern const char sceUserMainThreadName[] = "SceTelRegMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceLibcHeapSize = 0x200000;
extern const unsigned int sceLibcHeapInitialSize = 0x40000;
extern const unsigned int sceLibcHeapExtendedAlloc = 1;
}

AppCommonMessageDialogListener g_messageDialogListener;

namespace {

Module *s_webMapViewModule = NULL;
AppCommonWebViewDataListener *s_webViewDataListener = NULL;
Module *s_webUiModule = NULL;
AppCommonWebViewListener *s_webViewListener = NULL;

__attribute__((noinline)) void onTelRegMainLoaded(Plugin *plugin)
{
	(void)plugin;
}

__attribute__((noinline)) void onWebUiPluginLoaded(Plugin *plugin)
{
	(void)plugin;
}

__attribute__((noinline)) void onCommonResourceLoaded(void)
{
}

__attribute__((noinline)) void loadTelRegMainPlugin(void)
{
	Plugin::InitParam param;

	param.name = "tel_reg_main";
	param.resource_file = "vs0:app/NPXS10021/tel_reg_main.rco";
	param.caller_name = "__main__";
	param.set_param_func = telRegMainOnSetParam;
	param.init_func = telRegMainOnInit;
	param.start_func = telRegMainOnStart;
	param.stop_func = telRegMainOnStop;
	param.exit_func = telRegMainOnExit;
	Plugin::LoadAsync(param, onTelRegMainLoaded, Plugin::LoadUnloadOption_None);
}

__attribute__((noinline)) void loadWebUiPlugin(void)
{
	s_webUiModule = new Module("vs0:sys/external/web_ui_plugin.suprx", NULL, 0, NULL);

	Plugin::InitParam param;
	param.name = "web_ui_plugin";
	param.resource_file = "vs0:data/external/cdlg/web_ui_plugin.rco";
	param.private_heap_size = 0;
	param.caller_name = "__main__";
	param.draw_priority = 160;
	param.set_param_func = SceWebUIPlugin_93C92A4A;
	param.init_func = SceWebUIPlugin_07F112B1;
	param.start_func = SceWebUIPlugin_9CD848A2;
	param.stop_func = SceWebUIPlugin_D480614B;
	param.exit_func = SceWebUIPlugin_12EDFFFD;
	Plugin::LoadAsync(param, onWebUiPluginLoaded, Plugin::LoadUnloadOption_None);
}

} /* namespace */

int main(void)
{
	memory::PoolAllocator *httpPool = new memory::PoolAllocator(
		NULL, 0x180000, 32, "SceTelRegHttpPool", NULL);

	AppCommonNetInitParam netParam;
	netParam.netMemory = httpPool->Alloc();
	netParam.netMemSize = 0x180000;
	netParam.netFlags = 0;
	netParam.sslMemSize = 0x80000;
	netParam.httpMemSize = 0x100000;
	appCommonNetSetParam(&netParam);

	s_webMapViewModule = new Module("vs0:/sys/external/libpaf_web_map_view.suprx",
					NULL, 0, NULL);
	if (s_webMapViewModule == NULL)
		return -1;

	s_webViewListener = new AppCommonWebViewListener();
	s_webViewDataListener = new AppCommonWebViewDataListener();

	Framework::InitParam fwParam;
	fwParam.mode = Framework::Mode_Application;
	fwParam.webview_listener = s_webViewListener;
	fwParam.listener_E638AA1F = s_webViewDataListener;
	fwParam.message_dialog_listener = &g_messageDialogListener;
	fwParam.surface_pool_size = 0x500000;
	fwParam.text_surface_pool_size = 0x80000;

	Framework *framework = new Framework(fwParam);

	ScePafWebMapView_5E7D0BE7();
	s_webViewListener->SetMemorySize(0x600000);
	framework->LoadCommonResourceAsync(onCommonResourceLoaded);

	appCommonHttpInit();
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);

	loadWebUiPlugin();
	loadTelRegMainPlugin();

	appCommonTilebackendInit("SceTelReg", 0x900000, 896, 448,
				 static_cast<SceKernelMemBlockType>(0x0C208060));

	framework->Run();

	appCommonHttpTerm();

	if (s_webViewListener != NULL)
		delete s_webViewListener;
	if (s_webViewDataListener != NULL)
		delete s_webViewDataListener;
	if (s_webMapViewModule != NULL)
		delete s_webMapViewModule;
	if (framework != NULL)
		delete framework;
	if (s_webUiModule != NULL) {
		delete s_webUiModule;
		s_webUiModule = NULL;
	}

	appCommonTilebackendTerm();
	return 0;
}
