/*
 * NGP/kermit/src/application/manufacturing_updater/display.c
 *
 * Self-contained 480x272 double-buffered CDRAM display UI using SceDbgFont
 * (0x81002244..0x8100262a in manu_updater_peri1.elf).
 */

#include "manufacturing_updater.h"

#define DISP_WIDTH    480
#define DISP_HEIGHT   272
#define DISP_PITCH    512
#define DISP_FB_SIZE  0x100000u

#ifdef MANU_UPDATER_INTERACTIVE_UI
static const char *s_errorDesc = "Unknown Error";   /* 0x81021018 */
#endif
static const char *s_statusDesc = "no description"; /* 0x81022018 / 0x8102101c */
static char        s_progressBar[48];
static SceUInt32   s_fbIndex = 0;
static int         s_progressPct = 0;
static SceUID      s_fbUid[2] = { 0, 0 };
#ifdef MANU_UPDATER_INTERACTIVE_UI
static int         s_detailErrorCode = 0;
#endif
static SceUInt64   s_currentPhase = 0;
#ifdef MANU_UPDATER_INTERACTIVE_UI
static int         s_errorCode = 0;
#endif
static int         s_dispInited = 0;
static void       *s_currentFb = SCE_NULL;
static void       *s_fbBase[2] = { SCE_NULL, SCE_NULL };

static void clear_framebuffer(void *base)
{
	SceUInt8 *row = (SceUInt8 *)base;
	int y;
	int x;

	for (y = 0; y < DISP_HEIGHT; y++) {
		SceUInt32 *px = (SceUInt32 *)row;
		for (x = 0; x < DISP_WIDTH; x++)
			px[x] = 0u;
		row += DISP_PITCH * 4;
	}
}

/* 0x81002244 */
int disp_draw(void)
{
	SceDbgFontFrameBufInfo fbInfo;
	int dots;

	clear_framebuffer(s_fbBase[s_fbIndex++ & 1u]);

	s_progressBar[0] = '\0';
	if (s_progressPct > 0) {
		dots = (38 * s_progressPct) / 100;
		if (dots >= 38)
			dots = 38;
		sceClibMemset(s_progressBar, '.', (SceSize)dots);
		s_progressBar[dots] = '\0';
	}

	sceDbgFontPrint(30, 30, 0xFFFFFFFFu, "Manufacutring Updater");
	sceDbgFontPrint(330, 30, 0x080C00C0u, g_pupVersionText);
	sceDbgFontPrint(30, 235, 0xFFFFFFFFu, "SCE CONFIDENTIAL\n");
	sceDbgFontPrint(30, 250, 0xFFFFFFFFu, "Copyright(C) 2010-2012 Sony Computer Entertainment Inc.\n");
	sceDbgFontPrint(90, 85, 0x80C000C0u, s_statusDesc);
	sceDbgFontPrint(90, 105, 0x80C000C0u, s_progressBar);

	s_currentFb = s_fbBase[s_fbIndex++ & 1u];
	sceClibMemset(&fbInfo, 0, sizeof(fbInfo));
	fbInfo.base = s_currentFb;
	fbInfo.pitch = DISP_PITCH;
	fbInfo.pixelFormat = SCE_DBGFONT_PIXELFORMAT_A8B8G8R8;
	fbInfo.width = DISP_WIDTH;
	fbInfo.height = DISP_HEIGHT;
	return sceDbgFontFlush(&fbInfo);
}

