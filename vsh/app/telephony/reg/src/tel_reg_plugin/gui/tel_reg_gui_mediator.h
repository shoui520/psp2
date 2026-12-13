/*
 * tel_reg_gui_mediator.h: TelRegGuiMediator, which observes the GUI action and the shell
 * service and feeds their events, on its own message thread, to the GUI state machine.
 */
#ifndef TEL_REG_GUI_MEDIATOR_H
#define TEL_REG_GUI_MEDIATOR_H

#include "tel_reg_gui.h"
#include "tel_reg_gui_mediator_sm.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiMediator : public TelObserver, public TelMessageThread {
public:
	TelRegGuiMediator(paf::Plugin *plugin, TelRegGuiAction *action);
	virtual ~TelRegGuiMediator();

	virtual void OnNotify(const TelEventInfo &event);
	virtual TelephonyResult StopThread();
	virtual void OnHandleEvent(const TelEventInfo &event);

	TelephonyResult Initialize();
	TelephonyResult Start();
	TelephonyResult Terminate();

private:
	void OnNetworkConnectionProcFinished(const TelEventInfo &event);
	void OnCancelProcFinished(const TelEventInfo &event);
	void OnPostConnectionFailedProcFinished(const TelEventInfo &event);
	void OnPostConnectionProcFinished(const TelEventInfo &event);
	void OnBackProcFinished(const TelEventInfo &event);
	void OnSetApnProcFinished(const TelEventInfo &event);
	void OnCheckEnvProcFinished(const TelEventInfo &event);
	void OnPreConnectionProcFinished(const TelEventInfo &event);
	void OnPrepareProcFinished(const TelEventInfo &event);

	TelRegGuiAction *m_action;
	TelRegGuiStateMachineContext m_fsm;
	paf::Plugin *m_plugin;
	bool m_stopped;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_MEDIATOR_H */
