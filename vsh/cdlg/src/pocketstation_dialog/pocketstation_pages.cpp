/*
 * ScePocsDialogPlugin: 5-page descriptor table, input listener, offscreen text
 * surface renderer, full ScrollView manual viewer (zoom/pan/pinch/double-tap),
 * background theme selector with checkmark/label compositing, and GUI dialogs.
 */
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <framework.h>
#include <plugin.h>
#include <inputdevice/pad/pad.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_screen.h>
#include <graphics/text/text_style.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_busyindicator.h>
#include <widget/w_group.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "pocketstation_menu.h"

using namespace paf;

static const SceUInt32 kHintTitleResHash = 0x667DD236u;
static const SceUInt32 kHintBodyResHash = 0x711EE443u;
static const SceUInt32 kBgThemeResHashes[3] = {
	0x20413274u,
	0x3E7E52E9u,
	0xC42E7497u
};
static const char *const kBgThemeTexNames[3] = {
	"tex_bg_white",
	"tex_bg_crystal",
	"tex_bg_black"
};

/* 5-page descriptor table for PocketStation dialog scenes */
static const PocketStationPageDescriptor kPageDescriptors[POCS_PAGE_COUNT] = {
	{
		POCS_PAGE_TOP_MENU,
		"back_ground_page_id",
		"plane_page_header_template",
		NULL,
		"list_view_top_menu_template",
		0x8E791F4Du,
		true,
		false,
		false
	},
	{
		POCS_PAGE_CORRESPONDENT_LIST,
		"psi_correspondent_list",
		"correspondent_list_page_header_template",
		"plane_page_footer_template",
		"list_view_correspondent_list_template",
		0x59037C81u,
		false,
		true,
		true
	},
	{
		POCS_PAGE_CORRESPONDENT_DIRECT,
		"psi_correspondent_list_direct_open",
		"correspondent_list_page_header_template",
		"plane_page_footer_template",
		"list_view_correspondent_list_template",
		0x59037C81u,
		true,
		false,
		true
	},
	{
		POCS_PAGE_CORRESPONDENT_SHORTCUT,
		"psi_correspondent_list_direct_open_with_short_cut",
		"correspondent_list_page_header_template",
		"plane_page_footer_template",
		"list_view_correspondent_list_template",
		0x59037C81u,
		true,
		false,
		true
	},
	{
		POCS_PAGE_READ_MANUAL,
		"psi_read_manual",
		"plane_page_header_template",
		"plane_page_footer_template",
		"read_manual_page_template",
		0xA9E83F11u,
		false,
		true,
		false
	}
};

const PocketStationPageDescriptor *PocketStationGetPageDescriptor(PocketStationPageKind kind)
{
	if ((SceUInt32)kind >= (SceUInt32)POCS_PAGE_COUNT)
		return NULL;
	return &kPageDescriptors[kind];
}

static void ShowPocsWidget(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ScePafWidget_FF5BC957(widget, NULL, 2, 0.0f, NULL);
}

static void HidePocsWidget(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
}

/* Pad/touch input listener registered on root scene (0x81003CEA / 4008) */
PocketStationInputListener::PocketStationInputListener(PocketStationMenu *menu)
	: inputdevice::InputListener(inputdevice::DEVICE_TYPE_PAD)
	, m_menu(menu)
	, m_prevButtons(0)
{
}

PocketStationInputListener::~PocketStationInputListener()
{
}

void PocketStationInputListener::OnUpdate(const inputdevice::Data *data)
{
	if (m_menu == NULL || data == NULL || data->m_pad_data == NULL)
		return;
	SceUInt32 curButtons = data->m_pad_data->buttons;
	SceUInt32 pressed = curButtons & ~m_prevButtons;
	m_prevButtons = curButtons;

	float lx = ((float)data->m_pad_data->lx - 128.0f) / 128.0f;
	float ly = ((float)data->m_pad_data->ly - 128.0f) / 128.0f;
	if (lx > -0.25f && lx < 0.25f)
		lx = 0.0f;
	if (ly > -0.25f && ly < 0.25f)
		ly = 0.0f;

	if (pressed != 0 || lx != 0.0f || ly != 0.0f)
		m_menu->OnPadInput(pressed, curButtons, lx, ly);
}

