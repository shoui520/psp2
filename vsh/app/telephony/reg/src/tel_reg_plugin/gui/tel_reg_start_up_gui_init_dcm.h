/*
 * tel_reg_start_up_gui_init_dcm.h: TelRegStartUpGuiInitDcm, the initial setup's first page on
 * a Japanese 3G model (docomo): two choices under a title and above a note, with next and back
 * buttons; next accepts with the first choice picked and cancels with the second.
 */
#ifndef TEL_REG_START_UP_GUI_INIT_DCM_H
#define TEL_REG_START_UP_GUI_INIT_DCM_H

#include <stdint.h>
#include <std/map>
#include <thread/thread.h>
#include <widget/w_text.h>
#include "tel_event_cond.h"
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegStartUpGuiInitDcm : public TelRegGuiEventPage<TelRegStartUpGuiInitDcm>,
				public telephony::gui::common::TelObservableImpl<TelRegGuiPage> {
public:
	TelRegStartUpGuiInitDcm();
	virtual ~TelRegStartUpGuiInitDcm();

	virtual paf::IDParam GetPageId() const;
	/* the title, the two choices, the note and the buttons set up, the choice picked checked */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual const EventHandler *GetEventTable();
	virtual TelRegStartUpGuiInitDcm *GetEventTarget();
	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);

	/* a choice's button: that choice checked, the other unchecked */
	virtual void OnAcceptChoice(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnCancelChoice(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the next button: the setup accepted or canceled by the choice picked */
	virtual void OnNext(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the back button: the page leaves the way back */
	virtual void OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* a choice's text is laid out: the texts made as wide as the widest */
	virtual void OnTextReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);

	/* the page is in: the open goes on */
	static void OnPageInFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegStartUpGuiInitDcm *gui = static_cast<TelRegStartUpGuiInitDcm *>(userContext);

		if (gui != NULL)
			gui->OnPageIn(timer, listener, tickContext, userContext, extraContext);
	}

	/* the page slid out: the close goes on */
	static void OnSlideOutFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegStartUpGuiInitDcm *gui = static_cast<TelRegStartUpGuiInitDcm *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

private:
	/* the buttons enabled, the open let go on */
	void OnPageIn(paf::Timer *timer, paf::ui::AnimListener *listener, void *tickContext,
		void *userContext, void *extraContext);

	/* the choice picked: the first (accept) or the second (cancel) */
	int32_t m_choice;
	/* the widest text laid out, at most the page's width */
	float m_textWidth;
	/* the choices' texts, and whether each was made the width */
	paf::map<paf::ui::Text *, bool> m_textWidthSet;
	/* the way the page slides out: forward, or back */
	int32_t m_way;
	/* what the open and the close wait on for the page's slide */
	paf::thread::Mutex m_mutex;
	telephony::gui::common::TelEventCond m_cond;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_START_UP_GUI_INIT_DCM_H */
