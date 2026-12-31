#pragma once

#include <stdint.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <std/string.h>
#include <thread/thread.h>

class SignupApp;

void SignupSetParam(paf::Plugin::InitParam2 *param);
void SignupInit(paf::Plugin *plugin);
void SignupStart(paf::Plugin *plugin);
void SignupStop(paf::Plugin *plugin);
void SignupExit(paf::Plugin *plugin);

class SignupPlugin {
public:
	explicit SignupPlugin(paf::Plugin *plugin);
	virtual ~SignupPlugin();

	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static void StartInstance();
	static void StopInstance();
	static paf::Plugin *GetPlugin()
	{
		return s_instance != NULL ? s_instance->m_plugin : NULL;
	}
	static int32_t GetCurrentTick(paf::rtc::Tick *tick);
	static int32_t GetCurrentDateTime(paf::rtc::DateTime *date);
	static bool IsFlagSet();
	static void SetFlag(bool value);
	static bool HasFrontTouch();
	static bool IsDebugEnv();

	void Start();
	void OnAppFinished(int32_t result, void *userData);

	static SignupPlugin *s_instance;

	paf::Plugin *m_plugin;
	SignupApp *m_app;
	paf::thread::Mutex m_mutex;
	paf::string m_npEnv;
	bool m_flag;
	int32_t m_region;
};
