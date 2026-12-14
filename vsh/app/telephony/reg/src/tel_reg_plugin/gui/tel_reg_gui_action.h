/*
 * tel_reg_gui_action.h: TelRegGuiActionBase, what every GUI action of SceTelReg shares.
 * It observes the shell service and the common logic, waits on its event condition for
 * the pages' and dialogs' answers, and shows the errors; the GUI types derive from it.
 */
#ifndef TEL_REG_GUI_ACTION_H
#define TEL_REG_GUI_ACTION_H

#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_reg_gui.h"
#include "tel_observable_impl.h"
#include "tel_event_cond.h"
#include "tel_main_thread_dispatcher.h"
#include "tel_common_logic_mediator.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelObservableImpl;
using telephony::gui::common::TelMainThreadDispatcher;
using telephony::gui::common::TelEventCond;
using telephony::gui::common::TelCommonLogicMediator;

/* what the start-up page opens and updates with */
struct TelRegStartUpGuiParam {
};

/* what the web page opens with: whether the debug settings name a COM port, and the page */
struct TelRegWebGuiParam {
	TelRegWebGuiParam() : m_useDebugSettings(false)
	{
	}

	bool m_useDebugSettings;
	paf::string m_url;
};

/* what the message page opens with: the message, its button's label (none: no button), and
   whether it shows the busy indicator */
struct TelRegMessageGuiParam {
	TelRegMessageGuiParam()
	{
	}

	uint32_t m_messageId;
	int m_buttonLabelId;
	bool m_busy;
};

/* what the initial setup's message page opens with: the message page's fields, and how
   the page comes in and goes out */
struct TelRegMessageGuiForInitParam {
	uint32_t m_messageId;
	int m_buttonLabelId;
	bool m_busy;
	int m_inTransition;
	int m_outTransition;
};

/* what the no-SIM page opens with */
struct TelRegNoSimErrorGuiParam {
};

/* what the 3G start page opens with */
struct TelReg3gStartGuiParam {
};

class TelRegGuiActionBase : public TelObservableImpl<TelRegGuiAction>,
			    public TelMainThreadDispatcher {
public:
	TelRegGuiActionBase(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionBase();

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual TelephonyResult Interrupt();
	virtual TelephonyResult Abort();
	virtual void AbortAndNotify();
	virtual bool IsInitialSetup()
	{
		return false;
	}
	virtual void OpenStartUpGui();
	virtual void CloseStartUpGui();
	virtual void UpdateStartUpGui();
	virtual void OpenWebGui();
	virtual void CloseWebGui();
	virtual void BackProc()
	{
	}
	virtual bool IsProcessing()
	{
		return m_processing;
	}

protected:
	/* sets the APN for now and drops the connection that used the old one */
	virtual TelephonyResult SetApnInfo(const TelOperatorApnInfo &apnInfo);
	/* checks the SIM, WWAN, flight mode and the network before a connection */
	virtual TelephonyResult CheckEnvironment();
	/* asks to end an inet connection the user has, and turns the debug force flag off */
	virtual TelephonyResult PrepareConnection();
	/* puts the saved APN back and drops the connection that used the other one */
	virtual TelephonyResult RestoreApnInfo();
	/* asks for the PIN or PUK when the SIM wants one */
	virtual TelephonyResult AuthenticatePin();
	/* drops the inet connection, through the PDP context when the operator wants that */
	virtual TelephonyResult DisconnectNetwork();
	/* the operator profiles of the SIM's billing plan */
	virtual TelephonyResult GetOperatorProfiles(TelObjectList<TelOperatorProfile> *profiles);
	/* connects with each operator profile in turn, through its APN or its web page */
	virtual TelephonyResult ConnectByOperatorProfiles();
	/* the operator's web page: the registry's operator site in place of the profile's */
	virtual TelephonyResult GetOperatorSiteUrl(paf::string *url);
	/* shows a text in a dialog of the layout and waits for its button: canceled is
	   TEL_REG_GUI_ERR_CANCELED */
	virtual TelephonyResult ShowTextDialog(const paf::wstring &message,
		CommonGuiDialogLayout layout);
	/* shows a message dialog of the plugin's and waits for it to close */
	virtual TelephonyResult ShowMessageDialog(CommonGuiMessageDialogParam *param);
	/* shows the error's message; ends SceTelReg after it unless keepRunning */
	virtual TelephonyResult ShowErrorDialog(int errorCode, bool keepRunning);
	virtual TelephonyResult ShowErrorDialog(const TelephonyResult &result, bool keepRunning)
	{
		return ShowErrorDialog(result.GetErrorCode(), keepRunning);
	}
	/* opens a page and waits for one of the events, then closes it */
	virtual TelephonyResult OpenGuiAndWait(uint32_t guiId, void *param, TelEventList *events);
	/* asks the main thread, once, to end SceTelReg */
	virtual void NotifyExit();
	/* opens a message dialog and waits for it to close */
	virtual TelephonyResult OpenMessageDialog(CommonGuiMessageDialogParam *param);
	/* the plugin's message for an error, or the general one */
	virtual paf::wstring GetErrorMessage(int errorCode);

	virtual void OnNotify(const TelEventInfo &event);
	virtual void OnMainThreadEvent(const TelEventInfo *event);

	paf::thread::Mutex m_mutex;
	TelEventCond m_eventCond;
	bool m_aborted;
	bool m_processing;
	bool m_exitNotified;
	TelRegGuiManager *m_guiManager;
	TelCommonLogicMediator m_mediator;
	paf::Plugin *m_plugin;
	/* only the JP action sets and reads it: the SIM's billing plan is the registered one (1) */
	bool m_billingPlanRegistered;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_H */
