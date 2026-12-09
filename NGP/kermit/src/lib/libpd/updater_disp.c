/*
 * NGP/kermit/src/lib/libpd/updater_disp.c
 *
 * Double-buffered 480x272 CDRAM framebuffer display for manufacturing
 * PUP updater progress, dot progress bar, status messages, and error screens.
 */

#include "libpd.h"

#define UPDATER_FB_WIDTH       480
#define UPDATER_FB_HEIGHT      272
#define UPDATER_FB_PITCH       512
#define UPDATER_FB_STRIDE_B    (UPDATER_FB_PITCH * 4)
#define UPDATER_FB_ROW_B       (UPDATER_FB_WIDTH * 4)
#define UPDATER_FB_CLEAR_END   (UPDATER_FB_HEIGHT * UPDATER_FB_STRIDE_B)
#define UPDATER_FB_ALLOC_SIZE  0x100000u

#define UPDATER_ERR_NOT_INIT   ((int)0x80180000)

typedef struct UpdaterDbgFontFb {
	void     *base;
	SceUInt32 pitch;
	SceUInt32 pixelFormat;
	SceUInt32 width;
	SceUInt32 height;
} UpdaterDbgFontFb;

static int         s_dispInitialized = 0;
static int         s_frameIndex      = 0;
static int         s_progressPercent = 0;
static int         s_progressFlag    = 0;
static int         s_lastError       = 0;
static int         s_lastDetail      = 0;
static const char *s_progressMsg     = "";
static const char *s_errorMsg        = "";
static const char *s_footerMsg       = "";
static const char *s_headerMsg       = "";
static SceUID      s_fbUid[2]        = { -1, -1 };
static void       *s_fbBase[2]       = { SCE_NULL, SCE_NULL };
static void       *s_activeFb        = SCE_NULL;
static char        s_progressDots[64];

static char        s_titleStr[512]   = "Manufacturing Updater";
static char        s_versionStr[32]  = "Version 0.000";

static void clear_framebuffer(void *fb)
{
	SceUInt32 off;

	if (fb == SCE_NULL)
		return;

	for (off = 0; off < UPDATER_FB_CLEAR_END; off += UPDATER_FB_STRIDE_B)
		memset((SceUInt8 *)fb + off, 0, UPDATER_FB_ROW_B);
}

static int render_progress_frame(void)
{
	UpdaterDbgFontFb fontFb;

	clear_framebuffer(s_fbBase[s_frameIndex++ & 1]);
	s_progressDots[0] = '\0';
	if (s_progressPercent > 0) {
		int dots = (38 * s_progressPercent) / 100;
		if (dots > 38)
			dots = 38;
		memset(s_progressDots, '.', (SceSize)dots);
		s_progressDots[dots] = '\0';
	}

	sceDbgFontPrint(30,  30,  0xFFFFFFFFu, s_titleStr);
	sceDbgFontPrint(330, 30,  0x080C00C0u, s_versionStr);
	sceDbgFontPrint(30,  235, 0xFFFFFFFFu, "SCE CONFIDENTIAL\n");
	sceDbgFontPrint(30,  250, 0xFFFFFFFFu, "Copyright(C) 2010-2012 Sony Computer Entertainment Inc.\n");
	sceDbgFontPrint(90,  85,  0x80C000C0u, s_progressMsg);
	sceDbgFontPrint(90,  105, 0x80C000C0u, s_progressDots);

	s_activeFb         = s_fbBase[s_frameIndex++ & 1];
	fontFb.base        = s_activeFb;
	fontFb.pitch       = UPDATER_FB_PITCH;
	fontFb.pixelFormat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fontFb.width       = UPDATER_FB_WIDTH;
	fontFb.height      = UPDATER_FB_HEIGHT;
	return sceDbgFontFlush(&fontFb);
}

static int render_message_frame(void)
{
	UpdaterDbgFontFb fontFb;

	clear_framebuffer(s_fbBase[s_frameIndex++ & 1]);

	sceDbgFontPrint(30,  30,  0xFFFFFFFFu, s_titleStr);
	sceDbgFontPrint(330, 30,  0x080C00C0u, s_versionStr);
	sceDbgFontPrint(30,  235, 0xFFFFFFFFu, "SCE CONFIDENTIAL\n");
	sceDbgFontPrint(30,  250, 0xFFFFFFFFu, "Copyright(C) 2010-2013 Sony Computer Entertainment Inc.\n");
	sceDbgFontPrint(190, 205, 0x8000C000u, s_footerMsg);
	sceDbgFontPrint(90,  65,  0x8000C000u, s_headerMsg);

	s_activeFb         = s_fbBase[s_frameIndex++ & 1];
	fontFb.base        = s_activeFb;
	fontFb.pitch       = UPDATER_FB_PITCH;
	fontFb.pixelFormat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fontFb.width       = UPDATER_FB_WIDTH;
	fontFb.height      = UPDATER_FB_HEIGHT;
	return sceDbgFontFlush(&fontFb);
}

