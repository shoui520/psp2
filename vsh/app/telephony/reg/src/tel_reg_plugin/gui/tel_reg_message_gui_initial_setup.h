/*
 * tel_reg_message_gui_initial_setup.h: TelRegMessageGuiInitialSetup, the message page inside
 * the initial setup: it slides in and out like the setup's other pages, its open and close
 * waiting for the slide, and its button and message fade in.
 */
#ifndef TEL_REG_MESSAGE_GUI_INITIAL_SETUP_H
#define TEL_REG_MESSAGE_GUI_INITIAL_SETUP_H

#include <stdint.h>
#include <thread/thread.h>
#include "tel_event_cond.h"
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_action.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegMessageGuiInitialSetup
	: public TelRegGuiEventPage<TelRegMessageGuiInitialSetup>,
	  public telephony::gui::common::TelObservableImpl<TelRegGuiPage> {
public:
	TelRegMessageGuiInitialSetup();
	virtual ~TelRegMessageGuiInitialSetup();

	virtual paf::IDParam GetPageId() const;
	/* the message, the button and the busy indicator set up as the page was opened with */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual const EventHandler *GetEventTable();
	virtual TelRegMessageGuiInitialSetup *GetEventTarget();
	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);
	/* the button: the observers told the message was closed */
	virtual void OnButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);

	/* the page slid in: the open goes on */
	static void OnPageInFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegMessageGuiInitialSetup *gui =
			static_cast<TelRegMessageGuiInitialSetup *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

	/* the page slid out: the close goes on */
	static void OnSlideOutFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegMessageGuiInitialSetup *gui =
			static_cast<TelRegMessageGuiInitialSetup *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

private:
	/* what the page was opened with */
	TelRegMessageGuiForInitParam m_param;
	/* what the open and the close wait on for the page's slide */
	paf::thread::Mutex m_mutex;
	telephony::gui::common::TelEventCond m_cond;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_MESSAGE_GUI_INITIAL_SETUP_H */
