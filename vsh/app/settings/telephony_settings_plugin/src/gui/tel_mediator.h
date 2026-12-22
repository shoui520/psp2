#ifndef TEL_MEDIATOR_H
#define TEL_MEDIATOR_H

#include <plugin.h>
#include "tel_action.h"
#include "tel_mediator_sm.h"
#include "../common/tel_set_main_thread_dispatcher.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

class TelMediator
	: public TelObserver
	, public TelSetMainThreadDispatcher {
public:
	explicit TelMediator(paf::Plugin *plugin);
	virtual ~TelMediator();

	int Initialize();
	int Terminate();
	int Start();
	int Stop();
	int Abort();

	virtual void OnNotify(const TelEventInfo &event);
	virtual void OnHandleEvent(const TelEventInfo &event);

private:
	static void ShellEventCallback(int result, int eventType, int param, void *userData);

	void HandleInputEvent(const TelEventInfo &event);
	void HandleApnListEvent(const TelEventInfo &event);
	void HandleOperatorFoundEvent(const TelEventInfo &event);
	void HandleIsManualNetSelectionEvent(const TelEventInfo &event);
	void HandlePinCodeEnterEvent(const TelEventInfo &event);
	void HandleUnlockSimEnterEvent(const TelEventInfo &event);
	void HandleUnblockSimEnterEvent(const TelEventInfo &event);
	void HandleOperatorSelectEvent(const TelEventInfo &event);

	TelAction m_action;
	TelActionContext m_fsm;
	TelSetShellServiceClientInterface *m_client;
	paf::Plugin *m_plugin;
	int m_launchMode;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_MEDIATOR_H */
