/*
 * ScePocsDialogPlugin: offscreen title overlay renderer & background thumbnail
 * merge job (0x8100F62C..0x8101002E, 0x81019B1C..0x8101A030).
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
#include <job/job.h>
#include <math/math.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/environment.h>
#include <widget/w_camera.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "pocketstation_menu.h"
#include "pocketstation_offscreen.h"

using namespace paf;

static const SceInt32 kOffscreenTimerId = 0x0200E0F4;
static const SceUInt32 kOffscreenTextStyleHash = 0x2DD7889Cu;
static const SceInt32 kOffscreenWidth = 960;
static const SceInt32 kOffscreenHeight = 60;
static const SceUInt32 kOffscreenBandBytes = 960 * 60 * 4;	/* 0x38400 */
static const SceUInt32 kBottomBandOffset = 960 * 484 * 4;	/* 0x1C5C00 */
static const SceInt32 kThumbWidth = 240;
static const SceInt32 kThumbHeight = 136;
static const SceUInt32 kThumbBytes = 240 * 136 * 4;		/* 130560 */
static const SceInt32 kStripHeight = 32;
static const SceUInt32 kStripBytes = 960 * 32 * 4;		/* 122880 */
static const SceInt32 kStripCount = 17;				/* 17 * 32 = 544 */

static PocketStationOffscreen *s_offscreen = NULL;
static PocketStationBgMergeCallback s_mergeDoneCb = NULL;
intrusive_ptr<graph::Surface> g_pocsMergedBgSurface(NULL, true);

class MargeFontAndBgJob : public job::JobItem {
public:
	explicit MargeFontAndBgJob(PocketStationBgMergeCallback doneCb)
		: job::JobItem("MargeFontAndBgJob", NULL)
		, m_doneCb(doneCb)
	{
	}

	virtual ~MargeFontAndBgJob()
	{
	}

	virtual int32_t Run()
	{
		PocketStationOffscreen *ctx = s_offscreen;
		void *bgBase = ctx->m_bgBase;
		void *bgBandDst = ctx->m_bgBandDst;

		void *locked = ctx->m_screenSurface->Lock(0);
		sce_paf_memcpy(bgBandDst, locked, kOffscreenBandBytes);
		ctx->m_screenSurface->Unlock();

		image::ImageExtent thumbExt;
		thumbExt.w = kThumbWidth;
		thumbExt.h = kThumbHeight;
		common::SharedPtr<image::Image> dstImg = image::Image::CreateFromBuffer(
			bgBase, kThumbBytes, NULL, 0, kOffscreenWidth, thumbExt,
			ImageMode_RGBA8888, NULL);

		int32_t pitchAlign = dstImg->GetPitchAlign();
		char *stripPtr = static_cast<char *>(bgBase);

		for (uint32_t stripIdx = 0; stripIdx < kStripCount; ++stripIdx) {
			image::ImageExtent stripExt;
			stripExt.w = kOffscreenWidth;
			stripExt.h = kStripHeight;
			common::SharedPtr<image::Image> stripImg = image::Image::CreateFromBuffer(
				stripPtr, kStripBytes, NULL, 0, kOffscreenWidth, stripExt,
				ImageMode_RGBA8888, NULL);
			stripImg->ToBuffer(true);

			image::ImageExtent scaledExt;
			scaledExt.w = kThumbWidth;
			scaledExt.h = 8;
			common::SharedPtr<image::Image> scaledImg = stripImg->Resize(
				scaledExt, image::ImageResizeType_Linear);

			image::ImageBuffer scaledBuf = scaledImg->ToBuffer(true);
			image::ImageBuffer dstBuf = dstImg->ToBuffer(true);
			sce_paf_memcpy(
				static_cast<char *>(dstBuf.buff) +
					4 * scaledExt.w * scaledExt.h * stripIdx,
				scaledBuf.buff, scaledBuf.size);

			scaledImg->UnLoad();
			stripImg->UnLoad();
			stripPtr += kStripBytes;
		}

		image::ImageBuffer finalBuf = dstImg->ToBuffer(true);
		graph::SurfacePool *pool = gutil::GetDefaultSurfacePool();
		if (pool != NULL) {
			intrusive_ptr<graph::Surface> surf(new graph::Surface(
				pool, thumbExt.w, thumbExt.h,
				dstImg->GetMode(), dstImg->GetOrder(), 1, 1, false));
			g_pocsMergedBgSurface = surf;
			if (g_pocsMergedBgSurface.get() != NULL) {
				int32_t rowBytes = g_pocsMergedBgSurface->PixelsToBytes(thumbExt.w);
				int32_t alignedBytes = ((rowBytes + pitchAlign - 1) / pitchAlign) * pitchAlign;
				g_pocsMergedBgSurface->Copy(0, finalBuf.buff, dstImg->GetOrder(),
					alignedBytes, -1);
			}
		}

		if (dstImg.get() != NULL)
			dstImg->UnLoad();
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
		if (m_doneCb != NULL)
			m_doneCb();
	}

private:
	PocketStationBgMergeCallback m_doneCb;
};