void PocketStationInputListener::OnUpdateGesture(const inputdevice::Data *data, bool event)
{
	(void)data;
	(void)event;
}

/* Replaces "%1" occurrences in a localized format string (0x8100751A) */
wstring PocketStationFormatPercent1(const wchar_t *fmt, const wstring &replacement)
{
	wstring result;

	if (fmt == NULL)
		return result;
	size_t fmtLen = sce_paf_wcslen(fmt);

	for (size_t idx = 0; idx < fmtLen; ++idx) {
		if (fmt[idx] == L'%' && (idx + 1) < fmtLen && fmt[idx + 1] == L'1') {
			result.append(replacement);
			++idx;
		} else {
			result.append(1, fmt[idx]);
		}
	}
	return result;
}

wstring PocketStationFormatPercent1Ascii(const wchar_t *fmt, const char *replacementUtf8)
{
	wstring wideArg;

	if (replacementUtf8 != NULL && replacementUtf8[0] != '\0')
		common::Utf8ToUtf16(string(replacementUtf8), &wideArg, 8);
	return PocketStationFormatPercent1(fmt, wideArg);
}

/* Offscreen text rasterizer (0x8100F62C / 0x8100FA20) */
PocketStationOffscreenTextRenderer::PocketStationOffscreenTextRenderer()
	: m_plugin(NULL)
	, m_hostWidget(NULL)
	, m_osMem(NULL)
	, m_screenSurface()
	, m_offscreenScene(NULL)
	, m_textWidget(NULL)
{
}

PocketStationOffscreenTextRenderer::~PocketStationOffscreenTextRenderer()
{
	Destroy();
}

SceInt32 PocketStationOffscreenTextRenderer::Create(Plugin *plugin, ui::Widget *hostWidget)
{
	Destroy();
	m_plugin = plugin;
	m_hostWidget = hostWidget;
	if (m_plugin == NULL)
		return -1;

	uint32_t pageSize = graph::Surface::GetPageSize(960, 60, ImageMode_RGBA8888,
		ImageOrder_Linear, 1, 0, 0, 1);
	m_osMem = GraphMem::AllocOSMemory(GraphMem::DeviceType_VideoMemory, pageSize,
		"sharedfb_a_OffScreen", NULL);
	if (m_osMem != NULL) {
		graph::ScreenSurface *surf = new graph::ScreenSurface(
			960, 60, ImageMode_RGBA8888, ImageOrder_Linear, 1,
			ImageMode_NONE, ImageOrder_Linear, m_osMem,
			graph::Surface::TypeRenderTarget);
		if (surf != NULL)
			m_screenSurface = intrusive_ptr<graph::Surface>(surf);
	}

	if (m_hostWidget != NULL && m_hostWidget->m_env != NULL) {
		m_offscreenScene = new ui::Scene(m_hostWidget->m_env, 1, NULL, NULL, 128);
		if (m_offscreenScene != NULL) {
			m_textWidget = m_plugin->CreateWidget(m_offscreenScene, "text",
				IDParam("tx_offscreen_text"), IDParam((uint32_t)0));
			if (m_textWidget != NULL && m_textWidget->IsInherit(ui::Text::TypeName())) {
				m_textWidget->SetSize(math::v4(960.0f, 60.0f, 0.0f, 0.0f));
				m_textWidget->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				m_textWidget->SetAlign(1, 1, 0, NULL);
				ShowPocsWidget(m_textWidget);
			}
		}
	}
	return SCE_OK;
}

