/*
 * tel_init_indicator_util.cpp: TelInitIndicatorUtil ("SceTelInitIndicatorUtil")
 * (3.650.011-CEX: 0x810005a8..0x81000853).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <plugin.h>
#include <thread/thread.h>
#include "src/indicator_plugin/src/indicator_interface.h"
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::initial_check;

TelInitIndicatorUtil *TelInitIndicatorUtil::s_instance = NULL;

TelInitIndicatorUtil::TelInitIndicatorUtil()
	: m_mutex("SceTelInitIndicatorUtil", 0), m_lockCount(0)
{
}

TelInitIndicatorUtil::~TelInitIndicatorUtil()
{
}

TelephonyResult TelInitIndicatorUtil::CreateInstance()
{
	TelephonyResult ret;

	if (s_instance == NULL) {
		s_instance = new (telGetAllocator()) TelInitIndicatorUtil();
		if (s_instance == NULL)
			ret.SetCode(TEL_INIT_ERR_NO_MEMORY);
	}
	return ret;
}

TelephonyResult TelInitIndicatorUtil::UnlockInternal()
{
	TelephonyResult ret;

	m_mutex.Lock();
	if (m_lockCount <= 0) {
		ret.SetCode(TEL_INIT_ERR_ALREADY_UNLOCKED);
	} else {
		--m_lockCount;
		if (m_lockCount == 0) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::Plugin *plugin = paf::Plugin::Find("indicator_plugin");

			if (plugin != NULL) {
				IndicatorPluginInterface *iface =
					static_cast<IndicatorPluginInterface *>(
						plugin->GetInterface(1));

				if (iface != NULL && iface->UnlockButton != NULL)
					iface->UnlockButton();
			}
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
	}
	m_mutex.Unlock();
	return ret;
}

TelephonyResult TelInitIndicatorUtil::Unlock()
{
	TelephonyResult ret;

	if (s_instance != NULL)
		ret = s_instance->UnlockInternal();
	else
		ret.SetCode(TEL_INIT_ERR_ALREADY_UNLOCKED);
	return ret;
}

TelephonyResult TelInitIndicatorUtil::DestroyInstance()
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		while (Unlock().GetCode() == 0) {
		}
		delete s_instance;
		s_instance = NULL;
	} else {
		ret.SetCode((int)0x80102805);
	}
	return ret;
}

TelephonyResult TelInitIndicatorUtil::Lock()
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		TelInitIndicatorUtil *inst = s_instance;

		inst->m_mutex.Lock();
		if (inst->m_lockCount == 0) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::Plugin *plugin = paf::Plugin::Find("indicator_plugin");

			if (plugin != NULL) {
				IndicatorPluginInterface *iface =
					static_cast<IndicatorPluginInterface *>(
						plugin->GetInterface(1));

				if (iface != NULL && iface->LockButton != NULL)
					iface->LockButton();
			}
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
		++inst->m_lockCount;
		TelephonyResult ok;
		inst->m_mutex.Unlock();
		ret = ok;
	} else {
		ret.SetCode(TEL_INIT_ERR_ALREADY_UNLOCKED);
	}
	return ret;
}
