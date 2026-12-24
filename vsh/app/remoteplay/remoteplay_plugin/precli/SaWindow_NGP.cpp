/* The PREMO client's video: a YUV surface the decoder writes and a widget shows. */
#include <std/string.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface.h>
#include <std/memory>
#include "sa.h"
#include "SaWindow.h"

using namespace paf;

#define SA_WINDOW_MEMORY_ALIGN	0x100000

/* black in YUV */
#define SA_WINDOW_BLACK_Y	0x10
#define SA_WINDOW_BLACK_UV	0x80

static ui::Widget *s_widget;
/* the session ended while the widget still showed the surface */
static bool s_releasePending;
/* hidden video also blacks the widget out and mutes the sound */
char g_hideEnabled;
static char s_hidden;

static SaWindowParam s_param;
static intrusive_ptr<graph::Surface> s_surface;
static int s_decodedCount;
static int s_drawnCount;
static uint32_t s_memorySize;
static void *s_memory;

int SaWindowIsReady(void)
{
	return 1;
}

int SaWindowInit(const SaWindowParam *param)
{
	int ret = 0;

	sce_paf_memcpy(&s_param, param, sizeof(s_param));
	s_memorySize = (uint32_t)(s_param.maxWidth * s_param.maxHeight * 3) / 2;

	GraphMem::Option option;
	option.type = GraphMem::Option::MemoryType_Phycont;
	s_memory = GraphMem::AllocOSMemory(
		GraphMem::DeviceType_SystemMemory,
		(s_memorySize + SA_WINDOW_MEMORY_ALIGN - 1) & -SA_WINDOW_MEMORY_ALIGN,
		"SceRemotePlaySaWindow", &option);
	if (s_memory == NULL)
		ret = PREMO_ERROR_NO_MEMORY;
	return ret;
}

void SaWindowTerm(void)
{
	if (s_memory != NULL) {
		GraphMem::FreeOSMemory(GraphMem::DeviceType_SystemMemory, s_memory);
		s_memory = NULL;
	}
}

void SaWindowFlip(int smooth)
{
	int32_t page;

	s_surface->SetMagFilter(smooth ? graph::LINEAR : graph::NEAREST);
	s_surface->GetPageIndex(graph::FrameBufferType_Back, &page);
	s_surface->ActivatePage(page);
}

void SaWindowClear(void)
{
	int size = s_param.width * s_param.height;
	int chromaSize = (uint32_t)size / 2;

	if (s_surface.get() != NULL) {
		s_surface->Unlock();
		char *pixels = static_cast<char *>(s_surface->Lock(0));
		sce_paf_memset(pixels, SA_WINDOW_BLACK_Y, size);
		sce_paf_memset(pixels + size, SA_WINDOW_BLACK_UV, chromaSize);
		s_surface->Unlock();
		s_decodedCount = 0;
		s_drawnCount = 0;
		s_surface->ActivatePage(0);
	}
}

static inline void ReleaseSurface()
{
	if (s_surface.get() != NULL)
		s_surface = NULL;
	s_releasePending = false;
}

static inline void ClearWidget()
{
	s_widget->SetTexture(intrusive_ptr<graph::Surface>(), 0, 0);
}

int SaWindowOpen(int width, int height)
{
	s_param.width = width;
	s_param.height = height;

	if (s_surface.get() != NULL) {
		if (s_widget != NULL)
			ClearWidget();
		ReleaseSurface();
	}

	intrusive_ptr<graph::Surface> surface(
		new graph::Surface(s_param.width, s_param.height, ImageMode_YUV420P2,
				   ImageOrder_Linear, 1, s_memory, 0, 1, false));
	if (surface.get() != NULL) {
		if (surface->SetMagFilter(graph::NEAREST) == 0)
			surface->SetMinFilter(graph::NEAREST);
		surface->Texturize();
		s_surface = surface;
		SaWindowClear();
		if (s_widget != NULL)
			s_widget->SetTexture(s_surface, 0, 0);
	}
	return 0;
}

void SaWindowClose(void)
{
	if (s_surface.get() != NULL) {
		if (s_widget != NULL)
			s_releasePending = true;
		else
			ReleaseSurface();
	}
}

void SaWindowSetWidget(ui::Widget *widget)
{
	if (widget != NULL) {
		if (s_widget == NULL) {
			s_widget = widget;
			if (s_surface.get() != NULL)
				widget->SetTexture(s_surface, 0, 0);
		}
	} else if (s_widget != NULL) {
		ClearWidget();
		s_widget = NULL;
		if (s_releasePending)
			ReleaseSurface();
	}
}

void SaWindowSetMute(char mute)
{
	if (s_hidden != mute) {
		s_hidden = mute;
		bool hide = g_hideEnabled != 0 && mute != 0;
		if (s_widget != NULL) {
			math::v4 color = hide ? math::v4(0.0f, 0.0f, 0.0f, 1.0f)
					      : math::v4(1.0f, 1.0f, 1.0f, 1.0f);
			s_widget->SetColor(color);
		}
		SaAudioSetMute(hide);
	}
}

int SaWindowLock(void **buf, int *size)
{
	if (s_surface.get() == NULL)
		return -1;
	*buf = s_surface->Lock(0);
	*size = s_surface->GetPageSize();
	return 0;
}

int SaWindowUnlock(void *buf)
{
	if (s_surface.get() == NULL)
		return -1;
	s_surface->Unlock();
	s_decodedCount++;
	return 0;
}

void SaWindowCountDrawn(void)
{
	if (s_surface.get() != NULL)
		s_drawnCount++;
}