void PocketStationOffscreenTextRenderer::Destroy(void)
{
	if (m_textWidget != NULL) {
		HidePocsWidget(m_textWidget);
		m_textWidget = NULL;
	}
	if (m_offscreenScene != NULL) {
		delete m_offscreenScene;
		m_offscreenScene = NULL;
	}
	m_screenSurface = intrusive_ptr<graph::Surface>();
	if (m_osMem != NULL) {
		GraphMem::FreeOSMemory(GraphMem::DeviceType_VideoMemory, m_osMem);
		m_osMem = NULL;
	}
	m_hostWidget = NULL;
	m_plugin = NULL;
}

intrusive_ptr<graph::Surface> PocketStationOffscreenTextRenderer::RenderLabel(
	const wstring &labelText)
{
	if (m_textWidget != NULL && m_textWidget->IsInherit(ui::Text::TypeName())) {
		ui::Text *textW = (ui::Text *)m_textWidget;
		textW->SetString(labelText);
		math::v2 bounds(0.0f, 0.0f);
		textW->GetBounds(bounds);
		if (bounds.extract_x() > 960.0f)
			textW->SetSize(math::v4(960.0f, 60.0f, 0.0f, 0.0f));
		ShowPocsWidget(m_textWidget);
	}
	return m_screenSurface;
}

/* Manual viewer zoom/pan controller using ScrollView (0x8100E14C / 0x8100E7B4) */
PocketStationManualViewer::PocketStationManualViewer()
	: m_plugin(NULL)
	, m_page(NULL)
	, m_manualArea(NULL)
	, m_scrollView(NULL)
	, m_scale(1.0f)
	, m_minScale(1.0f)
	, m_maxScale(3.0f)
	, m_offset(0.0f, 0.0f)
	, m_contentSize(960.0f, 544.0f)
	, m_viewSize(960.0f, 544.0f)
	, m_zoomAnimating(false)
{
}

PocketStationManualViewer::~PocketStationManualViewer()
{
	Detach();
}

void PocketStationManualViewer::OnZoomResetStatic(SceInt32 eventId, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PocketStationManualViewer *viewer = (PocketStationManualViewer *)userData;

	if (viewer != NULL) {
		if (viewer->IsZoomed())
			viewer->ApplyZoomAnimated(1.0f, math::v2(0.0f, 0.0f), 200.0f);
		else
			viewer->ApplyZoomAnimated(2.0f, math::v2(0.0f, 0.0f), 200.0f);
	}
}

void PocketStationManualViewer::OnManualTouchStatic(SceInt32 eventId, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)handler;
	(void)ev;
	PocketStationManualViewer *viewer = (PocketStationManualViewer *)userData;

	if (viewer == NULL)
		return;
	if (eventId == ui::ButtonBase::CB_BTN_DECIDE)
		viewer->HandleDoubleTap(math::v2(0.0f, 0.0f));
}

void PocketStationManualViewer::OnZoomAnimFinishStatic(Timer *timer,
	ui::AnimListener *listener, void *w, void *p, void *userData)
{
	(void)timer;
	(void)listener;
	(void)w;
	(void)p;
	PocketStationManualViewer *viewer = (PocketStationManualViewer *)userData;

	if (viewer != NULL)
		viewer->m_zoomAnimating = false;
}

SceInt32 PocketStationManualViewer::Attach(Plugin *plugin, ui::Widget *manualPage)
{
	Detach();
	m_plugin = plugin;
	m_page = manualPage;
	if (m_page == NULL)
		return -1;

	m_manualArea = m_page->FindChild(IDParam("manual_area"), 0);
	m_scrollView = m_page->FindChild(IDParam("manual_scrollview"), 0);

	if (m_manualArea != NULL && m_manualArea->IsInherit(ui::Plane::TypeName())) {
		math::v4 areaSize = *m_manualArea->GetSize(0);
		if (areaSize.extract_x() > 0.0f && areaSize.extract_y() > 0.0f)
			m_contentSize = math::v2(areaSize.extract_x(), areaSize.extract_y());
		m_manualArea->SetGestureMask(0xFFFFFFFFu, true);
		m_manualArea->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(OnZoomResetStatic, this), false);
	}
	if (m_scrollView != NULL && m_scrollView->IsInherit(ui::ScrollView::TypeName())) {
		ui::ScrollView *sv = (ui::ScrollView *)m_scrollView;
		math::v4 svSize = *sv->GetSize(0);
		if (svSize.extract_x() > 0.0f && svSize.extract_y() > 0.0f)
			m_viewSize = math::v2(svSize.extract_x(), svSize.extract_y());
		sv->SetMinViewSize(m_viewSize);
		ShowPocsWidget(m_scrollView);
		Timer *fadeTimer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		m_scrollView->SetMetaAlpha(1.0f, fadeTimer);
	}
	ResetView();
	return SCE_OK;
}

