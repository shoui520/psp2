/*
 * tel_init_ps_button_util.cpp: TelInitPsButtonUtil ("SceTelInitPsButtonUtil")
 * (3.650.011-CEX: 0x810010d0..0x8100135f).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <plugin.h>
#include "plugins.h"
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::initial_check;

TelInitPsButtonUtil *TelInitPsButtonUtil::s_instance = NULL;

namespace {
typedef int (*PsButtonCallback)(int eventType, int arg);
typedef void (*AddPsCallbackFunc)(PsButtonCallback cb, int priority);
typedef void (*RemovePsCallbackFunc)(PsButtonCallback cb);
} /* namespace */

TelInitPsButtonUtil::TelInitPsButtonUtil()
	: m_mutex("SceTelInitPsButtonUtil", 0), m_lockCount(0)
{
}

TelInitPsButtonUtil::~TelInitPsButtonUtil()
{
}

TelephonyResult TelInitPsButtonUtil::CreateInstance()
{
	TelephonyResult ret;

	if (s_instance == NULL) {
		s_instance = new (telGetAllocator()) TelInitPsButtonUtil();
		if (s_instance == NULL) {
			ret.SetCode(TEL_INIT_ERR_NO_MEMORY);
		} else {
			paf::Plugin *plugin = paf::Plugin::Find("power_manage_plugin");

			if (plugin != NULL) {
				ShellPluginInterface *iface =
					static_cast<ShellPluginInterface *>(
						plugin->GetInterface(1));

				if (iface != NULL) {
					AddPsCallbackFunc addCb =
						reinterpret_cast<AddPsCallbackFunc>(
							iface->func[POWER_MANAGE_PLUGIN_FUNC_ADD_CALLBACK]);

					if (addCb != NULL)
						addCb(OnPsButtonCallback, 0);
				}
			}
		}
	}
	return ret;
}

TelephonyResult TelInitPsButtonUtil::DestroyInstance()
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		paf::Plugin *plugin = paf::Plugin::Find("power_manage_plugin");

		if (plugin != NULL) {
			ShellPluginInterface *iface =
				static_cast<ShellPluginInterface *>(plugin->GetInterface(1));

			if (iface != NULL) {
				RemovePsCallbackFunc removeCb =
					reinterpret_cast<RemovePsCallbackFunc>(
						iface->func[POWER_MANAGE_PLUGIN_FUNC_REMOVE_CALLBACK]);

				if (removeCb != NULL)
					removeCb(OnPsButtonCallback);
			}
		}
		delete s_instance;
		s_instance = NULL;
	}
	return ret;
}

TelephonyResult TelInitPsButtonUtil::Lock()
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		TelInitPsButtonUtil *inst = s_instance;

		inst->m_mutex.Lock();
		++inst->m_lockCount;
		TelephonyResult ok;
		inst->m_mutex.Unlock();
		ret = ok;
	} else {
		ret.SetCode(TEL_INIT_ERR_ALREADY_UNLOCKED);
	}
	return ret;
}

TelephonyResult TelInitPsButtonUtil::Unlock()
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		TelInitPsButtonUtil *inst = s_instance;
		TelephonyResult inner;

		inst->m_mutex.Lock();
		if (inst->m_lockCount <= 0)
			inner.SetCode(TEL_INIT_ERR_ALREADY_UNLOCKED);
		else
			--inst->m_lockCount;
		inst->m_mutex.Unlock();
		ret = inner;
	} else {
		ret.SetCode(TEL_INIT_ERR_ALREADY_UNLOCKED);
	}
	return ret;
}

int TelInitPsButtonUtil::OnPsButtonCallback(int eventType, int arg)
{
	(void)arg;
	if (eventType == 0 && s_instance != NULL) {
		s_instance->m_mutex.Lock();
		int count = s_instance->m_lockCount;
		s_instance->m_mutex.Unlock();
		if (count != 0) {
			paf::Plugin *plugin = paf::Plugin::Find("impose_plugin");

			if (plugin != NULL) {
				ImposePluginInterface *iface =
					static_cast<ImposePluginInterface *>(
						plugin->GetInterface(1));

				if (iface != NULL && iface->zoomRefuse != NULL)
					iface->zoomRefuse();
			}
			return 1;
		}
	}
	return 0;
}
