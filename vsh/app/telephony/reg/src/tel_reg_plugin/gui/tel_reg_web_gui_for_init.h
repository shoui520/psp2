/*
 * tel_reg_web_gui_for_init.h: TelRegWebGuiForInit, the registration site's page inside the
 * initial setup: it slides in and out like the setup's other pages, and its open and close
 * wait for the slide to finish.
 */
#ifndef TEL_REG_WEB_GUI_FOR_INIT_H
#define TEL_REG_WEB_GUI_FOR_INIT_H

#include <stdint.h>
#include <thread/thread.h>
#include "tel_event_cond.h"
#include "tel_reg_web_gui.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegWebGuiForInit : public TelRegWebGui {
public:
	TelRegWebGuiForInit();
	virtual ~TelRegWebGuiForInit();

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the page canceled: it slides out the way back */
	virtual void OnActivateEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void Open(void *param);
	virtual void Close();
	/* the page left forward */
	virtual void OnExit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the base page's buttons asked for by their ids in the setup's template */
	virtual paf::ui::Widget *FindWidget(uint32_t id, int32_t flags);
	virtual void OnLoadFinished(paf::ui::WebView *view, int state);
	virtual int32_t OpenPageUrl(uint32_t jobId);
	virtual void InitLoadingInfo();

	/* the page's widgets found, the web view set up, and the page slid in, on the main
	   thread */
	int32_t OpenWebView(void *arg);

	static int32_t OpenWebViewCallback(void *arg)
	{
		TelRegWebGuiForInit *gui = static_cast<TelRegWebGuiForInit *>(arg);

		if (gui == NULL)
			return 0;
		return gui->OpenWebView(arg);
	}

	/* the page slid in: the open goes on */
	static void OnPageInFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegWebGuiForInit *gui = static_cast<TelRegWebGuiForInit *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

	/* the page slid out: the close goes on */
	static void OnSlideOutFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegWebGuiForInit *gui = static_cast<TelRegWebGuiForInit *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

private:
	/* what the open and the close wait on for the page's slide */
	paf::thread::Mutex m_mutex;
	telephony::gui::common::TelEventCond m_cond;
	/* the way the page slides out: forward, or back when canceled */
	int32_t m_way;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_WEB_GUI_FOR_INIT_H */