void PocketStationManualViewer::Detach(void)
{
	if (m_manualArea != NULL) {
		m_manualArea->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
			OnZoomResetStatic, this);
	}
	m_manualArea = NULL;
	m_scrollView = NULL;
	m_page = NULL;
	m_plugin = NULL;
	m_scale = 1.0f;
	m_offset = math::v2(0.0f, 0.0f);
	m_zoomAnimating = false;
}

math::rect PocketStationManualViewer::ComputeClampedViewport(const math::rect &desired,
	const math::rect &bounds) const
{
	float left = desired.left();
	float top = desired.top();
	float w = desired.width();
	float h = desired.height();

	if (w > bounds.width())
		w = bounds.width();
	if (h > bounds.height())
		h = bounds.height();
	if (left < bounds.left())
		left = bounds.left();
	if (top < bounds.top())
		top = bounds.top();
	if ((left + w) > bounds.right())
		left = bounds.right() - w;
	if ((top + h) > bounds.bottom())
		top = bounds.bottom() - h;

	return math::rect(math::v2(left + (w * 0.5f), top - (h * 0.5f)), math::v2(w, h));
}

void PocketStationManualViewer::ApplyZoom(float nextScale, const math::v2 &focalPoint)
{
	if (nextScale < m_minScale)
		nextScale = m_minScale;
	if (nextScale > m_maxScale)
		nextScale = m_maxScale;

	float ratio = nextScale / m_scale;
	m_scale = nextScale;

	math::v2 curFocus = m_offset;
	if (m_scrollView != NULL && m_scrollView->IsInherit(ui::ScrollView::TypeName())) {
		ui::ScrollView *sv = (ui::ScrollView *)m_scrollView;
		curFocus = sv->GetViewFocus();
	}

	float nextX = (curFocus.extract_x() - focalPoint.extract_x()) * ratio +
		focalPoint.extract_x();
	float nextY = (curFocus.extract_y() - focalPoint.extract_y()) * ratio +
		focalPoint.extract_y();
	m_offset = math::v2(nextX, nextY);

	if (m_manualArea != NULL) {
		math::rect contentRect(math::v2(0.0f, 0.0f), m_contentSize);
		math::v2 viewSz(contentRect.width() / m_scale, contentRect.height() / m_scale);
		math::rect viewRect(math::v2(nextX, nextY), viewSz);
		math::rect clamped = ComputeClampedViewport(viewRect, contentRect);
		m_offset = math::v2(clamped.left(), clamped.top());
		m_manualArea->SetSize(math::v4(m_contentSize.extract_x() * m_scale,
			m_contentSize.extract_y() * m_scale, 0.0f, 0.0f));
		m_manualArea->SetPos(math::v4(clamped.left(), clamped.top(), 0.0f, 0.0f));
	}
}

