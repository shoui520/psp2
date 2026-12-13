/*
 * tel_reg_gui_action_init_base.h: TelRegGuiActionInitBase, what the GUI actions of the
 * initial setup share. It shows no dialogs: an error ends SceTelReg with an exit code
 * for the initial setup to go on with.
 */
#ifndef TEL_REG_GUI_ACTION_INIT_BASE_H
#define TEL_REG_GUI_ACTION_INIT_BASE_H

#include "tel_reg_gui_action.h"

namespace telephony {
namespace reg {
namespace gui {

/* what the initial setup's actions notify the plugin of: the step failed, the user went
   back, or the step is ready (its page shows); the registration site's page tells it the
   site loaded and that the page is closing */
enum TelRegInitNotification {
	TEL_REG_INIT_NOTIFY_FAILED = 2,
	TEL_REG_INIT_NOTIFY_BACK = 3,
	TEL_REG_INIT_NOTIFY_READY = 4,
	TEL_REG_INIT_NOTIFY_WEB_LOADED = 5,
	TEL_REG_INIT_NOTIFY_WEB_CLOSING = 6
};

class TelRegGuiActionInitBase : public TelObservableImpl<TelRegGuiAction>,
				public TelMainThreadDispatcher {
public:
	TelRegGuiActionInitBase(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionInitBase();

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual TelephonyResult Interrupt();
	virtual TelephonyResult Abort()
	{
		return Interrupt();
	}
	virtual void AbortAndNotify();
	virtual bool IsInitialSetup()
	{
		return true;
	}
	virtual void OpenStartUpGui();
	virtual void CloseStartUpGui();
	virtual void UpdateStartUpGui();
	virtual void OpenWebGui();
	virtual void CloseWebGui();
	virtual bool IsProcessing()
	{
		return m_processing;
	}

protected:
	/* waits for the general logic to start up behind the busy message page: its
	   condition error when it has one */
	virtual TelephonyResult WaitForGeneralLogic();
	/* checks the general logic, flight mode, WWAN, the SIM, its PIN and control key, and
	   the operator profiles */
	virtual TelephonyResult CheckEnvironment();
	/* turns the debug force flag on and drops the inet connection */
	virtual TelephonyResult PrepareConnection();
	/* asks what to do on the no-SIM page when the SIM is missing or cannot start */
	virtual TelephonyResult CheckSimCondition();
	/* sets the APN for now and restarts the WWAN with it */
	virtual TelephonyResult SetApnInfo(const TelOperatorApnInfo &apnInfo);
	/* turns the WWAN off and on again */
	virtual TelephonyResult RestartWwan();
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
	/* puts the saved APN back and restarts the WWAN with it */
	virtual TelephonyResult RestoreApnInfo();
	/* ends SceTelReg with the dialog's error */
	virtual TelephonyResult ShowMessageDialog(CommonGuiMessageDialogParam *param);
	/* ends SceTelReg unless the step was canceled */
	virtual TelephonyResult ShowErrorDialog(int errorCode);
	virtual TelephonyResult ShowErrorDialog(const TelephonyResult &result)
	{
		return ShowErrorDialog(result.GetErrorCode());
	}
	/* opens a page and waits for one of the events, then closes it */
	virtual TelephonyResult OpenGuiAndWait(uint32_t guiId, void *param, TelEventList *events);
	/* the initial setup opens no message dialogs */
	virtual TelephonyResult OpenMessageDialog(CommonGuiMessageDialogParam *param)
	{
		return TelephonyResult();
	}

	virtual void OnNotify(const TelEventInfo &event);
	virtual void OnMainThreadEvent(const TelEventInfo *event);

	/* asks the main thread, once, to end SceTelReg with the exit code */
	void NotifyExit(paf::Plugin *plugin, int exitCode);

	paf::thread::Mutex m_mutex;
	TelEventCond m_eventCond;
	bool m_aborted;
	bool m_processing;
	TelRegGuiManager *m_guiManager;
	TelCommonLogicMediator m_mediator;
	paf::Plugin *m_plugin;

private:
	/* the main thread was asked to end SceTelReg */
	static bool s_exitNotified;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_INIT_BASE_H */
