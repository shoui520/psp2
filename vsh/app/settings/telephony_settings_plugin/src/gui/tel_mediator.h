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
	void HandleUnblockSimFailedEvent(const TelEventInfo &event);
	void HandleUnlockSimFailedEvent(const TelEventInfo &event);
	void HandleGeneralStatusErrorEvent(const TelEventInfo &event);
	void HandleChangePinCodeFailedEvent(const TelEventInfo &event);
	void HandleSetPinProtectionFailedEvent(const TelEventInfo &event);
	void HandleUnblockPinFailedEvent(const TelEventInfo &event);
	void HandleOperatorSettingsSelectedEvent();
	void HandlePageOpenedEvent(const TelEventInfo &event);
	void HandlePageClosedEvent(const TelEventInfo &event);
	void HandlePageActivatedEvent(const TelEventInfo &event);
	void HandlePageDeactivatedEvent(const TelEventInfo &event);
	void HandlePinStatusCheckedEvent(const TelEventInfo &event);
	void HandleCheckSimLockStatusFinishedEvent(const TelEventInfo &event);
	void HandleJobUnlockSimFailedEvent(const TelEventInfo &event);
	void HandleJobUnblockSimFailedEvent(const TelEventInfo &event);
	void HandleJobSetPinProtectionFailedEvent(const TelEventInfo &event);
	void HandleJobChangePinCodeFailedEvent(const TelEventInfo &event);
	void HandleVerifyPinFailedEvent(const TelEventInfo &event);
	void HandleJobUnblockPinFailedEvent(const TelEventInfo &event);
	void HandleGeneralStatusEvent(const TelEventInfo &event);
	void HandleGetNetRegInfoFinishedEvent(const TelEventInfo &event);
	void HandleGetPinRemainFinishedEvent(const TelEventInfo &event);
	void HandleGetSimUnlockRemainFinishedEvent(const TelEventInfo &event);
	void HandleGetSimUnblockRemainFinishedEvent(const TelEventInfo &event);
	void HandleGetSimLockBlockTypeFinishedEvent(const TelEventInfo &event);
	void HandleGetSavedNetRegInfoFinishedEvent(const TelEventInfo &event);
	void HandleInetDidDisconnectEvent(const TelEventInfo &event);
	void HandleCheckPermitSimCardLockRequestFinishedEvent(const TelEventInfo &event);
	void HandleUpdateCheckComVersionRequestFinishedEvent(const TelEventInfo &event);
	void HandleBackToPageEvent(const TelEventInfo &event);

	TelAction m_action;
	TelActionContext m_fsm;
	TelSetShellServiceClientInterface *m_client;
	paf::Plugin *m_plugin;
	int m_launchMode;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_MEDIATOR_H */
