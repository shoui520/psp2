/*
 * tel_reg_3g_start_gui.h: TelReg3gStartGui, the initial setup's first page when the SIM brings
 * no operator profiles: next or back.
 */
#ifndef TEL_REG_3G_START_GUI_H
#define TEL_REG_3G_START_GUI_H

#include <stdint.h>
#include <thread/thread.h>
#include "tel_event_cond.h"
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelReg3gStartGui : public TelRegGuiEventPage<TelReg3gStartGui>,
			    public telephony::gui::common::TelObservableImpl<TelRegGuiPage> {
public:
	TelReg3gStartGui();
	virtual ~TelReg3gStartGui();

	virtual paf::IDParam GetPageId() const;
	/* the buttons' handlers added; going back waits for the page to be in */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual const EventHandler *GetEventTable();
	virtual TelReg3gStartGui *GetEventTarget();
	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);

	/* the back button: the page leaves the way back */
	void OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event, void *userdata);
	/* the next button: the page leaves forward */
	void OnNext(int32_t type, paf::ui::Handler *self, paf::ui::Event *event, void *userdata);
	/* the page is in: its buttons given to the user, the open goes on */
	void OnPageIn(paf::Timer *timer, paf::ui::AnimListener *listener, void *tickContext,
		void *userContext, void *extraContext);

	static void OnPageInFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelReg3gStartGui *gui = static_cast<TelReg3gStartGui *>(userContext);

		if (gui != NULL)
			gui->OnPageIn(timer, listener, tickContext, userContext, extraContext);
	}

	/* the page slid out: the close goes on */
	static void OnSlideOutFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelReg3gStartGui *gui = static_cast<TelReg3gStartGui *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

private:
	/* what the open and the close wait on for the page's slide */
	paf::thread::Mutex m_mutex;
	telephony::gui::common::TelEventCond m_cond;
	/* the way the page slides out: forward, or back */
	int32_t m_way;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_3G_START_GUI_H */
