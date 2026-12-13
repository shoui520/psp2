/*
 * tel_net_ctrl_adapter.cpp: TelNetCtrlAdapter and TelNetKeepAliveTimer
 * (SceTelReg 3.650.011-CEX: 0x810351BE..0x81035AB9).
 */
/* Initialize, which inlines the constructor, calls the observer list's out of line */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR

#include <stddef.h>
#include <libnetctl.h>
#include <libnetctl/netctl_inet_ext.h>
#include <common/main_thread_call_list.h>
#include "src/netctl/netctl_internal.h"
#include "tel_net_ctrl_adapter.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<telephony::TelEventInfo>, paf::allocator<paf::common::SharedPtr<telephony::TelEventInfo> >)

namespace telephony {
namespace gui {
namespace common {

/* what StartConnect answers for a type it does not know */
#define TEL_NET_CTRL_ERR_INVALID_TYPE	(-2136014705)	/* 0x80AF008F */

/* how long Connect and Disconnect wait for SceNetCtl's callback, in milliseconds */
#define TEL_NET_CTRL_WAIT_TIMEOUT	120000

/* how often TelNetKeepAliveTimer refreshes the connections (ms) */
#define TEL_NET_KEEP_ALIVE_INTERVAL	10000

/* the device a phone configuration names */
#define TEL_NET_CTRL_DEVICE_PHONE	2

TelNetCtrlAdapter *TelNetCtrlAdapter::s_instance = NULL;

inline TelNetCtrlAdapter::TelNetCtrlAdapter()
	: TelObservableImpl<TelNetCtrlAdapterInterface>("SceTelNetCtrlAdapter"), m_callbackId(0),
	  m_mutex("SceTelNetCtrlAdapterMutex", 0), m_cond(m_mutex, "SceTelNetCtrlAdapterCond")
{
}

inline TelephonyResult TelNetCtrlAdapter::RegisterCallback()
{
	TelephonyResult ret;

	int err = SceNetCtl_AC326DB7(NetCtlCallback, this, &m_callbackId);
	if (err != SCE_OK)
		ret.SetCode(err);
	else
		paf::common::MainThreadCallList::Register(CheckCallback, this);
	return ret;
}

inline TelephonyResult TelNetCtrlAdapter::UnregisterCallback()
{
	TelephonyResult ret;

	m_cond.Cancel();
	paf::common::MainThreadCallList::Unregister(CheckCallback, this);
	int err = SceNetCtl_229EAA64(m_callbackId);
	if (err != SCE_OK)
		ret.SetCode(err);
	else
		m_callbackId = 0;
	return ret;
}

/* 0x810351BE */
TelephonyResult TelNetCtrlAdapter::Initialize()
{
	TelephonyResult ret;

	s_instance = new (telGetAllocator()) TelNetCtrlAdapter();
	if (s_instance != NULL)
		s_instance->RegisterCallback();
	else
		ret.SetCode(TEL_ERR_NO_MEMORY);
	return ret;
}

/* 0x81035294 */
TelephonyResult TelNetCtrlAdapter::Terminate()
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		ret = s_instance->UnregisterCallback();
		delete s_instance;
		s_instance = NULL;
	}
	return ret;
}

/* 0x81035326 */
TelNetCtrlAdapter *TelNetCtrlAdapter::GetInstance()
{
	return s_instance;
}

/* 0x81035332 */
TelephonyResult TelNetCtrlAdapter::Abort()
{
	TelephonyResult ret;

	m_cond.CancelAll();
	return ret;
}

/* 0x81035344 */
TelephonyResult TelNetCtrlAdapter::NotifyInetEvent(int type)
{
	TelephonyResult ret;

	int err = SceNetCtl_AB1462C5(type);
	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x81035362 */
TelephonyResult TelNetCtrlAdapter::GetInetState(int *state)
{
	TelephonyResult ret;

	int err = SceNetCtl_E8E8DF18(state);
	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x81035380 */
TelephonyResult TelNetCtrlAdapter::GetAdhocState(int *state)
{
	TelephonyResult ret;

	int err = SceNetCtl_0CC36330(state);
	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x8103539E */
TelephonyResult TelNetCtrlAdapter::StartConnect(const TelNetConnectParam *param)
{
	TelephonyResult ret;

	if (param->m_type == TelNetConnectParam::TYPE_PHONE) {
		NetCtlNetConfig config;

		sce_paf_memset(&config, 0, sizeof(config));
		config.device = TEL_NET_CTRL_DEVICE_PHONE;
		config.ipConfig = 0;
		int err = SceNetCtl_17FB44C4(&config);
		if (err != SCE_OK)
			ret.SetCode(err);
	} else if (param->m_type == TelNetConnectParam::TYPE_WLAN) {
		ret.SetCode(TEL_ERR_NOT_ALLOWED);
	} else if (param->m_type == TelNetConnectParam::TYPE_ADHOC) {
		ret.SetCode(TEL_ERR_NOT_ALLOWED);
	} else {
		ret.SetCode(TEL_NET_CTRL_ERR_INVALID_TYPE);
	}
	return ret;
}

/* 0x81035434 */
TelephonyResult TelNetCtrlAdapter::Connect(const TelNetConnectParam *param)
{
	TelephonyResult ret;
	paf::thread::MutexLock lock(&m_mutex);

	if (param->m_type == TelNetConnectParam::TYPE_WLAN ||
	    param->m_type == TelNetConnectParam::TYPE_ADHOC) {
		ret.SetCode(TEL_ERR_NOT_ALLOWED);
		return ret;
	}

	NotifyInetEvent(INET_NOTIFY_CONNECT);
	ret = StartConnect(param);
	if (ret.GetCode() != TEL_OK)
		return ret;

	TelEventList events;

	events.push_back(paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelEventInfo(EVENT_CONNECTED, -1, -1)));
	ret = m_cond.WaitForEvents(TEL_NET_CTRL_WAIT_TIMEOUT, &events);
	if (ret.GetCode() != TEL_OK)
		return ret;

	int errorCode = 0;

	ret = GetResult(NET_CTL_EVENT_CONNECTED, &errorCode);
	if (ret.GetCode() != TEL_OK)
		return ret;
	ret.SetCode(errorCode);
	return ret;
}

/* 0x8103560E */
TelephonyResult TelNetCtrlAdapter::StartDisconnect()
{
	TelephonyResult ret;

	SceNetCtl_DD96DA85();
	return ret;
}

/* 0x8103561A */
TelephonyResult TelNetCtrlAdapter::Disconnect()
{
	TelephonyResult ret;
	int state = SCE_NET_CTL_STATE_DISCONNECTED;

	GetInetState(&state);
	if (state != SCE_NET_CTL_STATE_DISCONNECTED) {
		paf::thread::MutexLock lock(&m_mutex);

		NotifyInetEvent(INET_NOTIFY_DISCONNECT);
		ret = StartDisconnect();
		if (ret.GetCode() != TEL_OK)
			return ret;

		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(EVENT_DISCONNECTED, -1, -1)));
		ret = m_cond.WaitForEvents(TEL_NET_CTRL_WAIT_TIMEOUT, &events);
		if (ret.GetCode() != TEL_OK) {
			TEL_TRACE("TelNetCtrlAdapter::Disconnect error 0x%x\n", ret.GetCode());
			return ret;
		}
	}
	return ret;
}

/* 0x810357B2 */
TelephonyResult TelNetCtrlAdapter::GetResult(int eventType, int *errorCode)
{
	TelephonyResult ret;

	int err = SceNetCtl_300E8877(eventType, errorCode);
	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x810357D4 */
TelephonyResult TelNetCtrlAdapter::IsWlanEnabled(bool *enabled)
{
	TelephonyResult ret;
	int value = 0;

	int err = SceNetCtl_C15740E9(&value);
	if (err != SCE_OK)
		ret.SetCode(err);
	else
		*enabled = value != 0;
	return ret;
}

/* 0x81035820 */
void TelNetCtrlAdapter::OnNetCtlEvent(int event)
{
	int state = SCE_NET_CTL_STATE_DISCONNECTED;

	GetInetState(&state);
	TelEventInfo info(EVENT_NET_CTL_CALLBACK, event, state);
	NotifyObservers(info);
	if (event == NET_CTL_EVENT_DISCONNECTED) {
		TelEventInfo disconnected(EVENT_DISCONNECTED, -1, -1);
		m_cond.OnEvent(disconnected);
	} else if (event == NET_CTL_EVENT_CONNECTED) {
		TelEventInfo connected(EVENT_CONNECTED, -1, -1);
		m_cond.OnEvent(connected);
	}
}

/* 0x810358D8 */
void TelNetCtrlAdapter::NetCtlCallback(int event, void *arg)
{
	if (arg != NULL)
		static_cast<TelNetCtrlAdapter *>(arg)->OnNetCtlEvent(event);
}

/* 0x810358EA */
void TelNetCtrlAdapter::CheckCallback(void *arg)
{
	sceNetCtlCheckCallback();
}

/* 0x810358F2 */
TelNetCtrlAdapter::~TelNetCtrlAdapter()
{
	s_instance = NULL;
}

/* 0x81035968 */
TelNetKeepAliveTimer::TelNetKeepAliveTimer() : m_timerId(0)
{
	TelTimerManager::GetInstance()->StartTimer(TEL_NET_KEEP_ALIVE_INTERVAL, this, &m_timerId);
}

/* 0x810359BC */
TelNetKeepAliveTimer::~TelNetKeepAliveTimer()
{
	TelTimerManager::GetInstance()->CancelTimer(m_timerId);
}

/* 0x81035A68 */
void TelNetKeepAliveTimer::OnNotify(const TelEventInfo &event)
{
	/* every interface, no argument */
	SceNetInternal_4F5E0E8A(-1, 0, 0);
	TelTimerManager::GetInstance()->StartTimer(TEL_NET_KEEP_ALIVE_INTERVAL, this, &m_timerId);
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