static void present_active_fb(void)
{
	SceDisplayFrameBuf dispFb;

	dispFb.size        = sizeof(dispFb);
	dispFb.base        = s_activeFb;
	dispFb.pitch       = UPDATER_FB_PITCH;
	dispFb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	dispFb.width       = UPDATER_FB_WIDTH;
	dispFb.height      = UPDATER_FB_HEIGHT;

	sceDisplaySetFrameBuf(&dispFb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	sceDisplayWaitVblankStart();
}

void pdUpdaterDispSetVersion(const char *verStr)
{
	if (verStr != SCE_NULL) {
		strncpy(s_versionStr, verStr, sizeof(s_versionStr) - 1);
		s_versionStr[sizeof(s_versionStr) - 1] = '\0';
	}
}

void pdUpdaterDispSetTitle(const char *titleStr)
{
	if (titleStr != SCE_NULL) {
		strncpy(s_titleStr, titleStr, 256);
		s_titleStr[256] = '\0';
	}
}

void pdUpdaterDispAppendPath(const char *pathStr)
{
	SceSize len;

	if (pathStr == SCE_NULL)
		return;
	len = (SceSize)strlen(s_titleStr);
	if (len + 2u < sizeof(s_titleStr)) {
		s_titleStr[len]     = '\n';
		s_titleStr[len + 1] = '\0';
		strncat(s_titleStr, pathStr, 256);
	}
}

int pdUpdaterDispInit(void)
{
	int i;
	void *opt = SCE_NULL;
	int ret;

	for (i = 0; i < 2; ++i) {
		void *base = SCE_NULL;
		SceUID uid = sceKernelAllocMemBlock("FrameBuffer",
		                                    SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
		                                    UPDATER_FB_ALLOC_SIZE, SCE_NULL);
		s_fbUid[i] = uid;
		if (uid < 0) {
			printf("[ERROR] sceKernelAllocMemBlock(): 0x%08X\n", uid);
		} else {
			int r = sceKernelGetMemBlockBase(uid, &base);
			if (r < 0) {
				printf("[ERROR] sceKernelGetMemBlockBase(): ret: %x\n", r);
				base = SCE_NULL;
			}
		}
		s_fbBase[i] = base;
		clear_framebuffer(base);
	}

	ret = sceDbgFontInit(&opt);
	s_dispInitialized = 1;
	return ret;
}

int pdUpdaterDispTerm(void)
{
	int ret;

	if (s_dispInitialized == 0)
		return 0;

	ret = sceDbgFontTerm();
	if (ret >= 0) {
		if (s_fbBase[0] != SCE_NULL)
			memset(s_fbBase[0], 0, UPDATER_FB_CLEAR_END);
		if (s_fbUid[0] >= 0)
			sceKernelFreeMemBlock(s_fbUid[0]);
		if (s_fbBase[1] != SCE_NULL)
			memset(s_fbBase[1], 0, UPDATER_FB_CLEAR_END);
		if (s_fbUid[1] >= 0)
			sceKernelFreeMemBlock(s_fbUid[1]);
	}

	s_dispInitialized = 0;
	return ret;
}

int pdUpdaterDispUpdatePercent(int unused, int percent)
{
	int ret;
	(void)unused;

	if (s_dispInitialized == 0)
		return UPDATER_ERR_NOT_INIT;

	s_progressPercent = percent;
	ret = render_progress_frame();
	present_active_fb();
	return ret;
}

int pdUpdaterDispSetProgress(int flags, const char *message)
{
	int ret;

	if (s_dispInitialized == 0)
		return UPDATER_ERR_NOT_INIT;

	clear_framebuffer(s_fbBase[s_frameIndex++ & 1]);
	s_progressFlag    = flags & 0x7FFFFFFF;
	s_progressMsg     = (message != SCE_NULL) ? message : "";
	s_progressPercent = 0;

	ret = render_progress_frame();
	present_active_fb();
	return ret;
}

int pdUpdaterDispSetError(int errorCode, const char *message, int detailCode)
{
	UpdaterDbgFontFb fontFb;
	char lineBuf[64];
	int ret;

	if (s_dispInitialized == 0)
		return UPDATER_ERR_NOT_INIT;

	clear_framebuffer(s_fbBase[s_frameIndex++ & 1]);
	clear_framebuffer(s_fbBase[s_frameIndex++ & 1]);

	s_lastError  = errorCode;
	s_lastDetail = detailCode;
	s_errorMsg   = (message != SCE_NULL) ? message : "";

	sceDbgFontPrint(30,  30,  0xFFFFFFFFu, s_titleStr);
	sceDbgFontPrint(330, 30,  0x080C00C0u, s_versionStr);
	sceDbgFontPrint(30,  235, 0xFFFFFFFFu, "SCE CONFIDENTIAL\n");
	sceDbgFontPrint(30,  250, 0xFFFFFFFFu, "Copyright(C) 2010-2011 Sony Computer Entertainment Inc.\n");
	snprintf(lineBuf, sizeof(lineBuf), "error code = %08x (%08x)", s_lastError, s_lastDetail);
	sceDbgFontPrint(90,  85,  0x80C000C0u, lineBuf);
	sceDbgFontPrint(90,  105, 0x80C000C0u, s_errorMsg);

	s_activeFb         = s_fbBase[s_frameIndex++ & 1];
	fontFb.base        = s_activeFb;
	fontFb.pitch       = UPDATER_FB_PITCH;
	fontFb.pixelFormat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fontFb.width       = UPDATER_FB_WIDTH;
	fontFb.height      = UPDATER_FB_HEIGHT;

	ret = sceDbgFontFlush(&fontFb);
	present_active_fb();
	return ret;
}

int pdUpdaterDispSetMessage(const char *footer, const char *header)
{
	int ret;

	if (s_dispInitialized == 0)
		return UPDATER_ERR_NOT_INIT;

	clear_framebuffer(s_fbBase[s_frameIndex++ & 1]);
	s_footerMsg = (footer != SCE_NULL) ? footer : "";
	s_headerMsg = (header != SCE_NULL) ? header : "";

	ret = render_message_frame();
	present_active_fb();
	return ret;
}