void PocketStationManualViewer::ApplyZoomAnimated(float nextScale,
	const math::v2 &focalPoint, float durationMs)
{
	if (nextScale < m_minScale)
		nextScale = m_minScale;
	if (nextScale > m_maxScale)
		nextScale = m_maxScale;

	m_scale = nextScale;
	if (m_manualArea == NULL)
		return;

	math::rect contentRect(math::v2(0.0f, 0.0f), m_contentSize);
	math::v2 viewSz(contentRect.width() / m_scale, contentRect.height() / m_scale);
	math::rect viewRect(focalPoint, viewSz);
	math::rect clamped = ComputeClampedViewport(viewRect, contentRect);
	m_offset = math::v2(clamped.left(), clamped.top());
	m_zoomAnimating = true;

	Timer *sizeTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
	m_manualArea->SetSize(
		math::v4(m_contentSize.extract_x() * m_scale,
			m_contentSize.extract_y() * m_scale, 0.0f, 0.0f),
		sizeTimer, 0x10004, 1, 0.0f, OnZoomAnimFinishStatic, this);
	Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
	m_manualArea->SetPos(
		math::v4(clamped.left(), clamped.top(), 0.0f, 0.0f), posTimer);
}

void PocketStationManualViewer::ApplyPan(const math::v2 &delta)
{
	m_offset = math::v2(m_offset.extract_x() + delta.extract_x(),
		m_offset.extract_y() + delta.extract_y());
	ApplyZoom(m_scale, math::v2(0.0f, 0.0f));
}

void PocketStationManualViewer::HandlePinchGesture(float scaleFactor, const math::v2 &center)
{
	if (scaleFactor > 0.98f && scaleFactor < 1.02f)
		return;
	ApplyZoom(m_scale * scaleFactor, center);
}

void PocketStationManualViewer::HandleDoubleTap(const math::v2 &tapPos)
{
	if (m_zoomAnimating)
		return;
	if (m_scale > 1.05f)
		ApplyZoomAnimated(1.0f, math::v2(0.0f, 0.0f), 200.0f);
	else
		ApplyZoomAnimated(2.0f, tapPos, 200.0f);
}

void PocketStationManualViewer::HandlePadScroll(SceUInt32 buttons, float stickX, float stickY)
{
	(void)buttons;
	if (stickX == 0.0f && stickY == 0.0f)
		return;
	float speed = 16.0f * m_scale;
	ApplyPan(math::v2(-stickX * speed, stickY * speed));
}

