#include <appmgr.h>
#include <np.h>
#include <common/main_thread_call_list.h>
#include <framework.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "app_common_net.h"
#include "quick_signup_plugin.h"

extern "C" {
const char sceProcessName[] = "SceQuickSignup";
const char sceUserMainThreadName[] = "SceQuickSignup";
const int sceUserMainThreadPriority = 0x100000F3;
}

namespace {

using namespace paf;

class QuickSignupMain {
public:
	virtual ~QuickSignupMain();
};

QuickSignupMain *s_main;

void PollEvents(void *)
{
	sceNpCheckCallback();
	int count;
	if (s_main != NULL && sceAppMgrReceiveEventNum(&count) >= 0) {
		SceAppMgrAppEvent event;
		for (int index = 0; index < count; ++index)
			sceAppMgrReceiveEvent(&event);
	}
}

void OnSignupFinished(int32_t, void *)
{
	if (s_main != NULL && sceAppMgrDestroyAppByName(NULL) < 0) {
		Framework *framework = Framework::Instance();
		if (framework != NULL)
			framework->RequestShutdown();
	}
}

void LoadPlugin(QuickSignupMain *, Plugin::NotifyCallback notify)
{
	Plugin::InitParam init;
	init.name.assign("quick_signup_plugin");
	init.resource_file.assign("vs0:app/NPXS10030/quick_signup_plugin.rco");
	init.caller_name.assign("__main__");
	init.set_param_func = QuickSignupSetParam;
	init.init_func = QuickSignupInit;
	init.start_func = QuickSignupStart;
	init.stop_func = QuickSignupStop;
	init.exit_func = QuickSignupExit;
	init.notify_callback = notify;
	Plugin::LoadAsync(init, NULL, 0);
}

void Init()
{
	if (s_main == NULL) {
		QuickSignupMain *app = new QuickSignupMain;
		if (app != NULL) {
			AppCommonNetInitParam net;
			sce_paf_memset(&net, 0, sizeof(net));
			net.sslMemSize = 0x4B000;
			net.httpMemSize = 0x14000;
			appCommonNetSetParam(&net);
			appCommonNpInit();

			rtc::Tick tick = 0;
			rtc::GetCurrentTick(&tick);
			sce_paf_srand(static_cast<unsigned int>(tick));

			Framework::InitParam init;
			init.mode = Framework::Mode_Application;
			init.surface_pool_size = 0x600000;
			Framework *framework = new Framework(init);
			common::MainThreadCallList::Register(PollEvents, app);
			framework->LoadCommonResourceAsync(NULL);
			LoadPlugin(app, OnSignupFinished);
		}
		s_main = app;
	}
}

void Run()
{
	if (s_main != NULL) {
		Framework *framework = Framework::Instance();
		if (framework != NULL)
			framework->Run();
	}
}

void Term()
{
	if (s_main != NULL) {
		delete s_main;
		s_main = NULL;
	}
}

inline QuickSignupMain::~QuickSignupMain()
{
	common::MainThreadCallList::Unregister(PollEvents, this);
	delete Framework::Instance();
	appCommonNpTerm();
}

} // namespace

int main()
{
	Init();
	Run();
	Term();
	return 0;
}
