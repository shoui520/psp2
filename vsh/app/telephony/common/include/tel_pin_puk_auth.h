/*
 * tel_pin_puk_auth.h: TelPinPukAuth, the PIN and PUK entry the SIM can ask for before a
 * connection. One authentication runs at a time; its visualizer shows the entry dialogs.
 */
#ifndef TEL_PIN_PUK_AUTH_H
#define TEL_PIN_PUK_AUTH_H

#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_event_cond.h"

namespace paf {
class Plugin;
}

namespace telephony {
namespace gui {
namespace common {

/* what an authentication ends with besides the telephony service's errors */
enum TelPinPukAuthError {
	/* the SIM's PIN state is not one the authentication knows */
	TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE = (int)0x80102A01,
	/* the user left the PUK or the new PIN's entry */
	TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED = (int)0x80102A06,
	/* the user left the PIN's entry */
	TEL_PIN_PUK_AUTH_ERR_PIN_CANCELED = (int)0x80102A07,
	/* the PUK is blocked too: only the operator can unlock the SIM */
	TEL_PIN_PUK_AUTH_ERR_PUK_BLOCKED = (int)0x80102A08
};

/* the event a visualizer's dialog sends as it closes: its value and button */
const int TEL_PIN_PUK_AUTH_EVENT_DIALOG_CLOSED = 0x21018;

/*
 * What shows the dialogs of an authentication. Each call shows its dialog and waits until it
 * closes: 0, -1 when the user canceled it, or the dialog's error.
 */
class TelPinPukAuthVis {
public:
	explicit TelPinPukAuthVis(paf::Plugin *plugin);
	virtual ~TelPinPukAuthVis();

	/* the PIN, with the tries left */
	virtual int InputPin(int remain, paf::string *pin);
	/* the PUK, with the tries left */
	virtual int InputPuk(int remain, paf::string *puk);
	/* the new PIN after the PUK, and the new PIN again */
	virtual int InputNewPin(paf::string *pin);
	virtual int InputNewPinAgain(paf::string *pin);
	virtual int ShowPinIncorrect();
	/* the PIN is blocked: the PUK unlocks it */
	virtual int ShowPinLockedNeedPuk();
	virtual int ShowPukIncorrect();
	/* the new PIN and its repetition differ */
	virtual int ShowPinMismatch();
	/* the PUK is blocked too */
	virtual int ShowCannotUnlockPin();
	/* the waiting dialog while the SIM is set up: its ID; CloseWait closes it */
	virtual int ShowWait();
	virtual int CloseWait();
	virtual int ShowError(int error);
	/* ends the dialog that waits */
	virtual void Abort();
	/* the page priority of the dialogs */
	virtual int GetDialogPriority();

private:
	friend class TelPinPukAuthDialogHandler;

	/* waits until the dialog's handler is called: the button, or the wait's error */
	int WaitForDialog();
	/* waits for the dialog that opened under the main thread's lock and lets it go: 0, -1
	   when the user canceled it, or the open's error */
	int WaitAndClose(int dialogId, void (*close)(int dialogId));

protected:
	paf::Plugin *m_plugin;
	paf::thread::Mutex m_mutex;
	TelEventCond m_eventCond;
	/* the waiting dialog */
	int m_dialogId;
	/* the plugin's name: its dialogs are only closed while it is loaded */
	paf::string m_pluginName;
};

/* what the visualizer's dialogs call: the button reaches the visualizer as an event */
class TelPinPukAuthDialogHandler : public CommonGuiDialogHandler {
public:
	explicit TelPinPukAuthDialogHandler(TelPinPukAuthVis *visualizer)
		: m_visualizer(visualizer)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		m_visualizer->m_eventCond.OnEvent(
			TelEventInfo(TEL_PIN_PUK_AUTH_EVENT_DIALOG_CLOSED, value, button));
	}

private:
	TelPinPukAuthVis *m_visualizer;
};

class TelPinPukAuth : public TelObserver {
public:
	/* asks for the PIN or PUK the SIM wants, through the visualizer */
	static TelephonyResult Authenticate(const paf::common::SharedPtr<TelPinPukAuthVis> &visualizer);
	/* ends the authentication that runs */
	static void Abort();

	virtual void OnNotify(const TelEventInfo &event)
	{
		m_eventCond.OnEvent(event);
	}

private:
	explicit TelPinPukAuth(paf::common::SharedPtr<TelPinPukAuthVis> visualizer);
	virtual ~TelPinPukAuth();

	TelephonyResult Run();
	/* waits until the general logic has set the SIM up */
	TelephonyResult WaitForGeneralSetup();

	static TelPinPukAuth *s_instance;

	paf::common::SharedPtr<TelPinPukAuthVis> m_visualizer;
	bool m_aborted;
	paf::thread::Mutex m_mutex;
	TelEventCond m_eventCond;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_PIN_PUK_AUTH_H */
