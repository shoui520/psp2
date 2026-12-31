/*
 * signup_plugin.cpp: SceSignup plugin lifecycle, mutex, NP environment,
 * region, and RTC helpers.
 */
#include "signup_plugin.h"
#include <rtc.h>
#include <system/system.h>
#include "signup_app.h"
#include "signup_internal.h"

void SigninExtRegisterWidgetFactory(void);
void SigninExtUnregisterWidgetFactory(void);

extern "C" {
int32_t sceNpCommonGetNpEnviroment(char *outEnv);
int32_t sceRegMgrSrvGetRegion();
}

/* paf's widget/page lookups build hash-only IDParams from this empty name */
const char paf::s_empty_name[] = "";

void SignupJobQueueInit();
void SignupJobQueueTerm();
void SignupEventManagerCreate();
void SignupEventManagerDestroy();
void SignupImageManagerCreate(paf::graph::SurfacePool *pool);
void SignupImageManagerDestroy();

void SignupSetParam(paf::Plugin::InitParam2 *param)
{
	SigninExtRegisterWidgetFactory();
	param->draw_priority = 100;
}

void SignupInit(paf::Plugin *plugin)
{
	SignupPlugin::Create(plugin);
}

void SignupStart(paf::Plugin *)
{
	SignupPlugin::StartInstance();
}

void SignupStop(paf::Plugin *)
{
	SignupPlugin::StopInstance();
}

void SignupExit(paf::Plugin *)
{
	SignupPlugin::Destroy();
	SigninExtUnregisterWidgetFactory();
}

SignupPlugin *SignupPlugin::s_instance = NULL;

SignupPlugin::SignupPlugin(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_app(NULL),
	  m_mutex("SceSignup", 0),
	  m_npEnv("np"),
	  m_flag(false),
	  m_region(0)
{
	char envBuf[20];
	if (sceNpCommonGetNpEnviroment(envBuf) >= 0)
		m_npEnv.assign(envBuf);

	int32_t region = sceRegMgrSrvGetRegion();
	if (region > 0)
		m_region = region;
}

SignupPlugin::~SignupPlugin()
{
}

void SignupPlugin::Create(paf::Plugin *plugin)
{
	s_instance = new SignupPlugin(plugin);
	SignupJobQueueInit();
	SignupImageManagerCreate(NULL);
	SignupEventManagerCreate();
}

void SignupPlugin::Destroy()
{
	if (s_instance != NULL) {
		paf::thread::Mutex *mutex = &s_instance->m_mutex;
		mutex->Lock();
		mutex->Unlock();
	}
	SignupEventManagerDestroy();
	SignupImageManagerDestroy();
	SignupJobQueueTerm();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

void SignupPlugin::OnAppFinished(int32_t result, void *)
{
	if (m_app != NULL) {
		delete m_app;
		m_app = NULL;
	}
	if (result > 0)
		result = -3;
	m_plugin->Notify(result);
	m_mutex.Unlock();
}

void SignupPlugin::Start()
{
	m_mutex.Lock();
	m_app = new SignupApp();
	if (m_app == NULL) {
		m_plugin->Notify(-3);
		m_mutex.Unlock();
		return;
	}
	m_app->Start(new MemberCallback1<SignupPlugin, int32_t>(
		this, &SignupPlugin::OnAppFinished));
}

void SignupPlugin::StartInstance()
{
	if (s_instance != NULL)
		s_instance->Start();
}

void SignupPlugin::StopInstance()
{
	if (s_instance != NULL && s_instance->m_app != NULL)
		s_instance->m_app->Abort();
}

int32_t SignupPlugin::GetCurrentTick(paf::rtc::Tick *tick)
{
	SceRtcTick networkTick;
	if (s_instance == NULL) {
		paf::rtc::GetCurrentTick(tick);
		return -1;
	}
	int32_t ret = sceRtcGetCurrentAdNetworkTick(&networkTick);
	if (ret < 0)
		sceRtcGetCurrentTick(&networkTick);
	*tick = networkTick.tick;
	return ret;
}

int32_t SignupPlugin::GetCurrentDateTime(paf::rtc::DateTime *date)
{
	paf::rtc::Tick tick;
	int32_t ret;
	if (s_instance == NULL) {
		paf::rtc::GetCurrentTick(&tick);
		ret = -1;
	} else {
		SceRtcTick networkTick;
		ret = sceRtcGetCurrentAdNetworkTick(&networkTick);
		if (ret < 0)
			sceRtcGetCurrentTick(&networkTick);
		tick = networkTick.tick;
	}
	paf::rtc::ConvertTickToDateTime(&tick, date, NULL);
	return ret;
}

bool SignupPlugin::IsFlagSet()
{
	if (s_instance != NULL)
		return s_instance->m_flag;
	return false;
}

void SignupPlugin::SetFlag(bool value)
{
	if (s_instance != NULL)
		s_instance->m_flag = value;
}

bool SignupPlugin::HasFrontTouch()
{
	return paf::system::Capability::HasFrontTouch();
}

bool SignupPlugin::IsDebugEnv()
{
	return s_instance != NULL && s_instance->m_region == 13;
}