void PocketStationManualViewer::ResetView(void)
{
	m_scale = 1.0f;
	m_offset = math::v2(0.0f, 0.0f);
	m_zoomAnimating = false;
	if (m_manualArea != NULL) {
		m_manualArea->SetSize(math::v4(m_contentSize.extract_x(),
			m_contentSize.extract_y(), 0.0f, 0.0f));
		m_manualArea->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

/* Background theme selector (0x81007870 / 0x81008158) */
PocketStationBackgroundSelector::PocketStationBackgroundSelector()
	: m_plugin(NULL)
	, m_container(NULL)
	, m_checkmark(NULL)
	, m_themeButtons()
	, m_selectedIndex(0)
	, m_offscreenRenderer(NULL)
{
}

PocketStationBackgroundSelector::~PocketStationBackgroundSelector()
{
	Close();
}

struct BgThemeClickCtx {
	PocketStationBackgroundSelector *selector;
	SceUInt32 themeIndex;
};

void PocketStationBackgroundSelector::OnThemeButtonClickedStatic(SceInt32 eventId,
	ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	BgThemeClickCtx *ctx = (BgThemeClickCtx *)userData;
	if (ctx != NULL && ctx->selector != NULL)
		ctx->selector->SelectBackground(ctx->themeIndex);
}

SceInt32 PocketStationBackgroundSelector::Open(Plugin *plugin, ui::Widget *parentRoot,
	SceUInt32 currentIndex, PocketStationOffscreenTextRenderer *offscreenRenderer)
{
	Close();
	m_plugin = plugin;
	m_offscreenRenderer = offscreenRenderer;
	m_selectedIndex = (currentIndex < 3) ? currentIndex : 0;
	if (m_plugin == NULL || parentRoot == NULL)
		return -1;

	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(parentRoot, IDParam("bg_change_template"), tplParam);
	m_container = parentRoot->FindChild(IDParam("bg_change_template"), 0);
	if (m_container == NULL)
		m_container = parentRoot;

	m_checkmark = m_container->FindChild(IDParam("checkmark_image"), 0);
	if (m_checkmark == NULL) {
		m_checkmark = m_plugin->CreateWidget(m_container, "plane",
			IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
		if (m_checkmark != NULL && m_checkmark->IsInherit(ui::Plane::TypeName())) {
			m_checkmark->SetAlign(1, 1, 0, NULL);
			m_checkmark->SetShowAlpha(1.0f, NULL, 0x10004, 0, 0.0f, NULL);
		}
	}

	m_themeButtons.clear();
	for (SceUInt32 idx = 0; idx < 3; ++idx) {
		char btnName[32];
		char txtName[32];
		sce_paf_snprintf(btnName, sizeof(btnName), "bg_change_btn_%u", idx);
		sce_paf_snprintf(txtName, sizeof(txtName), "bg_change_text_%u", idx);

		ui::Widget *btn = m_container->FindChild(IDParam(btnName), 0);
		if (btn == NULL && idx == 0)
			btn = m_container->FindChild(IDParam("bg_change_btn"), 0);

		const wchar_t *themeLabel = m_plugin->GetString(IDParam(kBgThemeResHashes[idx]));
		ui::Widget *txt = m_container->FindChild(IDParam(txtName), 0);
		if (txt == NULL && idx == 0)
			txt = m_container->FindChild(IDParam("bg_change_text"), 0);
		if (txt != NULL && txt->IsInherit(ui::Text::TypeName()) && themeLabel != NULL)
			txt->SetString(wstring(themeLabel));

		if (btn != NULL) {
			if (btn->IsInherit(ui::Button::TypeName()))
				btn->SetGestureMask(0xFFFFFFFFu, false);
			BgThemeClickCtx *ctx = new BgThemeClickCtx();
			ctx->selector = this;
			ctx->themeIndex = idx;
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnThemeButtonClickedStatic, ctx), false);
			m_themeButtons.push_back(btn);

			intrusive_ptr<graph::Surface> bgSurf =
				m_plugin->GetTexture(IDParam(kBgThemeTexNames[idx]));
			if (bgSurf.get() == NULL)
				bgSurf = m_plugin->GetTexture(IDParam("tex_back_ground"));

			if (m_offscreenRenderer != NULL && themeLabel != NULL && bgSurf.get() != NULL) {
				intrusive_ptr<graph::Surface> fontSurf =
					m_offscreenRenderer->RenderLabel(wstring(themeLabel));
				common::SharedPtr<job::JobItem> mergeJob(
					new MargeFontAndBgJob(btn, bgSurf, fontSurf));
				if (job::JobQueue::default_queue != NULL)
					job::JobQueue::default_queue->Enqueue(mergeJob);
			}
		}
	}

	UpdateCheckmarkPosition(m_selectedIndex, false);
	return SCE_OK;
}

void PocketStationBackgroundSelector::Close(void)
{
	m_themeButtons.clear();
	m_checkmark = NULL;
	m_container = NULL;
	m_plugin = NULL;
	m_offscreenRenderer = NULL;
}

void PocketStationBackgroundSelector::UpdateCheckmarkPosition(SceUInt32 index, bool animate)
{
	if (m_checkmark == NULL || index >= m_themeButtons.size())
		return;
	ui::Widget *targetBtn = m_themeButtons[index];
	if (targetBtn == NULL)
		return;

	math::v4 btnPos = targetBtn->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	if (animate) {
		Timer *moveTimer = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		m_checkmark->SetPos(btnPos, moveTimer);
		Timer *alphaTimer = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		m_checkmark->SetShowAlpha(1.0f, alphaTimer, 0x10004, 2, 0.0f, NULL);
	} else {
		m_checkmark->SetPos(btnPos);
		m_checkmark->SetShowAlpha(1.0f, NULL, 0x10004, 0, 0.0f, NULL);
	}
}

void PocketStationBackgroundSelector::SelectBackground(SceUInt32 index)
{
	if (index >= 3)
		return;
	m_selectedIndex = index;
	UpdateCheckmarkPosition(index, true);
}

/*
 * Formatted %1 message dialog builders (0x81005E10, 0x810060BE, 0x8100650A,
 * 0x8100702E, 0x8100AC50, 0x8100ED18)
 */
SceInt32 PocketStationShowFormattedMessageDialog(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &argText, bool yesNo, bool okOnly, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1(fmtStr, argText) : argText;

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.handler = handler;
	if (yesNo)
		dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	else if (okOnly)
		dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	else
		dlgParam.layout = SceCommonGuiDialog_AF75CA6D;

	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowMultilineMessageDialog(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &extraLine, bool yesNo, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	const wchar_t *rawStr = plugin->GetString(IDParam(msgResHash));
	wstring fullText;
	if (rawStr != NULL)
		fullText.assign(rawStr, sce_paf_wcslen(rawStr));
	if (extraLine.size() != 0) {
		if (fullText.size() != 0) {
			wstring nl;
			common::Utf8ToUtf16(string("\n"), &nl, 8);
			fullText.append(nl);
		}
		fullText.append(extraLine);
	}

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = fullText;
	dlgParam.handler = handler;
	dlgParam.layout = yesNo ? SceCommonGuiDialog_6CD802FC : SceCommonGuiDialog_AF75CA6D;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

/* Hint list dialog with ps1symbol decoration & style attribute (0x81003242) */
SceInt32 PocketStationShowHintDialog(Plugin *plugin, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;

	CommonGuiListDialogParam listParam;
	const wchar_t *titleStr = plugin->GetString(IDParam(kHintTitleResHash));
	const wchar_t *bodyStr = plugin->GetString(IDParam(kHintBodyResHash));

	if (titleStr != NULL)
		listParam.heading = titleStr;
	if (bodyStr != NULL) {
		wstring body(bodyStr);
		SceUInt32 lineIdx = 0;
		size_t start = 0;
		while (start < body.size()) {
			size_t nl = body.find(L'\n', start);
			wstring line;
			if (nl == wstring::npos) {
				line = body.substr(start, body.size() - start);
				start = body.size();
			} else {
				line = body.substr(start, nl - start);
				start = nl + 1;
			}
			SceCommonGuiDialog_D44D1EFB(&listParam, lineIdx++, 0, line);
		}
	}
	listParam.handler = handler;
	SceInt32 dlgId = SceCommonGuiDialog_BACBA7F2(&listParam);
	if (dlgId >= 0) {
		ui::Widget *itemBox = SceCommonGuiDialog_8947FC23(dlgId, 1);
		if (itemBox != NULL) {
			ui::Widget *hbox = itemBox->FindChild(IDParam("dialog_item_hbox"), 0);
			if (hbox != NULL && hbox->IsInherit(ui::Box::TypeName())) {
				ui::Widget *firstChild = hbox->GetChild(0);
				if (firstChild != NULL && firstChild->IsInherit(ui::Text::TypeName())) {
					((ui::Text *)firstChild)->SetStyleAttribute(
						graph::TextStyleAttribute_Color, 0, 0xFFFFFFFFu,
						math::v4(0.95f, 0.95f, 0.95f, 1.0f));
				}
				ui::Widget *sym = plugin->CreateWidget(hbox, "plane",
					IDParam("ps1symbol"), IDParam("style_symbol_of_hint"));
				if (sym != NULL && sym->IsInherit(ui::Plane::TypeName())) {
					intrusive_ptr<graph::Surface> symTex =
						plugin->GetTexture(IDParam("tex_ps1symbol"));
					sym->SetTexture(symTex);
					sym->SetSize(math::v4(158.4f, 68.0f, 0.0f, 0.0f));
					sym->SetPos(math::v4(0.0f, -68.0f, 0.0f, 0.0f));
				}
			}
		}
	}
	return dlgId;
}
