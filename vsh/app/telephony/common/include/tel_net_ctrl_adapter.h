/*
 * tel_net_ctrl_adapter.h: the plugin's link to SceNetCtl's inet callbacks
 * ("SceTelNetCtrlAdapter"). Observers hear every callback; Connect and
 * Disconnect wait for the callback that ends them.
 */
#ifndef TEL_NET_CTRL_ADAPTER_H
#define TEL_NET_CTRL_ADAPTER_H

#include "tel_common.h"
#include "tel_event_cond.h"
#include "tel_observable_impl.h"

namespace telephony {
namespace gui {
namespace common {

/* the network Connect asks for */
struct TelNetConnectParam {
	enum Type {
		TYPE_PHONE = 1,
		TYPE_WLAN = 2,
		TYPE_ADHOC = 3
	};
	int m_type;
};

class TelNetCtrlAdapterInterface : public TelObservableInterface {
public:
	/* events the adapter sends */
	enum EventId {
		/* a SceNetCtl callback: the argument is its event, the result the inet status */
		EVENT_NET_CTL_CALLBACK = 0x20024,
		EVENT_CONNECTED = 0x21100,
		EVENT_DISCONNECTED = 0x21101
	};

	virtual TelephonyResult NotifyInetEvent(int type) = 0;
	virtual TelephonyResult GetInetState(int *state) = 0;
	virtual TelephonyResult GetAdhocState(int *state) = 0;
	virtual TelephonyResult StartConnect(const TelNetConnectParam *param) = 0;
	virtual TelephonyResult Connect(const TelNetConnectParam *param) = 0;
	virtual TelephonyResult StartDisconnect() = 0;
	virtual TelephonyResult Disconnect() = 0;
	virtual TelephonyResult GetResult(int eventType, int *errorCode) = 0;
};

class TelNetCtrlAdapter : public TelObservableImpl<TelNetCtrlAdapterInterface> {
public:
	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	static TelNetCtrlAdapter *GetInstance();

	TelNetCtrlAdapter();
	virtual ~TelNetCtrlAdapter();

	virtual TelephonyResult NotifyInetEvent(int type);
	virtual TelephonyResult GetInetState(int *state);
	virtual TelephonyResult GetAdhocState(int *state);
	virtual TelephonyResult StartConnect(const TelNetConnectParam *param);
	virtual TelephonyResult Connect(const TelNetConnectParam *param);
	virtual TelephonyResult StartDisconnect();
	virtual TelephonyResult Disconnect();
	virtual TelephonyResult GetResult(int eventType, int *errorCode);

	/* wakes a caller waiting for SceNetCtl's answer, with "canceled" */
	TelephonyResult Abort();
	/* whether the WLAN is switched on */
	TelephonyResult IsWlanEnabled(bool *enabled);

private:
	/* the notification types NotifyInetEvent posts */
	enum InetNotifyType {
		INET_NOTIFY_DISCONNECT = 1,
		INET_NOTIFY_CONNECT = 2
	};

	/* SceNetCtl callback events */
	enum NetCtlEvent {
		NET_CTL_EVENT_CONNECTED = 2,
		NET_CTL_EVENT_DISCONNECTED = 3
	};

	TelephonyResult RegisterCallback();
	TelephonyResult UnregisterCallback();
	void OnNetCtlEvent(int event);

	static void NetCtlCallback(int event, void *arg);
	static void CheckCallback(void *arg);

	static TelNetCtrlAdapter *s_instance;

	int m_callbackId;
	paf::thread::Mutex m_mutex;
	TelEventCond m_cond;
};

/*
 * keeps the network connections alive while it lives: a timer has the
 * network stack refresh them every ten seconds until it is destroyed.
 */
class TelNetKeepAliveTimer : public TelObserver {
public:
	TelNetKeepAliveTimer();
	virtual ~TelNetKeepAliveTimer();
	/* the timer fired: refreshes the connections and starts the next one */
	virtual void OnNotify(const TelEventInfo &event);

private:
	SceUID m_timerId;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_NET_CTRL_ADAPTER_H */
