/*
 * rich_text_viewer.cpp: async HTML/rich-text document viewer used by the legal notice popup
 * (0x81025e64..0x81026e8c, COMDATs 0x8105a0a8..0x8105a164).
 */
#include "initialsetup_plugin/initialsetup_plugin.h"

#include <std/string.h>
#include <buffer/buffer.h>
#include <graphics/surface/surface.h>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/w_busyindicator.h>
#include <widget/w_plane.h>
#include <widget/w_rich_text.h>
#include <widget/w_scroll_bar.h>

namespace {

#define FIND_TYPED_CHILD(type, parent, idHash) \
	(((parent)->FindChild(paf::IDParam(idHash), 0) != NULL && \
	  (parent)->FindChild(paf::IDParam(idHash), 0)->IsInherit(type::TypeName())) \
		 ? static_cast<type *>((parent)->FindChild(paf::IDParam(idHash), 0)) \
		 : static_cast<type *>(NULL))

class RichTextScrollBarController : public paf::ui::ScrollViewScrollBarController {
public:
	virtual ~RichTextScrollBarController()
	{
	}

	virtual void UpdateLayout(const paf::ui::ScrollViewBarLayout &layout)
	{
		paf::ui::ScrollBar *vbar = layout.m_vertical_bar;
		if (vbar != NULL) {
			paf::math::v4 size(*vbar->GetSize(0));
			size.set_y(layout.m_view_size.extract_y() - 12.0f);
			vbar->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
	}
};

class RichTextViewer : public HttpLoadListener {
public:
	RichTextViewer(paf::ui::Widget *parent, void (*onReady)(void *), void *userdata);
	virtual ~RichTextViewer()
	{
	}
	virtual void OnLoadComplete(paf::common::SharedPtr<paf::HeapAllocBuffer> buffer,
				    void *userdata);

	void OnTextReady();
	void OnItemRequest(int32_t itemIndex);
	void OnImageRequest(int32_t imageIndex);
	void OnImageSizeReady(const char *url, int32_t result,
			      paf::intrusive_ptr<paf::graph::Surface> *surface, void *userdata);
	void OnItemImageReady(const char *url, int32_t result,
			      paf::intrusive_ptr<paf::graph::Surface> *surface, void *userdata);

