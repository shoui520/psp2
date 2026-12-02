/*
 * SceBgCopyResultBrowser (vs0:app/NPXS10101/eboot.bin): entry point, CommonGuiDialog module
 * loading, PAF framework initialization, and AppMgr lifecycle polling.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <inputdevice/touchscreen/touchscreen.h>
#include <widget/core/environment.h>
#include <sysmodule/sysmodule.h>
#define LSDB_KEYS_DIRECT
#include "../shell/src/livespace_db/lsdb_keys.h"
#include "bgcopy_result_browser.h"

struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

extern "C" {
struct ShellSvcInterface *SceShellSvc_B31E7F1C(void);
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);

extern const char sceProcessName[] = "SceBgCopyResultBrowser";
extern const char sceUserMainThreadName[] = "SceBgCopyResultBrowserMain";
extern const int sceUserMainThreadPriority = 0x100000ED;
extern const unsigned int sceUserMainThreadStackSize = 0x8000;
}

using namespace paf;

namespace {

enum {
	APPMGR_EVENT_ON_ACTIVATE = 0x10000001,
	APPMGR_EVENT_ON_DEACTIVATE = 0x10000002,
	APPMGR_EVENT_ON_QUIT = 0x20000001
};

bool g_isShellSvc = false;
bool g_firstActivate = true;

void onAppMgrPoll(void *userdata)
{
	(void)userdata;

	int eventNum;
	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; i++) {
		SceAppMgrAppEvent event;
		sceAppMgrReceiveEvent(&event);
		if (event.event == APPMGR_EVENT_ON_QUIT) {
			Framework::Instance()->RequestShutdown();
		} else if (event.event == APPMGR_EVENT_ON_ACTIVATE) {
			if (g_firstActivate) {
				g_firstActivate = false;
			} else {
				Framework::Instance()->GetEnvironmentInstance()->SetSuspended(false);
				inputdevice::touchscreen::Unlock(0);
			}
		} else if (event.event == APPMGR_EVENT_ON_DEACTIVATE) {
			Framework::Instance()->GetEnvironmentInstance()->SetSuspended(true);
			inputdevice::touchscreen::Lock(0);
		}
	}
}

int loadModules()
{
	int ret = 0;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
	return ret;
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	loadModules();
	if (SceShellSvc_B31E7F1C() != NULL)
		g_isShellSvc = true;

	Framework::InitParam fwParam;
	Framework::SampleInit(&fwParam);
	if (g_isShellSvc)
		fwParam.mode = Framework::Mode_Application;

	Framework *fw = new Framework(fwParam);
	fw->LoadCommonResourceAsync(NULL);

	Plugin::InitParam pluginParam;
	pluginParam.private_heap_size = 0x100000;
	pluginParam.name = "bgcopy_result_browser_plugin";
	pluginParam.resource_file = "vs0:app/NPXS10101/bgcopy_result_browser_plugin.rco";
	pluginParam.option |= Plugin::Option_WaitWidgetActuallyDestroyed;
	pluginParam.caller_name = "__main__";
	pluginParam.set_param_func = bgCopyPluginSetParam;
	pluginParam.init_func = bgCopyPluginInit;
	pluginParam.start_func = bgCopyPluginStart;
	pluginParam.stop_func = bgCopyPluginStop;
	pluginParam.exit_func = bgCopyPluginExit;

	Plugin::LoadAsync(pluginParam, NULL, Plugin::LoadUnloadOption_None);
	common::MainThreadCallList::Register(onAppMgrPoll, NULL);
	fw->Run();
	common::MainThreadCallList::Unregister(onAppMgrPoll, NULL);
	delete fw;

	return 0;
}
