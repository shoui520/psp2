/*
 * tel_reg_web_gui.h: TelRegWebGui, the page that shows the operator's registration site in a
 * web view: its reload-or-stop, back, forward, close and exit buttons, the loading progress
 * over the page's tries, and the analog sticks moving the cursor and the page.
 */
#ifndef TEL_REG_WEB_GUI_H
#define TEL_REG_WEB_GUI_H

#include <stdint.h>
#include <std/string>
#include <timer/timer.h>
#include <widget/w_progress_bar.h>
#include <webview/web_view.h>
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace paf {
namespace ui {
class Button;
class Plane;
}
}

namespace telephony {
namespace reg {
namespace gui {

class TelRegWebGui : public TelRegGuiEventPage<TelRegWebGui>,
		     public telephony::gui::common::TelObservableImpl<TelRegGuiPage>,
		     public paf::ui::WebViewPageListener {
public:
	/* the loading progress bar: moved by the page's progress, each try of the page's
	   networks weighing less than the one before (Sony's m_loadingInfo; the other names
	   ours) */
	struct LoadingInfo {
		LoadingInfo()
			: progress(NULL), count(0), tryCount(0), lastTry(0), value(0.0f),
			  started(false), current(0.0f), previous(0.0f), mode(0)
		{
		}

		void Initialize(paf::ui::ProgressBar *bar, uint32_t count, int32_t mode);
		/* the bar's timer stopped */
		void Stop();
		/* the bar shown and moving on its timer */
		void Start();
		/* the bar filled and hidden */
		void Finish();
		/* the page's progress (0..100) of the current try */
		void SetProgress(float value);
		/* the current try given up: the next one */
		void NextTry();

		/* back to the first try, the bar empty (full in mode 1) */
		void Reset()
		{
			started = false;
			tryCount = 1;
			lastTry = 0;
			current = 0.0f;
			previous = 0.0f;
			value = mode == 1 ? 100.0f : 5.0f;
		}

		/* how much the current try weighs */
		float GetWeight()
		{
			if (lastTry != tryCount) {
				float sum = 0.0f;

				lastTry = tryCount;
				for (uint32_t i = count; i != 0; i--)
					sum += i;
				float share = count + (count - tryCount) * count;

				weight = sum != 0.0f ? share / sum : 1.0f;
			}
			return weight;
		}

		/* the bar's timer: a step on until the bar is nearly full */
		static void OnTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			void *userdata)
		{
			LoadingInfo *info = static_cast<LoadingInfo *>(userdata);

			if (info == NULL)
				return;
			if (info->current >= 99.0f)
				info->progress->KillIntervalEvent(0);
			else
				info->SetProgress(info->current + 1.0f);
		}

		paf::ui::ProgressBar *progress;
		/* the networks tried, and the try under way */
		uint32_t count;
		uint32_t tryCount;
		/* the try the weight was worked out for */
		uint32_t lastTry;
		/* the bar's value */
		float value;
		/* the bar moves on its timer */
		bool started;
		/* the page's progress, and how much of it the bar has taken */
		float current;
		float previous;
		/* 1: the bar starts full and is never hidden */
		int32_t mode;

		static float weight;
	};

	TelRegWebGui();
	virtual ~TelRegWebGui();

	virtual paf::IDParam GetPageId() const;
	/* the buttons' handlers added */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the close button and the scene's activate event: loading stopped, the observers told
	   the page was canceled */
	virtual void OnActivateEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual int32_t RunJob(uint32_t jobId);
	virtual void OnJobFinished(int32_t result, uint32_t jobId);
	/* the left stick moves the page, the right one the cursor; L3 toggles the cursor */
	virtual void OnAnalogInput(const paf::inputdevice::Data *data);
	virtual const EventHandler *GetEventTable();
	virtual TelRegWebGui *GetEventTarget();
	virtual void Open(void *param);
	virtual void Close();
	/* the URL to open */
	virtual void Update(void *param);
	/* the reload-or-stop button (Sony's name) */
	virtual void OnReloadOrStop(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnForward(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the exit button: the message shown, loading stopped, the observers told to exit */
	virtual void OnExit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the page's buttons taken from the user while the cursor is on, given back after */
	virtual void SetButtonsEnabled(bool enabled);
	virtual paf::ui::Widget *FindWidget(uint32_t id, int32_t flags);
	virtual void OnPageReset(paf::ui::WebView *view);
	virtual void OnLoadFinished(paf::ui::WebView *view, int state);
	virtual void OnLoadFailed(paf::ui::WebView *view, int error, const paf::common::String &url);
	virtual void OnLoadCommitted(paf::ui::WebView *view);
	virtual void OnPageLayout(paf::ui::WebView *view);
	virtual void OnLoadProgress(paf::ui::WebView *view, int progress);
	virtual void OnTitleChanged(paf::ui::WebView *view, const paf::common::String &title);
	virtual void OnUrlChanged(paf::ui::WebView *view, const paf::Url &url);
	virtual void OnEvent8(paf::ui::WebView *view, int arg);
	/* a new window asked for: the URL opened in the view instead */
	virtual void OnCreateWindow(paf::ui::WebView *view, const paf::Url &url, int width,
		int height, paf::ui::WebView **window, bool *handled)
	{
		view->LoadUrl(url);
	}
	virtual void OpenUrl(paf::ui::WebView *view, const paf::Url &url)
	{
		view->LoadUrl(url);
	}
	virtual void LoadUrl(paf::ui::WebView *view, const paf::Url &url);
	/* the view asks to be closed: hidden, and the exit button pressed */
	virtual void OnCloseWindow(paf::ui::WebView *view);
	/* the page's URL opened, the job's work */
	virtual int32_t OpenPageUrl(uint32_t jobId);
	/* the first page loaded: the title bar's progress bar taken over as the loading bar */
	virtual void InitLoadingInfo();

	/* the page's state cleared */
	void ClearState();
	/* the page's widgets found and the web view set up, on the main thread */
	int32_t OpenWebView(void *arg);
	/* the web view set up: JavaScript, the listener, the cursor, and started (Sony's name) */
	void OnWebviewInit(paf::ui::WebViewPageListener *listener);
	/* the load's state is a failure */
	bool IsLoadFailed(int state);

	static int32_t OpenWebViewCallback(void *arg)
	{
		TelRegWebGui *gui = static_cast<TelRegWebGui *>(arg);

		if (gui == NULL)
			return 0;
		return gui->OpenWebView(arg);
	}

	/* the operator profiles of the SIM's billing plan: how many networks the page tries */
	static uint32_t GetOperatorProfileCount();

protected:
	/* the page's URL */
	paf::string m_url;
	/* the browser is up, and a load is under way */
	bool m_browserReady;
	bool m_loading;
	/* the load's error */
	int32_t m_error;
	paf::ui::WebView *m_webview;
	/* the reload-or-stop button */
	paf::ui::Button *m_button;
	paf::ui::Button *m_closeButton;
	paf::ui::Plane *m_webBase;
	paf::ui::Plane *m_progressBase;
	/* what the page was opened with */
	bool m_param;
	/* the first load finished */
	bool m_loaded;
	/* keeps the network up while the page is open */
	telephony::TelObserver *m_keepAlive;
	LoadingInfo m_loadingInfo;
	/* when the left stick started moving the page, and when it started moving it fast */
	uint64_t m_scrollStart;
	uint64_t m_scrollFast;
	/* the right and the left stick's ticks since they started moving */
	int32_t m_cursorTicks;
	int32_t m_scrollTicks;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_WEB_GUI_H */