	static void OnParentDestroyCallback(int32_t eventId, paf::ui::Handler *handler,
					    paf::ui::Event *event, void *userdata);
	static void OnRichTextEventCallback(int32_t eventId, paf::ui::Handler *handler,
					    paf::ui::Event *event, void *userdata);

private:
	paf::ui::BusyIndicator *m_busyIndicator;
	paf::ui::RichText *m_richText;
	void (*m_onReady)(void *);
	void *m_userdata;
};

void RichTextViewer::OnLoadComplete(paf::common::SharedPtr<paf::HeapAllocBuffer> buffer,
				    void *userdata)
{
	(void)userdata;
	if (buffer.get() != NULL) {
		const char *text = static_cast<const char *>(buffer->GetAddr());
		m_richText->SetCText(text, sce_paf_strlen(text));
	}
}

RichTextViewer::RichTextViewer(paf::ui::Widget *parent, void (*onReady)(void *), void *userdata)
{
	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(parent, paf::IDParam(0x910D076Au), openParam);

	m_busyIndicator = FIND_TYPED_CHILD(paf::ui::BusyIndicator, parent, 0xDCF8BB0Cu);
	m_busyIndicator->SetParent(parent, 0, NULL);

	float contentWidth = parent->GetSize(0)->extract_x() - 94.0f;
	m_richText = FIND_TYPED_CHILD(paf::ui::RichText, parent, 0xE9B9C88Bu);

	paf::math::v4 richSize(*parent->GetSize(0));
	richSize.set_x(contentWidth);
	m_richText->SetSize(richSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	m_richText->SetAlign(1, m_richText->m_align_y, m_richText->m_align_z, NULL);
	m_richText->SetAnchor(1, m_richText->m_anchor_y, m_richText->m_anchor_z, NULL);
	m_richText->SetPos(paf::math::v4(18.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL,
			   NULL);
	m_richText->m_margin_x = 12.0f;
	m_richText->m_margin_y = 12.0f;

	m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_REQ_IMG_SIZE,
				     new paf::ui::EventCBListener(OnRichTextEventCallback, this),
				     false);
	m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_SCROLL_IN,
				     new paf::ui::EventCBListener(OnRichTextEventCallback, this),
				     false);
	m_richText->AddEventListener(paf::ui::RichText::CB_RICH_TEXT_FINISH_LAYOUT,
				     new paf::ui::EventCBListener(OnRichTextEventCallback, this),
				     false);
	m_richText->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

	m_onReady = onReady;
	m_userdata = userdata;

	paf::ui::Plane *topFade = FIND_TYPED_CHILD(paf::ui::Plane, m_richText, 0xC7DFB9B5u);
	if (topFade != NULL) {
		topFade->SetParent(parent, 0, NULL);
		topFade->SetAlign(1, topFade->m_align_y, topFade->m_align_z, NULL);
		topFade->SetAnchor(1, topFade->m_anchor_y, topFade->m_anchor_z, NULL);
		topFade->SetPos(paf::math::v4(18.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				NULL, NULL);
		topFade->SetSize(paf::math::v4(contentWidth, 12.0f, 0.0f, 0.0f), NULL, 0x10004, 0,
				 0.0f, NULL, NULL);
		topFade->m_hit_detect_b_mode = 3;
		topFade->m_hit_detect_mode = 3;
	}

	paf::ui::Plane *bottomFade = FIND_TYPED_CHILD(paf::ui::Plane, m_richText, 0x1AB02833u);
	if (bottomFade != NULL) {
		bottomFade->SetParent(parent, 0, NULL);
		bottomFade->SetAlign(1, bottomFade->m_align_y, bottomFade->m_align_z, NULL);
		bottomFade->SetAnchor(1, bottomFade->m_anchor_y, bottomFade->m_anchor_z, NULL);
		bottomFade->SetPos(paf::math::v4(18.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				   NULL, NULL);
		bottomFade->SetSize(paf::math::v4(contentWidth, 12.0f, 0.0f, 0.0f), NULL, 0x10004,
				    0, 0.0f, NULL, NULL);
		bottomFade->m_hit_detect_b_mode = 3;
		bottomFade->m_hit_detect_mode = 3;
	}

	paf::ui::ScrollBar *scrollBar =
		FIND_TYPED_CHILD(paf::ui::ScrollBar, m_richText, 0xD2C8F0C2u);
	if (scrollBar != NULL) {
		scrollBar->SetParent(parent, 0, NULL);
		scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
		scrollBar->SetAlign(0, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
		scrollBar->SetPos(paf::math::v4(-43.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				  NULL, NULL);
	}

	m_richText->SetScrollBarController(new RichTextScrollBarController());
	m_richText->SetHorizontalScrollBar(NULL);

	if (m_busyIndicator != NULL) {
		m_busyIndicator->SetAnchor(0, 0, 0, NULL);
		m_busyIndicator->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0,
					0.0f, NULL, NULL);
		m_busyIndicator->Start();
	}
}

void RichTextViewer::OnParentDestroyCallback(int32_t eventId, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	cancelAllHttpLoads();
	clearManagedImages();
	delete static_cast<RichTextViewer *>(userdata);
}

void RichTextViewer::OnTextReady()
{
	m_richText->SetMetaAlpha(1.0f, new paf::Timer(300.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
				 0x10003, 0, 0.0f, NULL, NULL);
	if (m_busyIndicator != NULL)
		m_busyIndicator->Stop();
	if (m_onReady != NULL)
		m_onReady(m_userdata);
}

void RichTextViewer::OnItemRequest(int32_t itemIndex)
{
	if (m_richText->GetItemType(itemIndex) == paf::ui::RichText::ITEM_TYPE_IMAGE) {
		paf::string url;
		m_richText->GetItemUrl(itemIndex, url);
		ImageManagerListener *listener = new ImageManagerMemberListener<RichTextViewer>(
			this, &RichTextViewer::OnItemImageReady,
			reinterpret_cast<void *>(itemIndex));
		ImageSizeParam size;
		size.width = 0;
		size.height = 0;
		requestManagedImage(url.c_str(), listener, &size);
	}
}

void RichTextViewer::OnImageRequest(int32_t imageIndex)
{
	paf::string url;
	m_richText->GetImageUrl(imageIndex, url);
	paf::math::v4 htmlSize;
	m_richText->GetHtmlImageSize(imageIndex, htmlSize);

	ImageSizeParam size;
	size.width = 0;
	size.height = 0;
	int32_t width = static_cast<int32_t>(htmlSize.extract_x());
	int32_t height = static_cast<int32_t>(htmlSize.extract_y());

	ImageManagerListener *listener = NULL;
	if (width <= 0 || height <= 0) {
		listener = new ImageManagerMemberListener<RichTextViewer>(
			this, &RichTextViewer::OnImageSizeReady,
			reinterpret_cast<void *>(imageIndex));
	} else {
		m_richText->SetImageSize(imageIndex, htmlSize);
		size.width = static_cast<uint32_t>(width);
		size.height = static_cast<uint32_t>(height);
	}
	requestManagedImage(url.c_str(), listener, &size);
}

void RichTextViewer::OnRichTextEventCallback(int32_t eventId, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userdata)
{
	(void)handler;
	RichTextViewer *self = static_cast<RichTextViewer *>(userdata);
	switch (eventId) {
	case paf::ui::RichText::CB_RICH_TEXT_REQ_IMG_SIZE:
		self->OnImageRequest(event->m_data[0]);
		break;
	case paf::ui::RichText::CB_RICH_TEXT_FINISH_LAYOUT:
		self->OnTextReady();
		break;
	case paf::ui::RichText::CB_RICH_TEXT_SCROLL_IN:
		self->OnItemRequest(event->m_data[0]);
		break;
	default:
		break;
	}
}

void RichTextViewer::OnImageSizeReady(const char *url, int32_t result,
				      paf::intrusive_ptr<paf::graph::Surface> *surface,
				      void *userdata)
{
	(void)url;
	int32_t imageIndex = reinterpret_cast<int32_t>(userdata);
	if (result >= 0) {
		paf::graph::Surface *surf = surface->get();
		m_richText->SetImageSize(
			imageIndex,
			paf::math::v4(static_cast<float>(surf->GetWidth()),
				      static_cast<float>(surf->GetHeight()), 0.0f, 0.0f));
	} else {
		m_richText->SetImageSize(imageIndex, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void RichTextViewer::OnItemImageReady(const char *url, int32_t result,
				      paf::intrusive_ptr<paf::graph::Surface> *surface,
				      void *userdata)
{
	(void)url;
	if (result >= 0)
		m_richText->SetTexture(*surface, reinterpret_cast<int32_t>(userdata), 0);
}

} /* anonymous namespace */

void openRichTextViewer(paf::ui::Widget *parent, const char *url, void (*onReady)(void *),
			void *userdata)
{
	RichTextViewer *viewer = new RichTextViewer(parent, onReady, userdata);
	parent->AddEventListener(0x00100002,
				 new paf::ui::EventCBListener(
					 RichTextViewer::OnParentDestroyCallback, viewer),
				 false);

	HttpLoadParam param;
	param.listener = viewer;
	param.url = url;
	param.isBinary = 0;
	requestHttpLoad(param);
}
