#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR

#include <stddef.h>
#include <libnetctl.h>
#include <libnetctl/netctl_inet_ext.h>
#include <common/main_thread_call_list.h>
#include "src/netctl/netctl_internal.h"
#include "tel_set_net_ctrl_adapter.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kDevicePhone = 2,
	kErrInvalidType = -2136014705 /* 0x80AF008F */
};

} /* namespace */

/* 0x8110C000 */
TelSetNetCtrlAdapter::TelSetNetCtrlAdapter()
	: telephony::gui::common::TelObservableImpl<TelSetNetCtrlAdapterInterface>("SceTelNetCtrlAdapter"),
	  m_callbackId(0)
{
}

/* 0x8110C024 */
TelephonyResult TelSetNetCtrlAdapter::Initialize()
{
	TelephonyResult ret;
	int err = SceNetCtl_AC326DB7(NetCtlCallback, this, &m_callbackId);

	if (err != SCE_OK)
		ret.SetCode(err);
	else
		paf::common::MainThreadCallList::Register(CheckCallback, this);
	return ret;
}

/* 0x8110C05E */
TelephonyResult TelSetNetCtrlAdapter::Terminate()
{
	TelephonyResult ret;

	paf::common::MainThreadCallList::Unregister(CheckCallback, this);
	int err = SceNetCtl_229EAA64(m_callbackId);
	if (err != SCE_OK)
		ret.SetCode(err);
	else
		m_callbackId = 0;
	return ret;
}

/* 0x8110C090 */
TelephonyResult TelSetNetCtrlAdapter::NotifyInetEvent(int type)
{
	TelephonyResult ret;
	int err = SceNetCtl_AB1462C5(type);

	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x8110C0AE */
TelephonyResult TelSetNetCtrlAdapter::GetInetState(int *state)
{
	TelephonyResult ret;
	int err = SceNetCtl_E8E8DF18(state);

	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x8110C0CC */
TelephonyResult TelSetNetCtrlAdapter::GetAdhocState(int *state)
{
	TelephonyResult ret;
	int err = SceNetCtl_0CC36330(state);

	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x8110C0EA */
TelephonyResult TelSetNetCtrlAdapter::StartConnect(
	const telephony::gui::common::TelNetConnectParam *param)
{
	TelephonyResult ret;

	if (param->m_type == telephony::gui::common::TelNetConnectParam::TYPE_PHONE) {
		NetCtlNetConfig config;

		sce_paf_memset(&config, 0, sizeof(config));
		config.device = kDevicePhone;
		config.ipConfig = 0;
		int err = SceNetCtl_17FB44C4(&config);
		if (err != SCE_OK)
			ret.SetCode(err);
	} else if (param->m_type == telephony::gui::common::TelNetConnectParam::TYPE_WLAN) {
		ret.SetCode(TEL_ERR_NOT_ALLOWED);
	} else if (param->m_type == telephony::gui::common::TelNetConnectParam::TYPE_ADHOC) {
		ret.SetCode(TEL_ERR_NOT_ALLOWED);
	} else {
		ret.SetCode(kErrInvalidType);
	}
	return ret;
}

/* 0x8110C160 */
TelephonyResult TelSetNetCtrlAdapter::StartDisconnect()
{
	TelephonyResult ret;

	SceNetCtl_DD96DA85();
	return ret;
}

/* 0x8110C16C */
TelephonyResult TelSetNetCtrlAdapter::GetResult(int eventType, int *errorCode)
{
	TelephonyResult ret;
	int err = SceNetCtl_300E8877(eventType, errorCode);

	if (err != SCE_OK)
		ret.SetCode(err);
	return ret;
}

/* 0x8110C18E */
void TelSetNetCtrlAdapter::NetCtlCallback(int event, void *arg)
{
	if (arg != NULL) {
		TelSetNetCtrlAdapter *self = static_cast<TelSetNetCtrlAdapter *>(arg);
		int state = SCE_NET_CTL_STATE_DISCONNECTED;

		self->GetInetState(&state);
		TelEventInfo info(EVENT_NET_CTL_CALLBACK, event, state);

		self->NotifyObservers(info);
	}
}

/* 0x8110C1F0 */
void TelSetNetCtrlAdapter::CheckCallback(void *arg)
{
	(void)arg;
	sceNetCtlCheckCallback();
}

} /* namespace settings */
} /* namespace telephony */
