/*
 * signup_main.cpp: SceSignup (NPXS10018) entry point, framework setup,
 * BGM wrapper, and signup_plugin bootstrap.
 */
#include <appmgr.h>
#include <np.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <framework.h>
#include <file/localfile.h>
#include <plugin.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "app_common_net.h"
#include "signup_plugin.h"

struct SignupBgmOpenParam {
	int32_t loopCount;
	uint8_t mode;
	uint8_t pad[3];
	int32_t reserved[2];
};

int32_t signupBgmInit(uint8_t mode);
int32_t signupBgmTerm();
int32_t signupBgmSetFile(const char *path, const SignupBgmOpenParam *param);
int32_t signupBgmControl(uint8_t cmd, int32_t arg);
int32_t signupBgmSetRepeat(uint8_t repeatMode);

extern "C" {
const char sceProcessName[] = "SceSignup";
const char sceUserMainThreadName[] = "SceSignup";
const int sceUserMainThreadPriority = 0x100000F3;
}

class SignupMainResource;

namespace {

using namespace paf;

class SignupBgm {
public:
	SignupBgm();
	virtual ~SignupBgm();
	void Play(const char *path);
	void Stop();

private:
	bool m_initialized;
};

SignupBgm::SignupBgm() : m_initialized(false)
{
	if (signupBgmInit(0) >= 0)
		m_initialized = true;
}

SignupBgm::~SignupBgm()
{
	if (m_initialized)
		signupBgmTerm();
}

void SignupBgm::Play(const char *path)
{
	if (!m_initialized)
		return;

	char pathBuf[0x401];
	sce_paf_strncpy(pathBuf, path, 0x400);
	pathBuf[0x400] = '\0';

	SignupBgmOpenParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.loopCount = -1;

	if (signupBgmSetFile(pathBuf, &param) >= 0) {
		signupBgmSetRepeat(2);
		signupBgmControl(0, 0);
	}
}

void SignupBgm::Stop()
{
	if (m_initialized)
		signupBgmControl(2, 0);
}

class SignupMain {
public:
	SignupMain();
	virtual ~SignupMain();

	SignupBgm m_bgm;
};

SignupMain *s_main;
static common::SharedPtr<SignupMainResource> s_mainResource;

void OnPostFrameworkInit()
{
}

void OnPreShutdown()
{
}

void OnPreFinish()
{
}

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
	if (s_main != NULL) {
		OnPreFinish();
		if (sceAppMgrDestroyAppByName(NULL) < 0) {
			Framework *framework = Framework::Instance();
			if (framework != NULL)
				framework->RequestShutdown();
		}
	}
}

void LoadPlugin(SignupMain *, Plugin::NotifyCallback notify)
{
	Plugin::InitParam init;
	init.name.assign("signup_plugin");
	init.resource_file.assign("vs0:app/NPXS10018/signup_plugin.rco");
	init.caller_name.assign("__main__");
	init.set_param_func = SignupSetParam;
	init.init_func = SignupInit;
	init.start_func = SignupStart;
	init.stop_func = SignupStop;
	init.exit_func = SignupExit;
	init.notify_callback = notify;
	Plugin::LoadAsync(init, NULL, 0);
}

SignupMain::SignupMain()
{
#if FW_TYPE_TOOL
	const char *bgmPath = "pd0:data/systembgm/signup.at9";
	if (!LocalFile::Exists(bgmPath))
		bgmPath = "vs0:app/NPXS10018/bgm.at9";
	m_bgm.Play(bgmPath);
#else
	m_bgm.Play("pd0:data/systembgm/signup.at9");
#endif

	AppCommonNetInitParam net;
	sce_paf_memset(&net, 0, sizeof(net));
	net.sslMemSize = 0x4B000;
	net.httpMemSize = 0x1E000;
	appCommonNetSetParam(&net);
	appCommonNpInit();

	Framework::InitParam init;
	init.surface_pool_size = 0x600000;
	init.mode = Framework::Mode_Application;
	Framework *framework = new Framework(init);
	common::MainThreadCallList::Register(PollEvents, this);
	OnPostFrameworkInit();
	framework->LoadCommonResourceAsync(NULL);
	LoadPlugin(this, OnSignupFinished);
}

inline SignupMain::~SignupMain()
{
	OnPreShutdown();
	common::MainThreadCallList::Unregister(PollEvents, this);
	delete Framework::Instance();
	appCommonNpTerm();
	m_bgm.Stop();
}

void Init()
{
	if (s_main == NULL)
		s_main = new SignupMain();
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

} // namespace

int main()
{
	Init();
	Run();
	Term();
	return 0;
}
