/*
 * signup_plugin_loader.cpp: Async paf::Plugin loader task
 * (0x81032bfc..0x81032e2c).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include "signup_internal.h"

using namespace paf;

class SignupPluginLoadTask : public SignupTaskBase {
public:
	SignupPluginLoadTask(Callback1<int32_t> *onComplete,
			     Callback1<Plugin::InitParam *> *onSetup,
			     Callback1<int32_t *> *onNotify)
		: SignupTaskBase(onComplete),
		  m_onSetup(onSetup),
		  m_onNotify(onNotify),
		  m_pluginName(),
		  m_notifyResult(0x7FFFFFFF)
	{
	}

	virtual ~SignupPluginLoadTask()
	{
		if (m_onSetup != NULL) {
			delete m_onSetup;
			m_onSetup = NULL;
		}
		if (m_onNotify != NULL) {
			delete m_onNotify;
			m_onNotify = NULL;
		}
	}

	virtual void Start()
	{
		Plugin::InitParam param;
		if (m_onSetup != NULL)
			m_onSetup->Invoke(&param);
		param.notify_callback = OnPluginNotify;
		param.unload_callback = OnPluginUnload;
		param.param = this;
		m_pluginName = param.name;
		Plugin::LoadAsync(param, OnLoadFinished, 0);
	}

	virtual void Abort()
	{
		m_notifyResult = -1;
		Plugin *plugin = Plugin::Find(m_pluginName.c_str());
		if (plugin != NULL)
			Plugin::UnloadAsync(plugin, NULL, 0);
	}

private:
	static void OnLoadFinished(Plugin *plugin)
	{
		SignupPluginLoadTask *task = static_cast<SignupPluginLoadTask *>(plugin->m_param);
		if (task->m_notifyResult == -1) {
			Plugin *found = Plugin::Find(task->m_pluginName.c_str());
			if (found != NULL)
				Plugin::UnloadAsync(found, NULL, 0);
		}
	}

	static void OnPluginNotify(int32_t event, void *userdata)
	{
		SignupPluginLoadTask *task = static_cast<SignupPluginLoadTask *>(userdata);
		int32_t result = event;
		if (task->m_notifyResult != -1) {
			if (task->m_onNotify != NULL)
				task->m_onNotify->Invoke(&result);
			task->m_notifyResult = result;
			Plugin *found = Plugin::Find(task->m_pluginName.c_str());
			if (found != NULL)
				Plugin::UnloadAsync(found, NULL, 0);
		}
	}

	static void OnPluginUnload(void *userdata)
	{
		SignupPluginLoadTask *task = static_cast<SignupPluginLoadTask *>(userdata);
		task->Complete(task->m_notifyResult);
	}

	Callback1<Plugin::InitParam *> *m_onSetup;
	Callback1<int32_t *> *m_onNotify;
	paf::string m_pluginName;
	int32_t m_notifyResult;
};

void SignupLoadPluginAsync(Callback1<int32_t> *onComplete,
			   Callback1<Plugin::InitParam *> *onSetup,
			   Callback1<int32_t *> *onNotify)
{
	SignupPluginLoadTask *task = new SignupPluginLoadTask(onComplete, onSetup, onNotify);
	SignupTaskStart(task);
}
