/*
 * signup_rich_text.cpp: RichTextController and RichTextScrollBarController
 * (0x81026918..0x81027790).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/w_scroll_bar.h>
#include "signup_env.h"
#include "signup_rich_text.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::ui;

#define RCO_TEMPLATE_RICH_TEXT		0x910D076AU
#define RCO_RICH_TEXT_RT		0x1DB9674BU
#define RCO_RICH_TEXT_SCROLLBAR		0x89116EF6U
#define RCO_RICH_TEXT_BUSY		0xDCF8BB0CU
#define RCO_RICH_TEXT_RELOAD		0x90FBE026U
#define RCO_NAVI_BASE_BG		0xCCA8F3EEU
#define RCO_STYLE_EDGE_PLAIN		0x976AC506U
#define RCO_STYLE_EDGE_NAVI		0xB4E545E1U
#define RCO_TEX_BROKEN			0x5F99494FU

#define SIGNUP_ERR_RICH_TEXT_SET	static_cast<int32_t>(0x80AF0022U)

extern Widget *SignupBackgroundGetWidget();

/* ---- RichTextScrollBarController (vtable 0x81082ad0, 0x810276ba) ---- */

class RichTextScrollBarController : public ScrollViewScrollBarController {
public:
	RichTextScrollBarController() {}
	virtual ~RichTextScrollBarController() {}