static void EnqueueMargeFontAndBgJob(void)
{
	common::SharedPtr<job::JobItem> item(new MargeFontAndBgJob(s_mergeDoneCb));
	job::JobQueue::default_queue->Enqueue(item);
	s_mergeDoneCb = NULL;
}

static void OnOffscreenRenderTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;

	PocketStationOffscreen *ctx = s_offscreen;
	if (ctx->m_state == 1) {
		if (ctx->m_textWidget->m_state == 0)
			ctx->m_state = 2;
		return;
	}

	if (ctx->m_state == 2) {
		EnqueueMargeFontAndBgJob();
		ctx->m_state = 0;
		ctx->m_hostWidget->KillTimer(kOffscreenTimerId);
		ctx->m_scene->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}

	ctx->m_hostWidget->KillTimer(kOffscreenTimerId);
	ctx->m_scene->Hide(0xff, NULL, NULL, 0.0f);
}

PocketStationOffscreen::PocketStationOffscreen(Plugin *plugin, ui::Widget *hostWidget)
	: m_plugin(plugin)
	, m_hostWidget(hostWidget)
	, m_osMem(NULL)
	, m_screenSurface()
	, m_scene(NULL)
	, m_screen(NULL)
	, m_textWidget(NULL)
	, m_bgBase(NULL)
	, m_bgBandDst(NULL)
	, m_state(0)
	, m_bgBandSurface()
{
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

	if (m_hostWidget != NULL && m_hostWidget->m_env != NULL) {
		m_scene = new ui::Scene(m_hostWidget->m_env, 1, NULL, NULL, 128);
	}

	if (m_screenSurface.get() != NULL) {
		m_screen = new ui::Screen(m_screenSurface);
	}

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

PocketStationOffscreen::~PocketStationOffscreen()
{
	if (m_screenSurface.get() != NULL) {
		for (int32_t guard = 10; m_screenSurface->Release() != 0 && guard > 0; --guard)
			;
		m_screenSurface.clear();
	}

	if (m_bgBandSurface.get() != NULL) {
		for (int32_t guard = 10; m_bgBandSurface->Release() != 0 && guard > 0; --guard)
			;
		m_bgBandSurface.clear();
	}

	GraphMem::FreeOSMemory(GraphMem::DeviceType_SystemMemory, m_osMem);
	m_osMem = NULL;

	m_scene->DestroyWidget();
	m_scene = NULL;
}

void PocketStationOffscreen::StartRender(void *bgBase, void *bgBandDst, wstring title)
{
	m_bgBase = bgBase;
	m_bgBandDst = bgBandDst;

	m_scene->Show(0xff, NULL, NULL, 0.0f);

	if (m_textWidget != NULL) {
		m_textWidget->DestroyWidget();
		m_textWidget = NULL;
	}

	IDParam widgetId("tx_offscreen_text");
	IDParam styleId(kOffscreenTextStyleHash);
	m_textWidget = m_plugin->CreateWidget(m_scene, ui::Text::TypeName(), widgetId, styleId);
	if (m_textWidget == NULL) {
		EnqueueMargeFontAndBgJob();
		return;
	}

	image::ImageExtent bandExt;
	bandExt.w = kOffscreenWidth;
	bandExt.h = kOffscreenHeight;
	common::SharedPtr<image::Image> bandImg = image::Image::CreateFromBuffer(
		m_bgBandDst, kOffscreenBandBytes, NULL, 0, kOffscreenWidth, bandExt,
		ImageMode_RGBA8888, NULL);

	image::ImageBuffer bandBuf = bandImg->ToBuffer(true);
	graph::SurfacePool *pool = gutil::GetDefaultSurfacePool();
	m_bgBandSurface.clear();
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
	math::v4 textSize((float)kOffscreenWidth, (float)kOffscreenHeight, 0.0f, 0.0f);
	text->SetSize(textSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	text->SetString(title, 0);
	text->SetTexture(m_bgBandSurface);

	m_state = 1;
	m_hostWidget->KillTimer(kOffscreenTimerId);
	m_hostWidget->SetTimerListener(kOffscreenTimerId, 16.7151089f,
		new ui::EventCBListener(OnOffscreenRenderTimer, NULL));
}

void PocketStationOffscreenInit(Plugin *plugin, ui::Widget *hostWidget)
{
	if (s_offscreen == NULL)
		s_offscreen = new PocketStationOffscreen(plugin, hostWidget);
}

void PocketStationOffscreenTerm(void)
{
	if (s_offscreen != NULL)
		delete s_offscreen;
	s_offscreen = NULL;
}

void PocketStationOffscreenStartMerge(PocketStationBgMergeCallback onDone, bool drawAtTop)
{
	if (PocketStationMenuGetRootScene() == NULL)
		return;

	s_mergeDoneCb = onDone;

	wstring title;
	const wchar_t *rawTitle = g_pocsMenuParam.gameTitle;
	if (rawTitle != NULL)
		title = rawTitle;

	void *bgBase = g_pocsMenuParam.cbGetBgBuffer();
	void *bgBandDst = drawAtTop ? bgBase
		: static_cast<void *>(static_cast<char *>(bgBase) + kBottomBandOffset);

	wstring titleCopy(title);
	s_offscreen->StartRender(bgBase, bgBandDst, titleCopy);
}
