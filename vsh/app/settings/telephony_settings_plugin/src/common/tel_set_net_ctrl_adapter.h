#ifndef TEL_SET_NET_CTRL_ADAPTER_H
#define TEL_SET_NET_CTRL_ADAPTER_H

#include "tel_common.h"
#include "tel_observable_impl.h"
#include "tel_net_ctrl_adapter.h"

namespace telephony {
namespace settings {

class TelSetNetCtrlAdapterInterface : public TelObservableInterface {
public:
	virtual ~TelSetNetCtrlAdapterInterface() {}
	virtual TelephonyResult Initialize() = 0;
	virtual TelephonyResult Terminate() = 0;
	virtual TelephonyResult NotifyInetEvent(int type) = 0;
	virtual TelephonyResult GetInetState(int *state) = 0;
	virtual TelephonyResult GetAdhocState(int *state) = 0;
	virtual TelephonyResult StartConnect(const telephony::gui::common::TelNetConnectParam *param) = 0;
	virtual TelephonyResult StartDisconnect() = 0;
	virtual TelephonyResult GetResult(int eventType, int *errorCode) = 0;
};

class TelSetNetCtrlAdapter
	: public telephony::gui::common::TelObservableImpl<TelSetNetCtrlAdapterInterface> {
public:
	enum {
		EVENT_NET_CTL_CALLBACK = 0x20024
	};

	TelSetNetCtrlAdapter();
	virtual ~TelSetNetCtrlAdapter() {}

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual TelephonyResult NotifyInetEvent(int type);
	virtual TelephonyResult GetInetState(int *state);
	virtual TelephonyResult GetAdhocState(int *state);
	virtual TelephonyResult StartConnect(const telephony::gui::common::TelNetConnectParam *param);
	virtual TelephonyResult StartDisconnect();
	virtual TelephonyResult GetResult(int eventType, int *errorCode);

	static void NetCtlCallback(int event, void *arg);
	static void CheckCallback(void *arg);

private:
	int m_callbackId;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_SET_NET_CTRL_ADAPTER_H */