	virtual void UpdateLayout(const ScrollViewBarLayout &layout)
	{
		ScrollBar *bar = layout.m_vertical_bar;
		if (bar == NULL)
			return;

		math::v4 pos(0.0f, layout.m_view_size.extract_y() * 0.5f, 0.0f, 0.0f);
		pos.set_y(pos.extract_y() + 12.0f);
		bar->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

		math::v4 size = *bar->GetSize(0);
		size.set_y(layout.m_view_size.extract_y() - 76.0f);
		bar->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
};

/* ---- RichTextController (0x81026918..0x810276ba) ---- */

SignupRichTextController::SignupRichTextController()
	: m_httpClient(SignupGetJobQueue()),
	  m_richText(NULL),
	  m_busy(NULL),
	  m_reloadButton(NULL),
	  m_edgeHelper(),
	  m_onStatus(NULL),
	  m_url(),
	  m_lastHttpStatus(0),
	  m_active(true),
	  m_powerTick()
{
	m_httpClient.m_maxHttpConns = 1;
}

SignupRichTextController::~SignupRichTextController()
{
	if (m_onStatus != NULL)
		delete m_onStatus;
}

void SignupRichTextController::Bind(RichText *richText, Callback1<int32_t> *onStatus,
			      BusyIndicator *busy, Widget *reloadButton)
{
	m_onStatus = onStatus;
	m_richText = richText;
	m_busy = busy;
	m_reloadButton = reloadButton;
	richText->m_no_image_size = true;

	richText->AddEventListener(
		RichText::CB_RICH_TEXT_REQ_IMG_SIZE,
		new MemberEventListener<SignupRichTextController>(
			this, &SignupRichTextController::OnReqImageSize, NULL),
		false);
	richText->AddEventListener(
		RichText::CB_RICH_TEXT_SCROLL_IN,
		new MemberEventListener<SignupRichTextController>(
			this, &SignupRichTextController::OnScrollInItem, NULL),
		false);
	richText->AddEventListener(
		RichText::CB_RICH_TEXT_FINISH_LAYOUT,
		new MemberEventListener<SignupRichTextController>(
			this, &SignupRichTextController::OnLayoutFinished, NULL),
		false);

	if (m_reloadButton != NULL) {
		m_reloadButton->AddEventListener(
			0x10000008,
			new MemberEventListener<SignupRichTextController>(
				this, &SignupRichTextController::OnReloadPressed, NULL),
			false);
		m_reloadButton->Hide(0xff, NULL, NULL, 0.0f);
	}
}

void SignupRichTextController::Setup(Widget *parent, Callback1<int32_t> *onStatus)
{
	m_onStatus = onStatus;

	Plugin::TemplateOpenParam openParam;
	if (SignupTemplateOpen(parent, IDParam("", RCO_TEMPLATE_RICH_TEXT), openParam) < 0)
		return;

	RichText *rt = static_cast<RichText *>(
		parent->FindChild(IDParam("", RCO_RICH_TEXT_RT), 0));
	Widget *scrollBar = parent->FindChild(IDParam("", RCO_RICH_TEXT_SCROLLBAR), 0);
	BusyIndicator *busy = static_cast<BusyIndicator *>(
		parent->FindChild(IDParam("", RCO_RICH_TEXT_BUSY), 0));
	Widget *reloadBtn = parent->FindChild(IDParam("", RCO_RICH_TEXT_RELOAD), 0);

	rt->SetSize(*parent->GetSize(0), NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	Widget *naviBg = parent->m_parent->FindChild(IDParam("", RCO_NAVI_BASE_BG), 0);
	if (naviBg != NULL) {
		float naviH = naviBg->GetSize(0)->extract_y();
		rt->m_margin_x = 12.0f;
		rt->m_margin_y = naviH + 12.0f;

		Widget *edgeTarget = SignupBackgroundGetWidget();
		math::v4 edgePos(0.0f, naviH * 0.5f, 0.0f, 0.0f);
		math::v4 edgeSize = *parent->GetSize(0) - math::v4(0.0f, naviH, 0.0f, 0.0f);
		m_edgeHelper.Attach(parent, edgeTarget, IDParam("", RCO_STYLE_EDGE_NAVI),
				    edgePos, edgeSize);

		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 busyPos = busy->GetPos(0, NULL, zero) + edgePos;
		busy->SetPos(busyPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		math::v4 reloadPos = reloadBtn->GetPos(0, NULL, zero) + edgePos;
		reloadBtn->SetPos(reloadPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	} else {
		rt->m_margin_x = 12.0f;
		rt->m_margin_y = 12.0f;

		Widget *edgeTarget = SignupBackgroundGetWidget();
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		m_edgeHelper.Attach(parent, edgeTarget, IDParam("", RCO_STYLE_EDGE_PLAIN),
				    zero, zero);
	}

	scrollBar->SetParent(parent, NULL, 0);
	rt->SetScrollBarController(new RichTextScrollBarController());
	rt->SetHorizontalScrollBar(NULL);
	Bind(rt, onStatus, busy, reloadBtn);
}

void SignupRichTextController::LoadUrl(const char *url)
{
	if (m_richText == NULL)
		return;

	if (m_httpClient.HasActiveJobs())
		m_httpClient.CancelAll();
	SignupImageClearAll();
	m_richText->Clear();

	if (m_reloadButton != NULL)
		m_reloadButton->Hide(0xff, NULL, NULL, 0.0f);

	if (m_busy != NULL) {
		m_busy->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		m_busy->Start();
		m_powerTick.Enable();
	}

	if (url != NULL)
		m_url = url;
	m_lastHttpStatus = 0;

	m_httpClient.Enqueue(
		m_url.c_str(), 0,
		new MemberCallback2<SignupRichTextController, SignupHttpRequestJob *, int32_t>(
			this, &SignupRichTextController::OnHttpDone));
}

void SignupRichTextController::CancelAndNotify()
{
	m_active = false;
	if (m_httpClient.HasActiveJobs()) {
		m_httpClient.CancelAll();
		return;
	}
	SignupImageClearAll();
	if (m_onStatus != NULL)
		m_onStatus->Invoke(1);
}

void SignupRichTextController::StopBusy()
{
	if (m_busy == NULL)
		return;

	Timer *timer = new Timer(150.0f, 0, 0, -1, NULL);
	m_busy->SetMetaAlpha(0.3f, timer, 0x10003, 0, 0.0f, NULL, NULL);
	m_busy->Stop();
	m_powerTick.Disable();
}

void SignupRichTextController::OnHttpDone(SignupHttpRequestJob *job, int32_t result, void *userData)
{
	(void)userData;
	if (!m_active) {
		if (!m_httpClient.HasActiveJobs() && m_onStatus != NULL)
			m_onStatus->Invoke(1);
		return;
	}
	if (result == -1)
		return;

	if (result < 0) {
		StopBusy();
		m_lastHttpStatus = job->m_statusCode;
		if (m_reloadButton != NULL)
			m_reloadButton->Show(0xff, NULL, NULL, 0.0f);
		if (m_onStatus != NULL)
			m_onStatus->Invoke(result);
		return;
	}

	SharedPtr<HeapAllocBuffer> buf = job->m_buffer;
	const char *html = static_cast<const char *>(buf->GetAddr());
	int32_t setRet = m_richText->SetCText(html, sce_paf_strlen(html));
	if (setRet < 0 && m_onStatus != NULL)
		m_onStatus->Invoke(SIGNUP_ERR_RICH_TEXT_SET);
}

void SignupRichTextController::OnReqImageSize(EventListener *listener, int32_t type,
					Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)userData;
	RichText *rt = static_cast<RichText *>(self);
	int32_t imgIdx = e->m_data[0];

	string imgUrl;
	rt->GetImageUrl(imgIdx, imgUrl);

	math::v4 htmlSize;
	rt->GetHtmlImageSize(imgIdx, htmlSize);

	SignupImageExtentRequest extent = { 0, 0 };
	SignupImageLoadCallback *cb = NULL;
	int32_t w = static_cast<int32_t>(htmlSize.extract_x());
	int32_t h = static_cast<int32_t>(htmlSize.extract_y());
	if (w > 0 && h > 0) {
		rt->SetImageSize(imgIdx, htmlSize);
		extent.width = w;
		extent.height = h;
	} else {
		cb = new MemberCallback3<SignupRichTextController, const char *, int32_t,
					 intrusive_ptr<Surface>, int32_t>(
			this, &SignupRichTextController::OnImageSizeLoaded, imgIdx);
	}
	SignupImageRequest(imgUrl.c_str(), cb, &extent);
}

void SignupRichTextController::OnScrollInItem(EventListener *listener, int32_t type,
					Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)userData;
	RichText *rt = static_cast<RichText *>(self);
	int32_t itemIdx = e->m_data[0];

	if (rt->GetItemType(itemIdx) == RichText::ITEM_TYPE_IMAGE) {
		string itemUrl;
		rt->GetItemUrl(itemIdx, itemUrl);
		SignupImageLoadCallback *cb = new MemberCallback3<
			SignupRichTextController, const char *, int32_t,
			intrusive_ptr<Surface>, int32_t>(
			this, &SignupRichTextController::OnImageTexLoaded, itemIdx);
		SignupImageExtentRequest extent = { 0, 0 };
		SignupImageRequest(itemUrl.c_str(), cb, &extent);
	}
}

void SignupRichTextController::OnImageSizeLoaded(const char *url, int32_t result,
					   intrusive_ptr<Surface> surf, int32_t imgIndex)
{
	(void)url;
	if (result >= 0 && surf.get() != NULL) {
		math::v4 sz(static_cast<float>(surf->GetWidth()),
			    static_cast<float>(surf->GetHeight()), 0.0f, 0.0f);
		m_richText->SetImageSize(imgIndex, sz);
	} else {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		m_richText->SetImageSize(imgIndex, zero);
	}
}

void SignupRichTextController::OnImageTexLoaded(const char *url, int32_t result,
					  intrusive_ptr<Surface> surf, int32_t itemIndex)
{
	(void)url;
	if (result >= 0) {
		m_richText->SetTexture(surf, itemIndex, 0);
	} else {
		intrusive_ptr<Surface> fallback = SignupGetTexture(IDParam("", RCO_TEX_BROKEN));
		m_richText->SetTexture(fallback, itemIndex, 0);
	}
}

void SignupRichTextController::OnLayoutFinished(EventListener *listener, int32_t type,
					  Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	StopBusy();
	if (m_onStatus != NULL)
		m_onStatus->Invoke(0);
}

void SignupRichTextController::OnReloadPressed(EventListener *listener, int32_t type,
					 Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (!m_url.empty())
		LoadUrl(NULL);
}
