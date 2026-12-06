/*
 * SceCompatDialogPlugin: FurlPageController and PS1 offscreen title renderer
 * (0x81027AEA..0x810284D6).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_screen.h>
#include <graphics/text/text_style.h>
#include <image/image.h>
#include <math/math.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/environment.h>
#include <widget/w_camera.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "compat_offscreen.h"

using namespace paf;

static const SceInt32 kOffscreenTimerId = 0x0200E0F4;
static const SceUInt32 kOffscreenTextStyleHash = 0xFA78A00Bu;	/* -92758005 */
static const SceInt32 kOffscreenWidth = 640;
static const SceInt32 kOffscreenHeight = 60;
static const SceUInt32 kOffscreenBandBytes = 640 * 60 * 4;	/* 0x25800 = 153600 */

FurlPageController *FurlPageController::s_instance = NULL;
static CompatOffscreen *s_compatOffscreen = NULL;
static CompatOffscreenDoneCallback s_offscreenDoneCb = NULL;
static string s_offscreenEmptyStr("");

/* 0x81027AEA */
ui::Widget *FurlPageController::Pop(void)
{
	return m_furlStack.Pop();
}

/* 0x81027AF4 */
void FurlPageController::PushWithFade(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	widget->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	Timer *timer = new Timer(200.0f, 0, 0, -1, NULL);
	widget->SetMetaAlpha(1.0f, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_furlStack.Push(widget);
}

/* 0x81027B9E */
void FurlPageController::Create(Plugin *plugin, ui::Widget *rootWidget)
{
	if (s_instance != NULL)
		return;

	FurlPageController *ctrl = static_cast<FurlPageController *>(
		operator new(sizeof(FurlPageController)));
	if (ctrl != NULL) {
		ctrl->m_plugin = plugin;
		ctrl->m_rootWidget = rootWidget;
		new (&ctrl->m_furlStack) FurlStack(false);
		ctrl->m_furlStack.SetUseOverlay(true);
	}
	s_instance = ctrl;
}

/* 0x81027BE6 */
void FurlPageController::Destroy(void)
{
	if (s_instance != NULL) {
		s_instance->m_furlStack.~FurlStack();
		operator delete(s_instance);
	}
	s_instance = NULL;
}

/* 0x81027E18 */
static __attribute__((noinline)) void OnOffscreenRenderTimer(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;

	CompatOffscreen *ctx = s_compatOffscreen;
	if (ctx->m_state == 1) {
		if (ctx->m_textWidget->m_state == 0)
			ctx->m_state = 2;
		return;
	}

	if (ctx->m_state == 2) {
		if (s_offscreenDoneCb != NULL) {
			s_offscreenDoneCb();
			s_offscreenDoneCb = NULL;
		}
		ctx->m_state = 0;
		ctx->m_hostWidget->KillTimer(kOffscreenTimerId);
		ctx->m_scene->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}

	ctx->m_hostWidget->KillTimer(kOffscreenTimerId);
	ctx->m_scene->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x81027C14 */
CompatOffscreen::CompatOffscreen(Plugin *plugin, ui::Widget *hostWidget, void *bgBandDst)
	: m_plugin(plugin)
	, m_hostWidget(hostWidget)
	, m_osMem(NULL)
	, m_screenSurface()
	, m_scene(NULL)
	, m_screen(NULL)
	, m_textWidget(NULL)
	, m_bgBandDst(bgBandDst)
	, m_state(0)
	, m_bgBandSurface()
{
	s_offscreenDoneCb = NULL;

	int32_t pageSize = graph::Surface::GetPageSize(
		kOffscreenWidth, kOffscreenHeight, ImageMode_RGBA8888, ImageOrder_Linear,
		1, 0, 0, 1);
	m_osMem = GraphMem::AllocOSMemory(
		GraphMem::DeviceType_SystemMemory, pageSize, "sharedfb_a_OffScreen", NULL);
	if (m_osMem != NULL) {
		intrusive_ptr<graph::Surface> surf(new graph::ScreenSurface(
			kOffscreenWidth, kOffscreenHeight, ImageMode_RGBA8888, ImageOrder_Linear,
			1, ImageMode_NONE, (ImageOrder)0, m_osMem,
			(graph::Surface::SurfaceType)1));
		m_screenSurface = surf;
	}

	if (m_hostWidget != NULL && m_hostWidget->m_env != NULL)
		m_scene = new ui::Scene(m_hostWidget->m_env, 1, NULL, NULL, 128);

	if (m_screenSurface.get() != NULL)
		m_screen = new ui::Screen(m_screenSurface);

	if (m_scene != NULL && m_screen != NULL) {
		if (m_scene->m_screen != NULL && m_scene->m_screen->is_auto_delete)
			delete m_scene->m_screen;
		m_scene->m_screen = m_screen;

		ui::Camera *cam = new ui::Camera(m_scene, NULL);
		if (cam != NULL)
			cam->m_draw_order = 1;

		m_scene->Hide(0xff, NULL, NULL, 0.0f);
	}
}

/* 0x81027DC2 */
__attribute__((noinline)) CompatOffscreen::~CompatOffscreen()
{
	m_scene->DestroyWidget();
	m_scene = NULL;
	m_bgBandSurface.clear();
	m_screenSurface.clear();
	GraphMem::FreeOSMemory(GraphMem::DeviceType_SystemMemory, m_osMem);
	m_osMem = NULL;
	s_offscreenDoneCb = NULL;
}

/* 0x81027F00 */
void CompatOffscreen::StartRender(const wstring &title, CompatOffscreenDoneCallback onDone)
{
	s_offscreenDoneCb = onDone;
	m_scene->Show(0xff, NULL, NULL, 0.0f);

	if (m_textWidget != NULL)
		m_textWidget->DestroyWidget();

	IDParam widgetId("tx_offscreen_text");
	IDParam styleId(kOffscreenTextStyleHash);
	m_textWidget = m_plugin->CreateWidget(m_scene, ui::Text::TypeName(), widgetId, styleId);
	if (m_textWidget == NULL) {
		if (s_offscreenDoneCb != NULL) {
			s_offscreenDoneCb();
			s_offscreenDoneCb = NULL;
		}
		return;
	}

	SceUInt32 *pixels = static_cast<SceUInt32 *>(m_bgBandDst);
	for (SceInt32 i = 0; i < kOffscreenWidth * kOffscreenHeight; ++i)
		pixels[i] |= 0xFF000000u;

	image::ImageExtent bandExt;
	bandExt.w = kOffscreenWidth;
	bandExt.h = kOffscreenHeight;
	common::SharedPtr<image::Image> bandImg = image::Image::CreateFromBuffer(
		m_bgBandDst, kOffscreenBandBytes, NULL, 0, kOffscreenWidth, bandExt,
		ImageMode_RGBA8888, NULL);

	image::ImageBuffer bandBuf = bandImg->ToBuffer(true);
	graph::SurfacePool *pool = gutil::GetDefaultSurfacePool();
	if (pool != NULL) {
		intrusive_ptr<graph::Surface> surf(new graph::Surface(
			pool, bandExt.w, bandExt.h,
			bandImg->GetMode(), bandImg->GetOrder(), 1, 1, false));
		m_bgBandSurface = surf;
		if (m_bgBandSurface.get() != NULL) {
			int32_t rowBytes = m_bgBandSurface->PixelsToBytes(bandExt.w);
			m_bgBandSurface->Copy(0, bandBuf.buff, bandImg->GetOrder(), rowBytes, -1);
		}
		bandImg->UnLoad();
	}

	ui::Text *text = static_cast<ui::Text *>(m_textWidget);
	math::v4 shadowColor(0.0f, 0.0f, 0.0f, 1.0f);
	text->SetStyleAttribute(graph::TextStyleAttribute_ShadowColor, 0, 0, shadowColor);
	text->SetStyleAttribute(graph::TextStyleAttribute_Shadow, 0, 0, true);

	math::v4 zeroPos(0.0f, 0.0f, 0.0f, 0.0f);
	text->SetPos(zeroPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	math::v4 textSize(static_cast<float>(kOffscreenWidth),
		static_cast<float>(kOffscreenHeight), 0.0f, 0.0f);
	text->SetSize(textSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	text->SetString(title, 0);
	text->SetTexture(m_bgBandSurface);

	m_state = 1;
	m_hostWidget->KillTimer(kOffscreenTimerId);
	m_hostWidget->SetTimerListener(kOffscreenTimerId, 16.7151089f,
		new ui::EventCBListener(OnOffscreenRenderTimer, NULL));
}

/* 0x8102838C */
void CompatOffscreenCreate(Plugin *plugin, ui::Widget *hostWidget, void *bgBandDst)
{
	if (s_compatOffscreen == NULL)
		s_compatOffscreen = new CompatOffscreen(plugin, hostWidget, bgBandDst);
}

/* 0x810283C8 */
void CompatOffscreenDestroy(void)
{
	if (s_compatOffscreen != NULL)
		delete s_compatOffscreen;
	s_compatOffscreen = NULL;
}

/* 0x810283F0 */
void CompatOffscreenDrawText(const wstring &title, CompatOffscreenDoneCallback onDone)
{
	wstring copy(title);
	s_compatOffscreen->StartRender(copy, onDone);
}

/* 0x81028454 */
void CompatOffscreenCopyPixels(void *dstBuffer)
{
	CompatOffscreen *ctx = s_compatOffscreen;
	void *locked = ctx->m_screenSurface->Lock(0);
	sce_paf_memcpy(dstBuffer, locked, kOffscreenBandBytes);
	ctx->m_screenSurface->Unlock();
}
