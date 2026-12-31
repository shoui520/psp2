#pragma once

#include <stdint.h>
#include <graphics/surface/surface.h>
#include <std/string>
#include <widget/w_busyindicator.h>
#include <widget/w_rich_text.h>
#include "signup_http.h"
#include "signup_internal.h"
#include "signup_ui_base.h"

class SignupRichTextController {
public:
	SignupRichTextController();
	virtual ~SignupRichTextController();

	void Bind(paf::ui::RichText *richText, Callback1<int32_t> *onStatus,
		  paf::ui::BusyIndicator *busy, paf::ui::Widget *reloadButton);
	void Setup(paf::ui::Widget *parent, Callback1<int32_t> *onStatus);
	void LoadUrl(const char *url);
	void CancelAndNotify();
	void StopBusy();
	void OnHttpDone(SignupHttpRequestJob *job, int32_t result, void *userData);
	void OnReqImageSize(paf::ui::EventListener *listener, int32_t type,
			    paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnScrollInItem(paf::ui::EventListener *listener, int32_t type,
			    paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnImageSizeLoaded(const char *url, int32_t result,
			       const paf::intrusive_ptr<paf::graph::Surface> &surf, int32_t imgIndex);
	void OnImageTexLoaded(const char *url, int32_t result,
			      const paf::intrusive_ptr<paf::graph::Surface> &surf, int32_t itemIndex);
	void OnLayoutFinished(paf::ui::EventListener *listener, int32_t type,
			      paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnReloadPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	SignupHttpClient m_httpClient;
	paf::ui::RichText *m_richText;
	paf::ui::BusyIndicator *m_busy;
	paf::ui::Widget *m_reloadButton;
	SignupScrollListEdgeHelper m_edgeHelper;
	Callback1<int32_t> *m_onStatus;
	paf::string m_url;
	int32_t m_lastHttpStatus;
	bool m_active;
	SignupPowerTickGuard m_powerTick;
};