/* 0x810023bc */
int disp_flip(void)
{
	SceDisplayFrameBuf fb;

	sceClibMemset(&fb, 0, sizeof(fb));
	fb.size = sizeof(fb);
	fb.base = s_currentFb;
	fb.pitch = DISP_PITCH;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width = DISP_WIDTH;
	fb.height = DISP_HEIGHT;
	sceDisplaySetFrameBufInternal(0, 0, &fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	return sceDisplayWaitVblankStart();
}

/* 0x81002428 */
int disp_set_progress(int phase, int err, int percent)
{
	int ret = (int)0x80182800u;

	(void)phase;
	(void)err;
	if (s_dispInited != 0) {
		s_progressPct = percent;
		ret = disp_draw();
		disp_flip();
	}
	return ret;
}

/* 0x81002458 */
int disp_set_status(int phase, int err, const char *desc)
{
	int ret = (int)0x80182800u;

	(void)err;
	if (s_dispInited != 0) {
		clear_framebuffer(s_fbBase[s_fbIndex++ & 1u]);
		s_statusDesc = desc;
		s_currentPhase = (SceUInt64)(phase & 0x7FFFFFFF);
		s_progressPct = 0;
		ret = disp_draw();
		disp_flip();
	}
	return ret;
}

#ifdef MANU_UPDATER_INTERACTIVE_UI
/* 0x810027e8 (peri2) / 0x810022a8 (w_proc_id) */
int disp_draw_error(int err, const char *desc, int detailErr)
{
	SceDbgFontFrameBufInfo fbInfo;
	char errLine[64];
	int ret;

	if (s_dispInited == 0)
		return (int)0x80182800u;

	clear_framebuffer(s_fbBase[s_fbIndex++ & 1u]);
	clear_framebuffer(s_fbBase[s_fbIndex++ & 1u]);

	s_errorDesc = desc;
	s_errorCode = err;
	s_detailErrorCode = detailErr;

	sceDbgFontPrint(30, 30, 0xFFFFFFFFu, "Manufacutring Updater");
	sceDbgFontPrint(330, 30, 0x080C00C0u, g_pupVersionText);
	sceDbgFontPrint(30, 235, 0xFFFFFFFFu, "SCE CONFIDENTIAL\n");
	sceDbgFontPrint(30, 250, 0xFFFFFFFFu, "Copyright(C) 2010-2011 Sony Computer Entertainment Inc.\n");
	sceClibSnprintf(errLine, sizeof(errLine), "error code = %08x (%08x)",
	                s_errorCode, s_detailErrorCode);
	sceDbgFontPrint(90, 85, 0x80C000C0u, errLine);
	sceDbgFontPrint(90, 105, 0x80C000C0u, s_errorDesc);

	s_currentFb = s_fbBase[s_fbIndex++ & 1u];
	sceClibMemset(&fbInfo, 0, sizeof(fbInfo));
	fbInfo.base = s_currentFb;
	fbInfo.pitch = DISP_PITCH;
	fbInfo.pixelFormat = SCE_DBGFONT_PIXELFORMAT_A8B8G8R8;
	fbInfo.width = DISP_WIDTH;
	fbInfo.height = DISP_HEIGHT;
	ret = sceDbgFontFlush(&fbInfo);
	disp_flip();
	return ret;
}
#endif

/* 0x810024f8 */
int disp_init(void)
{
	SceDbgFontConfig cfg;
	int i;
	int ret;

	for (i = 0; i < 2; i++) {
		void *base = SCE_NULL;
		SceUID uid = sceKernelAllocMemBlock("FrameBuffer",
		                                    SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
		                                    DISP_FB_SIZE, SCE_NULL);
		s_fbUid[i] = uid;
		if (uid < 0) {
			sceClibPrintf("[ERROR] sceKernelAllocMemBlock(): 0x%08X\n", uid);
			base = SCE_NULL;
		} else {
			int baseRet = sceKernelGetMemBlockBase(uid, &base);
			if (baseRet < 0) {
				sceClibPrintf("[ERROR] sceKernelGetMemBlockBase(): ret: %x\n", baseRet);
				base = SCE_NULL;
			}
		}
		s_fbBase[i] = base;
		clear_framebuffer(base);
	}

	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.fontSize = SCE_DBGFONT_FONTSIZE_DEFAULT;
	ret = sceDbgFontInit(&cfg);
	s_dispInited = 1;
	return ret;
}

/* 0x810025d4 */
int disp_term(void)
{
	int ret;

	if (s_dispInited == 0)
		return 0;

	ret = sceDbgFontExit();
	if (ret >= 0) {
		sceClibMemset(s_fbBase[0], 0, 0x88000u);
		sceKernelFreeMemBlock(s_fbUid[0]);
		sceClibMemset(s_fbBase[1], 0, 0x88000u);
		sceKernelFreeMemBlock(s_fbUid[1]);
	}
	s_dispInited = 0;
	return ret;
}
