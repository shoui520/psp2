#include "quick_signup_plugin.h"
#include "quick_signup_app.h"
#include "quick_signup_internal.h"
#include "signin_ext_internal.h"

void QuickSignupSetParam(paf::Plugin::InitParam2 *param)
{
	SigninExtRegisterWidgetFactory();
	param->draw_priority = 100;
}

QuickSignupPlugin *QuickSignupPlugin::s_instance = NULL;

QuickSignupPlugin::~QuickSignupPlugin()
{
}

void QuickSignupPlugin::Create(paf::Plugin *plugin)
{
	s_instance = new QuickSignupPlugin(plugin);
	QuickSignupJobQueueInit();
}

void QuickSignupPlugin::Destroy()
{
	if (s_instance != NULL) {
		paf::thread::Mutex *mutex = &s_instance->m_mutex;
		mutex->Lock();
		mutex->Unlock();
	}
	QuickSignupJobQueueTerm();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

void QuickSignupInit(paf::Plugin *plugin)
{
	QuickSignupPlugin::Create(plugin);
}

void QuickSignupPlugin::OnAppFinished(int32_t result, void *)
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

void QuickSignupPlugin::Start()
{
	m_mutex.Lock();
	m_app = new QuickSignupApp();
	if (m_app != NULL) {
		Callback1<int32_t> *callback = new MemberCallback1<QuickSignupPlugin, int32_t>(
			this, &QuickSignupPlugin::OnAppFinished);
		m_app->Start(callback);
	} else {
		m_plugin->Notify(-3);
		m_mutex.Unlock();
	}
}

void QuickSignupPlugin::StartInstance()
{
	if (s_instance != NULL)
		s_instance->Start();
}

void QuickSignupStart(paf::Plugin *)
{
	QuickSignupPlugin::StartInstance();
}

void QuickSignupPlugin::StopInstance()
{
	if (s_instance != NULL && s_instance->m_app != NULL)
		s_instance->m_app->Abort();
}

void QuickSignupStop(paf::Plugin *)
{
	QuickSignupPlugin::StopInstance();
}

void QuickSignupExit(paf::Plugin *)
{
	QuickSignupPlugin::Destroy();
	SigninExtUnregisterWidgetFactory();
}

int32_t QuickSignupPlugin::GetCurrentDateTime(paf::rtc::DateTime *date)
{
	paf::rtc::Tick tick;
	int32_t result = -1;
	if (s_instance == NULL) {
		paf::rtc::GetCurrentTick(&tick);
	} else {
		result = paf::rtc::GetCurrentNetworkTick(&tick);
		if (result < 0)
			paf::rtc::GetCurrentTick(&tick);
		else
			result = 0;
	}
	paf::rtc::ConvertTickToDateTime(&tick, date, NULL);
	return result;
}
