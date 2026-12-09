/*
 * NGP/kermit/src/application/factTest/touchTest.c
 *
 * Touch panel diagnostic tests & Jig command handlers for Sony's SDK 4.00
 * PlayStation Vita factory test application.
 */

#include "factTest.h"

#define TOUCH_ERR_INVALID_ARG       ((int)0x80EE8401)
#define TOUCH_ERR_CANCELED          ((int)0x80EE8402)
#define TOUCH_ERR_UNSUPPORTED       ((int)0x80EE8472)
#define TOUCH_ERR_BUSY_MULTI        ((int)0x80EE84E0)
#define TOUCH_ERR_FAIL_MULTI        ((int)0x80EE84E1)
#define TOUCH_ERR_ALREADY_STARTED   ((int)0x80EE84E2)
#define TOUCH_ERR_INVALID_PORT      ((int)0x80EE84E3)
#define TOUCH_ERR_NOMEM             ((int)0x80EE84E4)
#define TOUCH_ERR_CONFIG_PARAM      ((int)0x80EE84E5)
#define TOUCH_ERR_INT_PIN_FAIL      ((int)0x80EE84E6)
#define TOUCH_ERR_NOMEM_SYS         ((int)0x8001000C)
#define TOUCH_ERR_NOT_STARTED       ((int)0x8001000B)
#define TOUCH_ERR_THREAD_NOT_FOUND  ((int)0x80010078)
#define TOUCH_ERR_DEV_INT_PIN       ((int)0x80EE640E)
#define TOUCH_RETRY_CODE            4

typedef struct TouchConfigArg {
	SceInt32  port;
	void     *buf;
	SceUInt32 size;
} TouchConfigArg;

typedef struct TouchJigArg {
	SceUInt32 portMask;
	SceInt32  reqCount;
	SceUInt8 *outBuf;
	SceUInt32 outBufMax;
	SceUInt32 outWritten;
} TouchJigArg;

typedef struct TouchSelfTest4Ctx {
	SceInt32 param0;
	SceInt32 param1;
	SceInt32 result;
	SceInt32 errCnt;
	SceInt32 param2;
} TouchSelfTest4Ctx;

typedef struct TouchRefDataCtx {
	SceInt32  port;
	void     *buf;
	SceInt32  maxItems;
	SceInt32  rows;
	SceInt32  cols;
	SceUInt32 mode;
} TouchRefDataCtx;

static SceTouchPanelInfo s_panelInfo[2];
static void             *s_fbBase[2];
static SceUInt32         s_fbIdx = 0;
static SceUInt16         s_devInfo[4];
static SceUInt32         s_dispWidth = 960;
static SceUInt32         s_dispHeight = 544;
static SceUInt32         s_dispPitch = 960;
static SceUInt32         s_configVer[2];

static SceUID            s_st4Mutex = -1;
static SceInt32          s_st4State = -1;
static SceUID            s_st4Thread = -1;
static TouchSelfTest4Ctx s_st4Ctx;

static SceUID            s_refMutex = -1;
static SceInt32          s_refState = -1;
static SceUID            s_refThread = -1;
static TouchRefDataCtx   s_refCtx;

static SceUID            s_jigEvt = -1;
static SceUID            s_jigCmdEvt = -1;
static SceUID            s_jigThread = -1;
static TouchJigArg       s_jigArg;

static SceUID            s_multiEvt = -1;
static SceUID            s_multiThread = -1;
static SceInt32          s_multiStatus = TOUCH_ERR_FAIL_MULTI;
static SceUInt32         s_multiPortArg = 0;

static SceUID            s_configThread = -1;
static TouchConfigArg    s_configArg;

static void             *s_firmBuf = SCE_NULL;
static SceUInt32         s_firmLoaded = 0;
static volatile SceInt32 s_touchTestStopFlag = 0;

static const SceInt32 s_frontGridX[19] = {
	39, 142, 244, 346, 449, 551, 653, 755, 858, 960,
	1062, 1165, 1267, 1369, 1471, 1574, 1676, 1778, 1881
};

static const SceInt32 s_frontGridY[11] = {
	18, 123, 228, 333, 439, 544, 649, 755, 860, 965, 1070
};

static int _clearTouchFb(void *fb)
{
	if (fb == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1697, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	memset(fb, 0, 4u * s_dispHeight * s_dispPitch);
	return 0;
}

static int _drawTouchCrosshairs(SceUInt32 port, const SceTouchData *data, const PdDrawSurface *surf)
{
	SceUInt32 color;
	SceUInt32 i;
	const SceTouchPanelInfo *panel;
	int ret;

	if (surf == SCE_NULL || data == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1339, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1344, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}

	color = (port == 1u) ? 0x000000FFu : 0x00FFFFFFu;
	if ((SceInt32)data->reportNum <= 0)
		return 0;

	panel = &s_panelInfo[port];
	for (i = 0; i < data->reportNum; ++i) {
		PdPoint p0, p1;
		SceInt32 maxX = (panel->maxAaX > 0) ? panel->maxAaX : 1920;
		SceInt32 maxY = (panel->maxAaY > 0) ? panel->maxAaY : 1088;
		SceInt32 cx = ((SceInt32)s_dispWidth * data->report[i].x) / maxX;
		SceInt32 cy = ((SceInt32)s_dispHeight * data->report[i].y) / maxY;
		SceInt32 half = 16 * ((SceInt32)(100u * s_dispWidth) / 9504);

		p0.x = cx - half;
		if (p0.x < 0)
			p0.x = 0;
		p0.y = cy;
		p1.x = cx + half;
		p1.y = cy;
		ret = pdLibDrawLine(surf, &p0, &p1, color);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1366, ret);
			return ret;
		}

		p0.x = cx;
		p0.y = cy - half;
		if (p0.y < 0)
			p0.y = 0;
		p1.x = cx;
		p1.y = cy + half;
		ret = pdLibDrawLine(surf, &p0, &p1, color);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1379, ret);
			return ret;
		}
	}
	return 0;
}

static int _touchConfigTestThread(SceSize args, void *argp)
{
	const TouchConfigArg *cfg = (const TouchConfigArg *)argp;
	const char *title;
	int status = 0;
	int ret;

	if (args != sizeof(TouchConfigArg) || cfg == SCE_NULL) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1974, ret);
	} else {
		pdDbgPrint("%s:%d: debug: [%s] port=%d\n", "touchTest.c", 1980, "_touchConfigTestThread", cfg->port);
		if (cfg->port == 0) {
			title = "TPConfig(F)";
		} else if (cfg->port == 1) {
			title = "TPConfig(B)";
		} else {
			ret = TOUCH_ERR_INVALID_ARG;
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1987, ret);
			goto exit_thread;
		}

		pdTestDisplayMessage(title, "config updating...");
		ret = pdLibTouchDevUpdateConfig((SceUInt8)cfg->port, cfg->buf, cfg->size, &status);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: [ch=%d] ret=0x%x\n", "touchTest.c", 1994, cfg->port, ret);
		} else {
			pdTestDisplayMessage(title, "config updating...done");
		}
	}

exit_thread:
	pdDbgPrint("%s:%d: debug: %s() Exit ret=0x%08x\n", "touchTest.c", 1999, "_touchConfigTestThread", ret);
	sceKernelExitDeleteThread(ret);
	return ret;
}

static int _touchFirmTestThread(SceSize args, void *argp)
{
	const TouchConfigArg *cfg = (const TouchConfigArg *)argp;
	const char *title;
	int status = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n", "touchTest.c", 1832, "_touchFirmTestThread");
	if (args != sizeof(TouchConfigArg) || cfg == SCE_NULL) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1835, ret);
	} else if (cfg->port != 0 && cfg->port != 1) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1848, ret);
	} else {
		title = (cfg->port == 0) ? "TP FWupdate(F)" : "TP FWupdate(B)";
		pdTestDisplayMessage(title, "FW updating...");
		ret = pdLibTouchUpdateFirm((SceUInt8)cfg->port, cfg->buf, cfg->size, &status);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: [ch:%d]:pdLibTouchUpdateFirm = 0x%08x\n",
			           "touchTest.c", 1856, cfg->port, ret);
	}

	pdDbgPrint("%s:%d: debug: %s() Exit ret=0x%08x\n", "touchTest.c", 1862, "_touchFirmTestThread", ret);
	sceKernelExitDeleteThread(ret);
	return ret;
}

static int _setSelftest4State(SceInt32 state)
{
	int ret = sceKernelLockMutex(s_st4Mutex, 1, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5814, ret);
		return ret;
	}
	s_st4State = state;
	ret = sceKernelUnlockMutex(s_st4Mutex, 1);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5822, ret);
	return ret;
}

static int _touchSelftest4ThreadMain(SceSize args, void *argp)
{
	int ret;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() called\n", "touchTest.c", 5750, "_touchSelftest4ThreadMain");
	ret = _setSelftest4State(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5758, ret);
	} else {
		ret = pdLibTouchDevExecSelfTest4(0, &s_st4Ctx.result, s_st4Ctx.param0,
		                                 s_st4Ctx.param1, &s_st4Ctx.errCnt, s_st4Ctx.param2);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5771, ret);
		} else {
			ret = _setSelftest4State(0);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5778, ret);
		}
	}
	pdDbgPrint("%s:%d: debug: %s() Exit ret=0x%08x\n", "touchTest.c", 5783, "_touchSelftest4ThreadMain", ret);
	sceKernelExitThread(ret);
	return ret;
}

static int _setRefDataState(SceInt32 state)
{
	int ret = sceKernelLockMutex(s_refMutex, 1, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6190, ret);
		return ret;
	}
	s_refState = state;
	ret = sceKernelUnlockMutex(s_refMutex, 1);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6198, ret);
	return ret;
}

static int _getRefDataState(SceInt32 *outState)
{
	int ret;

	if (outState == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6230, TOUCH_ERR_INVALID_PORT);
		return TOUCH_ERR_INVALID_PORT;
	}
	if (s_refMutex < 0) {
		*outState = -1;
		return 0;
	}
	ret = sceKernelLockMutex(s_refMutex, 1, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6242, ret);
		return ret;
	}
	*outState = s_refState;
	ret = sceKernelUnlockMutex(s_refMutex, 1);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6250, ret);
	return ret;
}

static int _touchGetReferenceDataThreadMain(SceSize args, void *argp)
{
	int ret;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() called\n", "touchTest.c", 6121, "_touchGetReferenceDataThreadMain");
	ret = _setRefDataState(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6131, ret);
	} else {
		ret = pdLibTouchDevGetReferenceData((SceUInt8)s_refCtx.port, (SceUInt8)s_refCtx.mode,
		                                    s_refCtx.buf, s_refCtx.maxItems,
		                                    &s_refCtx.rows, &s_refCtx.cols);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6143, ret);
		} else {
			ret = _setRefDataState(0);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 6150, ret);
		}
	}
	pdDbgPrint("%s:%d: debug: %s() Exit ret=0x%08x\n", "touchTest.c", 6159, "_touchGetReferenceDataThreadMain", ret);
	sceKernelExitThread(ret);
	return ret;
}

static int _touchGetRefDataStart(SceInt32 port, SceUInt8 mode)
{
	void *buf;
	SceUID uid;
	int ret;

	if (s_refMutex >= 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5914, TOUCH_ERR_ALREADY_STARTED);
		return TOUCH_ERR_ALREADY_STARTED;
	}
	if (s_refThread >= 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5919, TOUCH_ERR_ALREADY_STARTED);
		return TOUCH_ERR_ALREADY_STARTED;
	}
	buf = malloc(0x370u);
	if (buf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5927, TOUCH_ERR_NOMEM);
		return TOUCH_ERR_NOMEM;
	}

	s_refCtx.port = port;
	s_refCtx.mode = mode;
	s_refCtx.buf = buf;
	s_refCtx.maxItems = 440;
	s_refCtx.rows = 0;
	s_refCtx.cols = 0;

	uid = sceKernelCreateMutex("touchGetRefDataMutex", 0, 0, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5944, uid);
		return uid;
	}
	s_refMutex = uid;

	ret = _setRefDataState(-1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5952, ret);
		return ret;
	}

	uid = sceKernelCreateThread("TouchGetReferenceDataThread", _touchGetReferenceDataThreadMain,
	                            FACT_THREAD_PRIO_LOW, 0x40000u, 0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5965, uid);
		return uid;
	}
	s_refThread = uid;

	ret = sceKernelStartThread(uid, 0, SCE_NULL);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5973, ret);
	return ret;
}

static int _touchGetRefDataEnd(void *outBuf, SceInt32 *outRows, SceInt32 *outCols)
{
	int stat = 0;
	SceUInt32 timeout = 15000000u;
	int ret = 0;

	if (outBuf == SCE_NULL || outRows == SCE_NULL || outCols == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 6018, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}

	if (s_refThread >= 0) {
		int res = sceKernelWaitThreadEnd(s_refThread, &stat, &timeout);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 6027, res);
			ret = res;
		}
		res = sceKernelDeleteThread(s_refThread);
		if (res < 0) {
			if (ret == 0)
				ret = res;
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 6036, res);
		} else {
			s_refThread = -1;
		}
		if (stat == 0) {
			SceSize bytes = (SceSize)(2 * s_refCtx.rows * s_refCtx.cols);
			if (bytes > 0x1B8u) {
				pdDbgPrint("%s:%d: error: res=0x%08x\n", "touchTest.c", 6055, TOUCH_ERR_NOMEM);
			} else {
				memcpy(outBuf, s_refCtx.buf, bytes);
				*outRows = s_refCtx.rows;
				*outCols = s_refCtx.cols;
			}
		}
	}

	if (s_refMutex >= 0) {
		int res = _setRefDataState(-1);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "touchTest.c", 6068, res);
			if (ret == 0)
				ret = res;
		}
		res = sceKernelDeleteMutex(s_refMutex);
		if (res < 0) {
			if (ret == 0)
				ret = res;
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "touchTest.c", 6076, res);
		} else {
			s_refMutex = -1;
		}
	}

	if (s_refCtx.buf != SCE_NULL) {
		free(s_refCtx.buf);
		s_refCtx.buf = SCE_NULL;
	}

	return (stat < 0) ? stat : ret;
}

static int _packJigTouchReport(SceUInt8 *dst, const SceTouchData *src, SceUInt8 port)
{
	SceUInt32 i;
	SceUInt64 ts;

	if (dst == SCE_NULL || src == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 943, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}

	ts = src->timeStamp;
	dst[0] = (SceUInt8)(ts & 0xFFu);
	dst[1] = (SceUInt8)((ts >> 8) & 0xFFu);
	dst[2] = (SceUInt8)((ts >> 16) & 0xFFu);
	dst[3] = (SceUInt8)((ts >> 24) & 0xFFu);
	dst[4] = (SceUInt8)((ts >> 32) & 0xFFu);
	dst[5] = (SceUInt8)((ts >> 40) & 0xFFu);
	dst[6] = (SceUInt8)((ts >> 48) & 0xFFu);
	dst[7] = (SceUInt8)((ts >> 54) & 0xFFu);

	/* Latency bytes from first report's reserved field */
	dst[8]  = (SceUInt8)src->report[0].reserved[2];
	dst[9]  = (SceUInt8)src->report[0].reserved[3];
	dst[10] = (SceUInt8)src->report[0].reserved[0];
	dst[11] = (SceUInt8)src->report[0].reserved[1];
	dst[12] = 0;
	dst[13] = 0;
	dst[14] = port;
	dst[15] = (SceUInt8)src->reportNum;

	for (i = 0; i < 6u; ++i) {
		SceUInt8 *rp = &dst[16u + i * 8u];
		if (i < src->reportNum) {
			rp[0] = src->report[i].id;
			rp[1] = (SceUInt8)(src->report[i].x & 0xFF);
			rp[2] = (SceUInt8)((src->report[i].x >> 8) & 0xFF);
			rp[3] = (SceUInt8)(src->report[i].y & 0xFF);
			rp[4] = (SceUInt8)((src->report[i].y >> 8) & 0xFF);
			rp[5] = src->report[i].force;
			rp[6] = 0;
			rp[7] = 0;
		} else {
			memset(rp, 0, 8u);
		}
	}
	return 0;
}

static int _touchJigTestThreadMain(SceSize args, void *argp)
{
	const TouchJigArg *param = (const TouchJigArg *)argp;
	SceTouchData *touchBuf = SCE_NULL;
	PdDrawSurface surf;
	SceDisplayFrameBuf fbParam;
	SceCtrlData ctrl;
	SceUInt32 prevButtons = 0;
	SceUInt32 showTextMode = 0;
	SceInt32 needCnt[2] = { 0, 0 };
	SceInt32 gotCnt[2] = { 0, 0 };
	SceUInt8 *dstCursor = SCE_NULL;
	SceUInt32 dstRemain = 0;
	int ret = 0;

	pdDbgPrint("%s:%d: debug: %s() called\n", "touchTest.c", 2519, "_touchJigTestThreadMain");
	if (param == SCE_NULL) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2523, ret);
		goto cleanup_end;
	}
	if (args != sizeof(TouchJigArg)) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2527, ret);
		goto cleanup_end;
	}

	touchBuf = (SceTouchData *)malloc(sizeof(SceTouchData) * 64u * 2u);
	if (touchBuf == SCE_NULL) {
		ret = TOUCH_ERR_NOMEM_SYS;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2541, ret);
		goto cleanup_end;
	}
	memset(touchBuf, 0, sizeof(SceTouchData) * 64u * 2u);

	s_fbBase[0] = g_factFbParam[0].base;
	s_fbBase[1] = g_factFbParam[1].base;
	s_dispWidth = 960;
	s_dispHeight = 544;
	s_dispPitch = 960;
	surf.fb = s_fbBase[s_fbIdx];
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;

	_clearTouchFb(s_fbBase[0]);
	_clearTouchFb(s_fbBase[1]);
	memset(s_devInfo, 0, sizeof(s_devInfo));
	s_fbIdx = 0;

	ret = pdLibTouchDevGetDeviceInfo(s_devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2570, ret);
		goto cleanup_free;
	}

	if ((param->portMask & ~3u) != 0u) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2577, ret);
		goto cleanup_free;
	}

	{
		const char *title = (param->portMask == 3u) ? "TP Front/Back"
		                  : ((param->portMask & 2u) ? "TP Back" : "TP Front");
		pdTestDisplayStartTitle(title);
		pdTestStopSetFramebufThread();
	}

	ret = pdLibCtrlDevReadMulti(2, 0, &ctrl, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2604, ret);
		goto cleanup_free;
	}
	prevButtons = ctrl.buttons;

	for (;;) {
		SceUInt32 outBits = 0;
		SceUInt32 port;
		PdPoint p0, p1;

		ret = pdLibCtrlDevReadMulti(2, 0, &ctrl, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2619, ret);
			goto cleanup_free;
		}
		if ((ctrl.buttons & ~prevButtons & SCE_CTRL_LEFT) != 0u)
			showTextMode ^= 1u;

		ret = sceDisplayWaitVblankStart();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2636, ret);
			goto cleanup_free;
		}

		surf.fb = s_fbBase[s_fbIdx];
		ret = sceKernelPollEventFlag(s_jigEvt, 3u, 3u, &outBits);
		if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2649, ret);
			goto cleanup_free;
		}
		if ((outBits & 1u) != 0u) {
			ret = 0;
			goto cleanup_free;
		}
		if ((outBits & 2u) != 0u) {
			dstCursor = s_jigArg.outBuf;
			dstRemain = s_jigArg.outBufMax;
			if ((param->portMask & 1u) != 0u)
				needCnt[0] = s_jigArg.reqCount;
			if ((param->portMask & 2u) != 0u)
				needCnt[1] = s_jigArg.reqCount;
			s_jigArg.outWritten = 0;
		}

		ret = _clearTouchFb(s_fbBase[s_fbIdx]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2679, ret);
			goto cleanup_free;
		}

		for (port = 0; port < 2u; ++port) {
			SceTouchData *portData;
			int nRead;
			int i;
			SceUInt32 repCount;
			PdFontStyle style;
			PdPoint pt;
			char label[16];
			char verStr[16];
			char textBuf[128];
			SceUInt32 barColor;
			SceInt32 yBase, barOffY;

			if ((param->portMask & (1u << port)) == 0u)
				continue;

			portData = &touchBuf[port * 64u];
			nRead = pdLibTouchRead((SceUInt8)port, portData, 64);
			if (nRead < 0) {
				ret = nRead;
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2692, ret);
				goto cleanup_free;
			}

			if (needCnt[port] > 0 && nRead > 0) {
				for (i = nRead - 1; i >= 0; --i) {
					if (gotCnt[port] < needCnt[port]) {
						if (dstRemain < 64u) {
							ret = TOUCH_ERR_INVALID_ARG;
							pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2708, ret);
							goto cleanup_free;
						}
						ret = _packJigTouchReport(dstCursor, &portData[i], (SceUInt8)port);
						if (ret < 0) {
							pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2718, ret);
							goto cleanup_free;
						}
						dstCursor += 64;
						gotCnt[port]++;
						s_jigArg.outWritten += 64u;
						dstRemain -= 64u;
					}
				}
			}

			if (showTextMode != 0u) {
				SceUInt16 latE2K, latTp2E;
				SceUInt32 r;
				style.sizeOrAlign = 1;
				style.fgColor = 0x00FFFFFFu;
				style.bgColor = 0;
				pt.x = (port != 0u) ? 490 : 10;
				pt.y = 50;
				snprintf(textBuf, sizeof(textBuf),
				         (port != 0u) ? "[BACK] status:0x%08x" : "[FRONT] status:0x%08x",
				         portData[0].status);
				pdLibFontDrawLeft(&surf, &pt, textBuf, &style);

				pt.y += 40;
				snprintf(textBuf, sizeof(textBuf), "timeStamp:%lld", (long long)portData[0].timeStamp);
				pdLibFontDrawLeft(&surf, &pt, textBuf, &style);

				latE2K  = (SceUInt16)((SceUInt8)portData[0].report[0].reserved[0] |
				                      ((SceUInt16)(SceUInt8)portData[0].report[0].reserved[1] << 8));
				latTp2E = (SceUInt16)((SceUInt8)portData[0].report[0].reserved[2] |
				                      ((SceUInt16)(SceUInt8)portData[0].report[0].reserved[3] << 8));
				pt.y += 20;
				snprintf(textBuf, sizeof(textBuf), "Latency(TP->E=E->K):%04x=%04x", latTp2E, latE2K);
				pdLibFontDrawLeft(&surf, &pt, textBuf, &style);

				pt.y += 20;
				snprintf(textBuf, sizeof(textBuf), "reportNum:%d", (int)portData[0].reportNum);
				pdLibFontDrawLeft(&surf, &pt, textBuf, &style);

				pt.y += 20;
				repCount = portData[0].reportNum;
				for (r = 0; r < repCount; ++r) {
					snprintf(textBuf, sizeof(textBuf), "id:%3d  f:%3d x:%4d y:%4d",
					         portData[0].report[r].id, portData[0].report[r].force,
					         portData[0].report[r].x, portData[0].report[r].y);
					pdLibFontDrawLeft(&surf, &pt, textBuf, &style);
					pt.y += 20;
				}
			} else {
				ret = _drawTouchCrosshairs(port, &portData[0], &surf);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2737, ret);
					goto cleanup_free;
				}
				repCount = portData[0].reportNum;
			}

			if (port != 0u) {
				yBase = 520;
				barOffY = 20;
				barColor = 0x000000FFu;
				strcpy(label, "REAR");
				snprintf(verStr, sizeof(verStr), "%04x%04x-%04x",
				         s_devInfo[2], s_devInfo[3], (unsigned int)s_configVer[1]);
			} else {
				yBase = 500;
				barOffY = 0;
				barColor = 0x00FFFFFFu;
				strcpy(label, "FRONT");
				snprintf(verStr, sizeof(verStr), "%04x%04x-%04x",
				         s_devInfo[0], s_devInfo[1], (unsigned int)s_configVer[0]);
			}

			style.sizeOrAlign = 1;
			style.fgColor = 0x00FFFFFFu;
			style.bgColor = 0;
			pdLibSetPoint(&pt, 5, 5);
			pdLibFontDrawLeft(&surf, &pt, "Touch Test", &style);

			style.fgColor = barColor;
			pdLibSetPoint(&pt, 100, yBase);
			pdLibFontDrawLeft(&surf, &pt, label, &style);
			pdLibSetPoint(&pt, 800, yBase);
			pdLibFontDrawLeft(&surf, &pt, verStr, &style);

			for (i = 0; i < 6; ++i) {
				SceInt32 bx = 200 + i * 100;
				SceInt32 by = 500 + barOffY;
				SceUInt32 c = ((SceUInt32)i < repCount) ? barColor : 0x00808080u;
				pdLibSetPoint(&p0, bx, by);
				pdLibSetPoint(&p1, bx + 80, by + 10);
				pdLibDrawRectFill(&surf, &p0, &p1, c);
			}
		}

		if (param->portMask == 1u) {
			if (needCnt[0] > 0 && needCnt[0] == gotCnt[0]) {
				ret = sceKernelSetEventFlag(s_jigCmdEvt, 4u);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2768, ret);
					goto cleanup_free;
				}
				needCnt[0] = 0;
				gotCnt[0] = 0;
			}
		} else if (param->portMask == 2u) {
			if (needCnt[1] > 0 && needCnt[1] == gotCnt[1]) {
				ret = sceKernelSetEventFlag(s_jigCmdEvt, 4u);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2783, ret);
					goto cleanup_free;
				}
				needCnt[1] = 0;
				gotCnt[1] = 0;
			}
		} else if (needCnt[0] > 0 && needCnt[1] > 0 &&
		           needCnt[0] == gotCnt[0] && needCnt[1] == gotCnt[1]) {
			ret = sceKernelSetEventFlag(s_jigCmdEvt, 4u);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2799, ret);
				goto cleanup_free;
			}
			needCnt[0] = 0;
			gotCnt[0] = 0;
			needCnt[1] = 0;
			gotCnt[1] = 0;
		}

		if ((s_fbIdx & 1u) != 0u) {
			p0.x = 20; p0.y = 510;
			p1.x = 20; p1.y = 530;
		} else {
			p0.x = 10; p0.y = 520;
			p1.x = 30; p1.y = 520;
		}
		ret = pdLibDrawLine(&surf, &p0, &p1, 0x00FFFFFFu);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1252, ret);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2812, ret);
			goto cleanup_free;
		}

		ret = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[s_fbIdx], 960, 0);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2820, ret);
			goto cleanup_free;
		}

		prevButtons = ctrl.buttons;
		s_fbIdx ^= 1u;
	}

cleanup_free:
	free(touchBuf);

cleanup_end:
	{
		PdFontStyle endStyle;
		PdPoint endPt;
		int dispRes;

		s_fbIdx = 0;
		_clearTouchFb(s_fbBase[0]);
		pdLibFontClearFb(s_fbBase[0]);
		surf.fb = s_fbBase[0];
		surf.height = 544;
		surf.width = 960;
		surf.pitch = 960;
		endStyle.sizeOrAlign = 1;
		endStyle.fgColor = 0x00FFFFFFu;
		endStyle.bgColor = 0;
		pdLibSetPoint(&endPt, 100, 520);
		pdLibFontDrawLeft(&surf, &endPt, "Touch Jig Test END", &endStyle);
		dispRes = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[0], 960, 0);
		if (dispRes < 0)
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 2850, dispRes);
		pdTestStartSetFramebufThread();
	}

	pdDbgPrint("%s:%d: debug: %s() Exit ret=0x%08x\n", "touchTest.c", 2860, "_touchJigTestThreadMain", ret);
	sceKernelExitThread(ret);
	return ret;
}

static int _touchFrontGridTest(void)
{
	SceTouchData touchData;
	SceCtrlData ctrl;
	SceDisplayFrameBuf fbParam;
	PdDrawSurface surf;
	SceUInt16 devInfo[4];
	int hitX[19];
	int hitY[11];
	SceUInt32 prevBtn = 0;
	int retryPress = 0;
	int i, ret;

	ret = pdTestDisplayStartTitleWithCtrl("Touch(FRONT)", 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3023, ret);
		goto done;
	}

	memset(&touchData, 0, sizeof(touchData));
	memset(hitX, 0, sizeof(hitX));
	memset(hitY, 0, sizeof(hitY));
	s_fbBase[0] = g_factFbParam[0].base;
	s_fbBase[1] = g_factFbParam[1].base;
	s_dispWidth = 960;
	s_dispHeight = 544;
	s_dispPitch = 960;

	if (pdLibTouchGetPanelInfo(0, &s_panelInfo[0], sizeof(SceTouchPanelInfo)) < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3040, 0);
		ret = 0;
		goto done;
	}

	ret = pdLibTouchDevGetDeviceInfo(devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3047, ret);
		goto done;
	}
	if (devInfo[0] != 0x800Au) {
		ret = TOUCH_ERR_INVALID_PORT;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3063, ret);
		goto done;
	}

	_clearTouchFb(s_fbBase[0]);
	_clearTouchFb(s_fbBase[1]);
	s_fbIdx = 0;
	surf.fb = s_fbBase[0];
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;

	/* Draw 19 vertical grid lines */
	for (i = 0; i < 19; ++i) {
		PdPoint p0, p1;
		SceInt32 maxX = (s_panelInfo[0].maxAaX > 0) ? s_panelInfo[0].maxAaX : 1920;
		SceInt32 sx = ((SceInt32)s_dispWidth * s_frontGridX[i]) / maxX;
		p0.x = sx; p0.y = 0;
		p1.x = sx; p1.y = (SceInt32)s_dispHeight - 1;
		ret = pdLibDrawLine(&surf, &p0, &p1, 0x000000FFu);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1651, ret);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3092, ret);
			goto done;
		}
	}

	/* Draw 11 horizontal grid lines */
	for (i = 0; i < 11; ++i) {
		PdPoint p0, p1;
		SceInt32 maxY = (s_panelInfo[0].maxAaY > 0) ? s_panelInfo[0].maxAaY : 1088;
		SceInt32 sy = ((SceInt32)s_dispHeight * s_frontGridY[i]) / maxY;
		p0.x = 0; p0.y = sy;
		p1.x = (SceInt32)s_dispWidth; p1.y = sy;
		ret = pdLibDrawLine(&surf, &p0, &p1, 0x000000FFu);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1664, ret);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3092, ret);
			goto done;
		}
	}

	ret = pdLibTouchSetSamplingState(0, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3099, ret);
		goto done;
	}
	pdTestStopSetFramebufThread();

	for (;;) {
		SceUInt32 edge;
		int allDone;

		ret = pdLibTouchRead(0, &touchData, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3112, ret);
			goto done;
		}
		ret = pdLibCtrlDevReadMulti(2, 0, &ctrl, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3119, ret);
			goto done;
		}
		edge = ctrl.buttons & ~prevBtn;
		prevBtn = ctrl.buttons;
		if ((edge & SCE_CTRL_CROSS) != 0u) {
			ret = TOUCH_ERR_CANCELED;
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3128, ret);
			goto done;
		}
		if ((edge & SCE_CTRL_LEFT) != 0u && ++retryPress == 5) {
			ret = TOUCH_RETRY_CODE;
			pdDbgPrint("%s:%d: error: RETRY ret=0x%08x\n", "touchTest.c", 3135, ret);
			goto done;
		}

		if (touchData.reportNum == 1u) {
			SceInt32 tx = touchData.report[0].x;
			SceInt32 ty = touchData.report[0].y;
			int xi = -1, yi = -1;

			for (i = 0; i < 19; ++i) {
				if ((SceUInt32)(s_frontGridX[i] - tx + 20) <= 40u) {
					PdPoint p0, p1;
					SceInt32 maxX = (s_panelInfo[0].maxAaX > 0) ? s_panelInfo[0].maxAaX : 1920;
					SceInt32 x0 = ((SceInt32)s_dispWidth * (s_frontGridX[i] - 20)) / maxX;
					SceInt32 x1 = ((SceInt32)s_dispWidth * (s_frontGridX[i] + 20)) / maxX;
					xi = i;
					p0.x = (x0 >= 0) ? x0 : 0;
					p0.y = 0;
					p1.x = (x1 < (SceInt32)s_dispWidth) ? x1 : ((SceInt32)s_dispWidth - 1);
					p1.y = (SceInt32)s_dispHeight - 1;
					ret = pdLibDrawRectFill(&surf, &p0, &p1, 0x00FFFFFFu);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1569, ret);
						pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3149, ret);
						goto done;
					}
					break;
				}
			}

			for (i = 0; i < 11; ++i) {
				if ((SceUInt32)(s_frontGridY[i] - ty + 20) <= 40u) {
					PdPoint p0, p1;
					SceInt32 maxY = (s_panelInfo[0].maxAaY > 0) ? s_panelInfo[0].maxAaY : 1088;
					SceInt32 y0 = ((SceInt32)s_dispHeight * (s_frontGridY[i] - 20)) / maxY;
					SceInt32 y1 = ((SceInt32)s_dispHeight * (s_frontGridY[i] + 20)) / maxY;
					yi = i;
					p0.x = 0;
					p0.y = (y0 >= 0) ? y0 : 0;
					p1.x = (SceInt32)s_dispWidth - 1;
					p1.y = (y1 < (SceInt32)s_dispHeight) ? y1 : ((SceInt32)s_dispHeight - 1);
					ret = pdLibDrawRectFill(&surf, &p0, &p1, 0x00FFFFFFu);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 1590, ret);
						pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3149, ret);
						goto done;
					}
					break;
				}
			}

			if (xi >= 0)
				hitX[xi] = 1;
			if (yi >= 0)
				hitY[yi] = 1;
		}

		if (touchData.reportNum <= 1u) {
			allDone = 1;
			for (i = 0; i < 19; ++i) {
				if (!hitX[i]) { allDone = 0; break; }
			}
			for (i = 0; allDone && i < 11; ++i) {
				if (!hitY[i]) { allDone = 0; break; }
			}
			if (allDone) {
				ret = 0;
				goto done;
			}
		}
	}

done:
	{
		int res;
		s_fbIdx = 0;
		_clearTouchFb(s_fbBase[0]);
		pdLibFontClearFb(s_fbBase[0]);
		res = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[0], 960, 0);
		if (res < 0)
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 3188, res);
		res = pdLibTouchSetSamplingState(0, 0);
		if (res < 0)
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 3195, res);
		pdTestStartSetFramebufThread();
	}
	return ret;
}

static int _touchMulti6PointHold(SceUInt32 port)
{
	SceTouchData curData, prevData;
	SceDisplayFrameBuf fbParam;
	PdDrawSurface surf;
	const SceTouchPanelInfo *panel;
	SceUInt32 holdStartUs;
	SceUInt32 elapsedUs = 0;
	int ret;

	surf.fb = s_fbBase[s_fbIdx];
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;

	if (port > 1u) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 670, TOUCH_ERR_INVALID_ARG);
		ret = TOUCH_ERR_INVALID_ARG;
		goto done;
	}

	_clearTouchFb(s_fbBase[0]);
	_clearTouchFb(s_fbBase[1]);
	memset(&prevData, 0, sizeof(prevData));

	ret = pdLibTouchSetSamplingState((SceUInt8)port, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 705, ret);
		goto done;
	}
	pdTestStopSetFramebufThread();

	panel = &s_panelInfo[port];
	holdStartUs = sceKernelGetProcessTimeLow();

	for (;;) {
		SceUInt32 outBits = 0;
		SceUInt32 drawUs = 0;
		SceInt32 unitX, unitY;
		PdFontStyle style;
		PdPoint pt, p0, p1;
		char msg[64];
		char ver[16];
		int i;

		ret = sceDisplayWaitVblankStart();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 721, ret);
			goto done;
		}
		ret = sceKernelPollEventFlag(s_multiEvt, 1u, 3u, &outBits);
		if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 731, ret);
			goto done;
		}
		if ((outBits & 1u) != 0u) {
			ret = TOUCH_ERR_CANCELED;
			goto done;
		}

		ret = _clearTouchFb(s_fbBase[s_fbIdx]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 755, ret);
			goto done;
		}

		ret = pdLibTouchRead((SceUInt8)port, &curData, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 761, ret);
			goto done;
		}

		if (curData.reportNum >= 6u) {
			if (curData.report[1].id == curData.report[0].id) {
				curData.reportNum = 0;
				elapsedUs = 0;
				holdStartUs = sceKernelGetProcessTimeLow();
			} else {
				int stable = 0;
				int hasLowerRight = 0;
				if (curData.reportNum == prevData.reportNum) {
					SceUInt32 r;
					stable = 1;
					for (r = 0; r < curData.reportNum; ++r) {
						int dx = curData.report[r].x - prevData.report[r].x;
						int dy = curData.report[r].y - prevData.report[r].y;
						if (dx < 0) dx = -dx;
						if (dy < 0) dy = -dy;
						if (curData.report[r].id != prevData.report[r].id || (dx + dy) > 3) {
							stable = 0;
							break;
						}
					}
				}
				for (i = 0; i < (int)curData.reportNum; ++i) {
					if (curData.report[i].x > panel->maxAaX / 2 &&
					    curData.report[i].y > panel->maxAaY / 2) {
						hasLowerRight = 1;
						break;
					}
				}
				if (stable && hasLowerRight) {
					elapsedUs = sceKernelGetProcessTimeLow() - holdStartUs;
					drawUs = (elapsedUs >= 1000000u) ? 1000000u : elapsedUs;
				} else {
					elapsedUs = 0;
					holdStartUs = sceKernelGetProcessTimeLow();
				}
			}
		} else {
			elapsedUs = 0;
			holdStartUs = sceKernelGetProcessTimeLow();
		}

		surf.fb = s_fbBase[s_fbIdx];
		unitX = (SceInt32)(100u * s_dispWidth) / 9504;
		unitY = (SceInt32)(100u * s_dispHeight) / 5386;

		style.sizeOrAlign = 0;
		style.fgColor = 0x00FFFFFFu;
		style.bgColor = 0;
		pdLibSetPoint(&pt, 6 * unitX, 6 * unitY);
		pdLibFontDrawLeft(&surf, &pt, (port != 0u) ? "REAR" : "FRONT", &style);

		pdLibSetPoint(&pt, 6 * unitX, 13 * unitY);
		sprintf(msg, "Touch and %d points and hold %d second(s).", 6, 1);
		style.sizeOrAlign = 1;
		pdLibFontDrawLeft(&surf, &pt, msg, &style);

		pdLibSetPoint(&pt, 65 * unitX, 6 * unitY);
		if (port != 0u)
			sprintf(ver, "%04x%04x", s_devInfo[2], s_devInfo[3]);
		else
			sprintf(ver, "%04x%04x", s_devInfo[0], s_devInfo[1]);
		pdLibFontDrawLeft(&surf, &pt, ver, &style);

		for (i = 0; i < 6; ++i) {
			PdPoint cp;
			SceUInt32 c = ((SceUInt32)i < curData.reportNum) ? 0x0000FFFFu : 0x00808080u;
			pdLibSetPoint(&cp, (10 + i * 5) * unitX, 20 * unitY);
			pdLibDrawCircleFill(&surf, &cp, 2 * unitX, c);
		}

		pdLibSetPoint(&p0, 20 * unitX, 1 * unitY);
		pdLibSetPoint(&p1, 60 * unitX, 3 * unitY);
		ret = pdLibDrawRectFill(&surf, &p0, &p1, 0x00808080u);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1747, ret);
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 850, ret);
			goto done;
		}
		if (drawUs != 0u) {
			SceInt32 barW = 40 * unitX;
			pdLibSetPoint(&p0, 20 * unitX, 1 * unitY);
			pdLibSetPoint(&p1, 20 * unitX + (SceInt32)((drawUs * (SceUInt32)barW) / 1000000u), 3 * unitY);
			ret = pdLibDrawRectFill(&surf, &p0, &p1, 0x000000FFu);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1763, ret);
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 850, ret);
				goto done;
			}
		}

		ret = _drawTouchCrosshairs(port, &curData, &surf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 857, ret);
			goto done;
		}
		if (elapsedUs >= 1000000u) {
			ret = 0;
			goto done;
		}

		memcpy(&prevData, &curData, sizeof(prevData));
		ret = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[s_fbIdx], 960, 0);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 874, ret);
			goto done;
		}
		s_fbIdx ^= 1u;
	}

done:
	{
		int res;
		s_fbIdx = 0;
		_clearTouchFb(s_fbBase[0]);
		pdLibFontClearFb(s_fbBase[0]);
		res = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[0], 960, 0);
		if (res < 0)
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 902, res);
		res = pdLibTouchSetSamplingState((SceUInt8)port, 0);
		if (res < 0)
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 908, res);
		pdTestStartSetFramebufThread();
	}
	return ret;
}

static int _touchMultiTestThread(SceSize args, void *argp)
{
	SceUInt32 port;
	const char *title;
	int ret = 0;

	if (args != sizeof(SceUInt32) || argp == SCE_NULL) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2160, ret);
		s_multiStatus = TOUCH_ERR_FAIL_MULTI;
		goto exit_thread;
	}

	port = *(const SceUInt32 *)argp;
	pdDbgPrint("%s:%d: debug: [%s] port=%d\n", "touchTest.c", 2166, "_touchMultiTestThread", port);

	s_fbBase[0] = g_factFbParam[0].base;
	s_fbBase[1] = g_factFbParam[1].base;
	s_dispWidth = 960;
	s_dispHeight = 544;
	s_dispPitch = 960;

	if (port == 0u || port == 1u) {
		title = (port == 0u) ? "TP Front" : "TP Back";
		pdTestDisplayStartTitle(title);
		memset(s_devInfo, 0, sizeof(s_devInfo));
		ret = pdLibTouchDevGetDeviceInfo(s_devInfo);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2189, ret);
			s_multiStatus = TOUCH_ERR_FAIL_MULTI;
			goto exit_thread;
		}
		if (pdLibTouchGetPanelInfo((SceUInt8)port, &s_panelInfo[port], sizeof(SceTouchPanelInfo)) < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2195, ret);
		} else {
			s_multiStatus = TOUCH_ERR_BUSY_MULTI;
			ret = _touchMulti6PointHold(port);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2209, ret);
				s_multiStatus = TOUCH_ERR_FAIL_MULTI;
				goto exit_thread;
			}
		}
	} else {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2180, 0);
	}

	if (ret == 0) {
		s_multiStatus = 0;
		title = (port == 0u) ? "TP Front" : ((port == 1u) ? "TP Back" : SCE_NULL);
		s_fbIdx = 0;
		_clearTouchFb(s_fbBase[0]);
		pdLibFontClearFb(s_fbBase[0]);
		pdTestDisplayMessage(title, "OK");
	} else {
		s_multiStatus = TOUCH_ERR_FAIL_MULTI;
	}

exit_thread:
	pdDbgPrint("%s:%d: debug: %s() Exit ret=0x%08x\n", "touchTest.c", 2239, "_touchMultiTestThread", ret);
	sceKernelExitThread(ret);
	return ret;
}

int pdTestTouchFrontGrid(void)
{
	int ret = _touchFrontGridTest();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3229, ret);
	else if (ret == TOUCH_RETRY_CODE)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3232, ret);
	return ret;
}

int pdTestTouchProbeTest(void)
{
	static const char *const s_portLabels[2] = { "Front", "Rear" };
	SceTouchData *buf = SCE_NULL;
	SceDisplayFrameBuf fbParam;
	SceCtrlData ctrl;
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint titlePos[2] = { { 20, 20 }, { 20, 80 } };
	PdPoint okPos[2]    = { { 20, 40 }, { 20, 100 } };
	SceInt32 rangeL[2], rangeR[2];
	SceInt32 okFlag[2] = { 0, 0 };
	SceInt32 holding[2] = { 0, 0 };
	SceUInt32 holdStart[2] = { 0, 0 };
	SceUInt8 lastId[2] = { 0, 0 };
	SceUInt32 holdGoalUs;
	SceUInt32 prevBtn = 0;
	int cancelCnt = 0, retryCnt = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s(%d) called\n", "touchTest.c", 3300, "_pdTouchProbeTestFunc", 3);
	buf = (SceTouchData *)malloc(sizeof(SceTouchData) * 64u);
	if (buf == SCE_NULL) {
		ret = TOUCH_ERR_NOMEM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3313, ret);
		goto cleanup;
	}
	memset(buf, 0, sizeof(SceTouchData) * 64u);

	s_fbBase[0] = g_factFbParam[0].base;
	s_fbBase[1] = g_factFbParam[1].base;
	s_dispWidth = 960;
	s_dispHeight = 544;
	s_dispPitch = 960;
	_clearTouchFb(s_fbBase[0]);
	_clearTouchFb(s_fbBase[1]);
	s_fbIdx = 0;

	ret = pdLibTouchGetPanelInfo(0, &s_panelInfo[0], sizeof(SceTouchPanelInfo));
	if (ret < 0 || (ret = pdLibTouchGetPanelInfo(1, &s_panelInfo[1], sizeof(SceTouchPanelInfo))) < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3351, ret);
		goto cleanup;
	}

	surf.fb = s_fbBase[s_fbIdx];
	surf.height = s_dispHeight;
	surf.width = s_dispWidth;
	surf.pitch = s_dispPitch;
	style.sizeOrAlign = 1;
	style.fgColor = 0x00FFFFFFu;
	style.bgColor = 0;

	if (g_factInfo.tp_probe_range_left_front == -1) {
		ret = TOUCH_ERR_CONFIG_PARAM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3370, ret);
		goto cleanup;
	}
	if (g_factInfo.tp_probe_range_right_front == -1) {
		ret = TOUCH_ERR_CONFIG_PARAM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3375, ret);
		goto cleanup;
	}
	if (g_factInfo.tp_probe_range_left_rear == -1) {
		ret = TOUCH_ERR_CONFIG_PARAM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3380, ret);
		goto cleanup;
	}
	if (g_factInfo.tp_probe_range_right_rear == -1) {
		ret = TOUCH_ERR_CONFIG_PARAM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3385, ret);
		goto cleanup;
	}
	if (g_factInfo.tp_probe_time == -1) {
		ret = TOUCH_ERR_CONFIG_PARAM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3390, ret);
		goto cleanup;
	}

	rangeL[0] = g_factInfo.tp_probe_range_left_front;
	rangeR[0] = g_factInfo.tp_probe_range_right_front;
	rangeL[1] = g_factInfo.tp_probe_range_left_rear;
	rangeR[1] = g_factInfo.tp_probe_range_right_rear;

	if (rangeL[0] >= rangeR[0] || rangeL[1] >= rangeR[1] ||
	    rangeR[0] > s_panelInfo[0].maxAaX || rangeR[1] > s_panelInfo[1].maxAaX ||
	    g_factInfo.tp_probe_time <= 0) {
		ret = TOUCH_ERR_CONFIG_PARAM;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3428, ret);
		goto cleanup;
	}

	ret = pdLibTouchSetSamplingState(0, 1);
	if (ret < 0 || (ret = pdLibTouchSetSamplingState(1, 1)) < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3438, ret);
		goto cleanup;
	}

	pdTestStopSetFramebufThread();
	holdGoalUs = (SceUInt32)(1000 * g_factInfo.tp_probe_time);

	for (;;) {
		PdPoint p0, p1;
		int port;
		SceUInt32 edge;

		ret = sceDisplayWaitVblankStart();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3453, ret);
			break;
		}
		ret = _clearTouchFb(s_fbBase[s_fbIdx]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3459, ret);
			break;
		}
		pdLibFontClearFb(s_fbBase[s_fbIdx]);

		p0.x = rangeL[0] >> 1; p0.y = 0;
		p1.x = p0.x + 5;       p1.y = (SceInt32)s_dispHeight;
		ret = pdLibDrawRectFill(&surf, &p0, &p1, 0x00FFFFFFu);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3474, ret);
			break;
		}
		p1.x = rangeR[0] >> 1; p0.y = 0;
		p0.x = p1.x - 5;       p1.y = (SceInt32)s_dispHeight;
		ret = pdLibDrawRectFill(&surf, &p0, &p1, 0x00FFFFFFu);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3482, ret);
			break;
		}

		for (port = 0; port < 2; ++port) {
			int nRead, i;
			SceUInt32 r;

			style.fgColor = 0x00FFFFFFu;
			pdLibFontDraw(&surf, &titlePos[port], s_portLabels[port], &style);

			nRead = pdLibTouchRead((SceUInt8)port, buf, 64);
			if (nRead < 0) {
				ret = nRead;
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3499, ret);
				goto cleanup;
			}
			for (i = 0; i < nRead; ++i) {
				for (r = 0; r < buf[i].reportNum; ++r) {
					pdDbgPrint("time:%lld id:%3d x:%4d y:%4d\n",
					           (long long)buf[i].timeStamp, buf[i].report[r].id,
					           buf[i].report[r].x, buf[i].report[r].y);
				}
			}

			ret = _drawTouchCrosshairs((SceUInt32)port, &buf[0], &surf);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3515, ret);
				goto cleanup;
			}

			if (okFlag[port]) {
				style.fgColor = 0x0000FF00u;
				pdLibFontDraw(&surf, &okPos[port], "OK", &style);
			} else if (nRead > 0) {
				for (i = nRead - 1; i >= 0; --i) {
					if (buf[i].reportNum == 1u) {
						SceUInt8 curId = buf[i].report[0].id;
						if (lastId[port] == curId) {
							SceInt32 rx = buf[i].report[0].x;
							if (rx < rangeL[port] || rx > rangeR[port]) {
								holding[port] = 0;
							} else if (holding[port]) {
								if (sceKernelGetProcessTimeLow() - holdStart[port] >= holdGoalUs) {
									okFlag[port] = 1;
									pdDbgPrint("%s:%d: debug: port:%d OK\n", "touchTest.c", 3545, port);
								}
							} else {
								holdStart[port] = sceKernelGetProcessTimeLow();
								holding[port] = 1;
							}
						} else {
							holding[port] = 0;
						}
						lastId[port] = curId;
					} else {
						holding[port] = 0;
					}
				}
			}
		}

		ret = pdLibCtrlDevReadMulti(2, 0, &ctrl, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3582, ret);
			break;
		}
		edge = ctrl.buttons & ~prevBtn;
		prevBtn = ctrl.buttons;
		if ((edge & SCE_CTRL_CROSS) != 0u && ++cancelCnt == 5) {
			ret = TOUCH_ERR_CANCELED;
			pdDbgPrint("%s:%d: error: [Touch Probe Test] Cancel ret=0x%08x\n", "touchTest.c", 3594, ret);
			break;
		}
		if ((edge & SCE_CTRL_LEFT) != 0u && ++retryCnt == 5) {
			ret = TOUCH_RETRY_CODE;
			pdDbgPrint("%s:%d: error: [Touch Probe Test] retry ret=0x%08x\n", "touchTest.c", 3603, ret);
			break;
		}
		if (okFlag[0] && okFlag[1]) {
			ret = 0;
			pdDbgPrint("%s:%d: debug: TEST OK\n", "touchTest.c", 3617);
			break;
		}

		ret = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[s_fbIdx], 960, 0);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 3625, ret);
			break;
		}
		s_fbIdx ^= 1u;
		surf.fb = s_fbBase[s_fbIdx];
	}

cleanup:
	{
		int res;
		s_fbIdx = 0;
		_clearTouchFb(s_fbBase[0]);
		pdLibFontClearFb(s_fbBase[0]);
		res = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_fbBase[0], 960, 0);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 3644, res);
			if (ret == 0) ret = res;
		}
		res = pdLibTouchSetSamplingState(0, 0);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 3656, res);
			if (ret == 0) ret = res;
		}
		res = pdLibTouchSetSamplingState(1, 0);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 3656, res);
			if (ret == 0) ret = res;
		}
		if (buf != SCE_NULL)
			free(buf);
		pdTestStartSetFramebufThread();
	}

	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3709, ret);
	else if (ret == TOUCH_RETRY_CODE)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3712, ret);
	return ret;
}

/* =========================================================================
 * Jig Command Handlers (19 commands + error mapper)
 * ========================================================================= */

int pdTestTouchCmdGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 info[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 3741, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	ret = pdLibTouchDevGetDeviceInfo(info);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibTouchDevGetDeviceInfo ERROR! ret=0x%08x\n", "touchTest.c", 3747, ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(&prmBuf[4], info, sizeof(info));
	*prmLen = 8;
	return ret;
}

int pdTestTouchCmdConfigUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 inLen;
	SceUInt8 port;
	SceSize cfgLen;
	void *buf;
	SceUID thid;
	int stat = 0;
	SceUInt32 timeout = 300000000u;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 3791, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	inLen = *prmLen;
	if (inLen <= 5u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 3801, TOUCH_ERR_INVALID_ARG, (long)inLen);
		return TOUCH_ERR_INVALID_ARG;
	}
	port = prmBuf[0];
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 3808, TOUCH_ERR_INVALID_PORT, (long)inLen);
		return TOUCH_ERR_INVALID_PORT;
	}

	cfgLen = inLen - 5u;
	buf = malloc((cfgLen + 3u) & ~3u);
	if (buf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3818, TOUCH_ERR_NOMEM_SYS);
		return TOUCH_ERR_NOMEM_SYS;
	}
	memcpy(buf, &prmBuf[5], cfgLen);
	*prmLen = 0;

	thid = sceKernelCreateThread("touchConfigTestThread", _touchConfigTestThread,
	                             FACT_THREAD_PRIO_LOW, 0x40000u, 0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (thid < 0) {
		ret = thid;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1924, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3829, ret);
		free(buf);
		return ret;
	}
	s_configThread = thid;
	s_configArg.port = port;
	s_configArg.buf = buf;
	s_configArg.size = cfgLen;

	ret = sceKernelStartThread(thid, sizeof(s_configArg), &s_configArg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 1938, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3829, ret);
		free(buf);
		return ret;
	}

	if (s_configThread >= 0) {
		ret = sceKernelWaitThreadEnd(s_configThread, &stat, &timeout);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2044, ret);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3836, ret);
			free(buf);
			return ret;
		}
		s_configThread = -1;
	} else {
		ret = TOUCH_ERR_INVALID_ARG;
	}

	if (stat < 0) {
		ret = stat;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3836, ret);
	} else if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3836, ret);
	}
	free(buf);
	return ret;
}

int pdTestTouchCmdMultiStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 port;
	SceUID uid;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 3864, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 3872, TOUCH_ERR_INVALID_ARG, (long)*prmLen);
		return TOUCH_ERR_INVALID_ARG;
	}
	port = prmBuf[0];
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 3879, TOUCH_ERR_INVALID_PORT, (long)*prmLen);
		return TOUCH_ERR_INVALID_PORT;
	}
	*prmLen = 0;

	if (s_multiThread >= 0) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2090, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3888, ret);
		return ret;
	}

	uid = sceKernelCreateEventFlag("touchMultiTestEvt", 0, 0, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2099, uid);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3888, uid);
		return uid;
	}
	s_multiEvt = uid;

	uid = sceKernelCreateThread("touchMultiTestThread", _touchMultiTestThread,
	                            FACT_THREAD_PRIO_LOW, 0x40000u, 0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2113, uid);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3888, uid);
		return uid;
	}
	s_multiPortArg = port;
	s_multiThread = uid;

	ret = sceKernelStartThread(uid, sizeof(s_multiPortArg), &s_multiPortArg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2125, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3888, ret);
	}
	return ret;
}

int pdTestTouchCmdMultiStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int stat = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 3912, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 3919, TOUCH_ERR_INVALID_ARG, (long)*prmLen);
		return TOUCH_ERR_INVALID_ARG;
	}

	if (s_multiThread < 0) {
		ret = TOUCH_ERR_THREAD_NOT_FOUND;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2281, ret);
	} else {
		ret = sceKernelSetEventFlag(s_multiEvt, 1u);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2289, ret);
		} else {
			ret = sceKernelWaitThreadEnd(s_multiThread, &stat, SCE_NULL);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2299, ret);
			} else {
				ret = sceKernelDeleteThread(s_multiThread);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2304, ret);
				} else {
					s_multiThread = -1;
					if (stat < 0)
						ret = stat;
				}
			}
		}
	}

	if (s_multiEvt >= 0) {
		int res = sceKernelDeleteEventFlag(s_multiEvt);
		if (res < 0)
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "touchTest.c", 2317, res);
		s_multiEvt = -1;
	}

	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 3926, ret);
	} else {
		s_multiThread = -1;
		s_multiStatus = TOUCH_ERR_FAIL_MULTI;
		*prmLen = 0;
	}
	return ret;
}

int pdTestTouchCmdMultiStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 3956, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 3963, TOUCH_ERR_INVALID_ARG, (long)*prmLen);
		return TOUCH_ERR_INVALID_ARG;
	}
	return s_multiStatus;
}

int pdTestTouchCmdFirmUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 totalSize, offset, chunkSize;
	SceUInt8 port;
	SceUInt32 timeout = 300000000u;
	int stat = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 3996, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen <= 3u) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 4008, ret, (long)*prmLen);
		*prmLen = 0;
		return ret;
	}
	port = prmBuf[0];
	if (port > 1u) {
		ret = TOUCH_ERR_INVALID_PORT;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 4015, ret, (long)*prmLen);
		*prmLen = 0;
		return ret;
	}

	totalSize = (SceUInt32)prmBuf[1] | ((SceUInt32)prmBuf[2] << 8) |
	            ((SceUInt32)prmBuf[3] << 16) | ((SceUInt32)prmBuf[4] << 24);
	offset    = (SceUInt32)prmBuf[5] | ((SceUInt32)prmBuf[6] << 8) |
	            ((SceUInt32)prmBuf[7] << 16) | ((SceUInt32)prmBuf[8] << 24);
	chunkSize = (SceUInt32)prmBuf[9] | ((SceUInt32)prmBuf[10] << 8) |
	            ((SceUInt32)prmBuf[11] << 16) | ((SceUInt32)prmBuf[12] << 24);

	if (offset == 0u) {
		if (s_firmBuf != SCE_NULL)
			free(s_firmBuf);
		s_firmBuf = malloc((totalSize + 3u) & ~3u);
		if (s_firmBuf == SCE_NULL) {
			ret = TOUCH_ERR_NOMEM_SYS;
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4043, ret);
			*prmLen = 0;
			return ret;
		}
		s_firmLoaded = 0;
	}

	memcpy((SceUInt8 *)s_firmBuf + offset, &prmBuf[13], chunkSize);
	s_firmLoaded += chunkSize;

	if (s_firmLoaded == totalSize) {
		SceUID thid = sceKernelCreateThread("touchFirmTestThread", _touchFirmTestThread,
		                                    FACT_THREAD_PRIO_LOW, 0x40000u, 0,
		                                    FACT_CPU_AFFINITY_ALL, SCE_NULL);
		if (thid < 0) {
			ret = thid;
			pdDbgPrint("%s:%d: error: sceKernelCreateThread = %d\n", "touchTest.c", 1793, ret);
		} else {
			TouchConfigArg arg;
			arg.port = port;
			arg.buf = s_firmBuf;
			arg.size = totalSize;
			ret = sceKernelStartThread(thid, sizeof(arg), &arg);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceKernelStartThread=0x%x\n", "touchTest.c", 1803, ret);
			} else {
				ret = sceKernelWaitThreadEnd(thid, &stat, &timeout);
				if (ret < 0)
					pdDbgPrint("%s:%d: error: sceKernelWaitThreadEnd=0x%x\n", "touchTest.c", 1809, ret);
				else if (stat < 0)
					ret = stat;
			}
		}
		if (s_firmBuf != SCE_NULL) {
			free(s_firmBuf);
			s_firmBuf = SCE_NULL;
		}
	} else {
		ret = 0;
	}

	*prmLen = 0;
	return ret;
}

int pdTestTouchCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "touchTest.c", 4087, TOUCH_ERR_INVALID_ARG);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 4094, TOUCH_ERR_INVALID_ARG, (long)*prmLen);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (prmBuf[0] > 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 4101, TOUCH_ERR_INVALID_PORT, (long)*prmLen);
		return TOUCH_ERR_INVALID_PORT;
	}
	pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4109, TOUCH_ERR_UNSUPPORTED);
	*prmLen = 0;
	return TOUCH_ERR_UNSUPPORTED;
}

int pdTestTouchCmdTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4139);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 4147, TOUCH_ERR_INVALID_ARG, (long)*prmLen);
		return TOUCH_ERR_INVALID_ARG;
	}
	g_factJigStopFlag = 1;
	*prmLen = 0;
	return 0;
}

int pdTestTouchCmdGetPanelInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceTouchPanelInfo info;
	SceUInt32 port;
	SceUInt8 *dst;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4182);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4189, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	dst = &prmBuf[4];
	for (port = 0; port < 2u; ++port) {
		ret = pdLibTouchGetPanelInfo((SceUInt8)port, &info, sizeof(info));
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchGetPanelInfo() ret=0x%08x\n", "touchTest.c", 4200, ret);
			*prmLen = 0;
			return ret;
		}
		memcpy(dst, &info, 18u);
		dst += 18;
	}
	*prmLen = 36u;
	return ret;
}

int pdTestTouchCmdJigStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUID uid;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4249);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4256, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	memset(&s_jigArg, 0, sizeof(s_jigArg));
	if (s_jigEvt >= 0) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4267, ret);
		goto done;
	}
	uid = sceKernelCreateEventFlag("touchJigTestEvt", 0, 0, SCE_NULL);
	if (uid < 0) {
		ret = uid;
		pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4272, ret);
		goto done;
	}
	s_jigEvt = uid;

	if (s_jigCmdEvt >= 0) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4280, ret);
		goto done;
	}
	uid = sceKernelCreateEventFlag("touchJigTestCmdEvt", 0, 0, SCE_NULL);
	if (uid < 0) {
		ret = uid;
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4285, ret);
		goto done;
	}
	s_jigCmdEvt = uid;
	s_jigArg.portMask = prmBuf[0];

	pdLibTouchSetJigMode(1);
	ret = sceTouchEnableTouchForce(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceTouchEnableTouchForce(FRONT) nResult=0x%08x\n", "touchTest.c", 4299, ret);
		goto done;
	}
	ret = sceTouchEnableTouchForce(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceTouchEnableTouchForce(BACK) nResult=0x%08x\n", "touchTest.c", 4304, ret);
		goto done;
	}

	if ((s_jigArg.portMask & 1u) != 0u) {
		ret = pdLibTouchGetPanelInfo(0, &s_panelInfo[0], sizeof(SceTouchPanelInfo));
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4313, ret); goto done; }
		s_configVer[0] = 0;
		ret = pdLibTouchDevGetConfigVersion(0, &s_configVer[0]);
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4321, ret); goto done; }
		ret = pdLibTouchSetSamplingState(0, 1);
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4327, ret); goto done; }
	}
	if ((s_jigArg.portMask & 2u) != 0u) {
		ret = pdLibTouchGetPanelInfo(1, &s_panelInfo[1], sizeof(SceTouchPanelInfo));
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4336, ret); goto done; }
		s_configVer[1] = 0;
		ret = pdLibTouchDevGetConfigVersion(1, &s_configVer[1]);
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4344, ret); goto done; }
		ret = pdLibTouchSetSamplingState(1, 1);
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4350, ret); goto done; }
	}

	if (s_jigThread >= 0) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2368, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4359, ret);
		goto done;
	}
	uid = sceKernelCreateThread("touchJigTestThreadMain", _touchJigTestThreadMain,
	                            FACT_THREAD_PRIO_LOW, 0x40000u, 0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (uid < 0) {
		ret = uid;
		pdDbgPrint("%s:%d: error: r\toet=0x%x\n", "touchTest.c", 2381, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4359, ret);
		goto done;
	}
	s_jigThread = uid;
	ret = sceKernelStartThread(uid, sizeof(s_jigArg), &s_jigArg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2389, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4359, ret);
	}

done:
	*prmLen = 0;
	return ret;
}

int pdTestTouchCmdJigStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int stat = 0;
	SceUInt32 timeout = 5000000u;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4384);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4391, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	if (s_jigThread < 0) {
		ret = TOUCH_ERR_THREAD_NOT_FOUND;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2432, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4399, ret);
		goto done;
	}
	ret = sceKernelSetEventFlag(s_jigEvt, 1u);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2440, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4399, ret);
		goto done;
	}
	ret = sceKernelWaitThreadEnd(s_jigThread, &stat, &timeout);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 2450, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4399, ret);
		goto done;
	}
	ret = sceKernelDeleteThread(s_jigThread);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2455, ret);
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4399, ret);
		goto done;
	}
	s_jigThread = -1;
	if (stat < 0) {
		ret = stat;
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4399, ret);
		goto done;
	}

	if (s_jigCmdEvt >= 0) {
		int res = sceKernelDeleteEventFlag(s_jigCmdEvt);
		if (res < 0) pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4407, res);
		s_jigCmdEvt = -1;
	}
	if (s_jigEvt >= 0) {
		int res = sceKernelDeleteEventFlag(s_jigEvt);
		if (res < 0) pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4415, res);
		s_jigEvt = -1;
	}

	if ((s_jigArg.portMask & 1u) != 0u) {
		ret = pdLibTouchSetSamplingState(0, 0);
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4424, ret); goto done; }
	}
	if ((s_jigArg.portMask & 2u) != 0u) {
		ret = pdLibTouchSetSamplingState(1, 0);
		if (ret < 0) { pdDbgPrint("%s:%d: error: nResult=0x%x\n", "touchTest.c", 4431, ret); goto done; }
	}

	pdLibTouchSetJigMode(0);
	ret = sceTouchDisableTouchForce(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceTouchDisableTouchForce(FRONT) nResult=0x%08x\n", "touchTest.c", 4442, ret);
	} else {
		ret = sceTouchDisableTouchForce(1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: sceTouchDisableTouchForce(BACK) nResult=0x%08x\n", "touchTest.c", 4447, ret);
	}

done:
	*prmLen = 0;
	return ret;
}

int pdTestTouchCmdJigGetData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 count;
	SceUInt32 outBits = 0;
	SceUInt32 timeout;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4479);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4486, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	if (s_jigThread < 0) {
		pdDbgPrint("%s:%d: error: not started\n", "touchTest.c", 4493);
		*prmLen = 0;
		return TOUCH_ERR_NOT_STARTED;
	}

	count = (SceUInt16)(prmBuf[0] | ((SceUInt16)prmBuf[1] << 8));
	s_jigArg.reqCount = count;
	s_jigArg.outBuf = &prmBuf[4];
	s_jigArg.outBufMax = 65532u;

	if ((SceUInt32)count * ((s_jigArg.portMask == 3u) ? 128u : 64u) > 65532u) {
		ret = TOUCH_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2905, ret);
	} else {
		timeout = 51000u * (SceUInt32)count;
		ret = sceKernelSetEventFlag(s_jigEvt, 2u);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2913, ret);
		} else {
			ret = sceKernelWaitEventFlag(s_jigCmdEvt, 4u, 3u, &outBits, &timeout);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 2925, ret);
			else
				outLen = s_jigArg.outWritten;
		}
	}

	*prmLen = outLen;
	return ret;
}

int pdTestTouchCmdExecSelfTest(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int stRes = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4535);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4542, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	sceKernelDelayThread(100000);
	ret = pdLibTouchDevExecSelfTest(prmBuf[0], &stRes);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibTouchDevExecSelfTest : ret=0x%08x\n", "touchTest.c", 4554, ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = (SceUInt8)stRes;
	*prmLen = 1u;
	return ret;
}

int pdTestTouchCmdExecSelfTest2(SceUInt8 *prmBuf, SceUInt32 *prmLen, int modeFlag)
{
	int stRes = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4590);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4597, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	ret = pdLibTouchDevExecSelfTest2(0, &stRes, modeFlag, 0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibTouchDevExecSelfTest2_new : ret=0x%08x\n", "touchTest.c", 4604, ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = (SceUInt8)stRes;
	*prmLen = 1u;
	return ret;
}

int pdTestTouchCmdSelfTest4Start(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUID uid;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4641);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 8u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4648, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	if (s_st4Mutex >= 0) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5579, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4666, ret);
		*prmLen = 0;
		return ret;
	}
	if (s_st4Thread >= 0) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5584, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4666, ret);
		*prmLen = 0;
		return ret;
	}

	memcpy(&s_st4Ctx.param0, &prmBuf[0], 4u);
	memcpy(&s_st4Ctx.param1, &prmBuf[4], 4u);
	s_st4Ctx.result = 0;
	s_st4Ctx.errCnt = 0;
	s_st4Ctx.param2 = 0;

	uid = sceKernelCreateMutex("touchSelftest4Mutex", 0, 0, SCE_NULL);
	if (uid < 0) {
		ret = uid;
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5599, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4666, ret);
		*prmLen = 0;
		return ret;
	}
	s_st4Mutex = uid;

	ret = _setSelftest4State(-1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5607, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4666, ret);
		*prmLen = 0;
		return ret;
	}

	uid = sceKernelCreateThread("TouchSelftest4Thread", _touchSelftest4ThreadMain,
	                            FACT_THREAD_PRIO_LOW, 0x40000u, 0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (uid < 0) {
		ret = uid;
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5620, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4666, ret);
		*prmLen = 0;
		return ret;
	}
	s_st4Thread = uid;

	ret = sceKernelStartThread(uid, 0, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "touchTest.c", 5628, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4666, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdTestTouchCmdSelfTest4State(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 state = -1;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4695);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4702, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	if (s_st4Mutex >= 0) {
		ret = sceKernelLockMutex(s_st4Mutex, 1, SCE_NULL);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5866, ret);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4710, ret);
			*prmLen = 0;
			return ret;
		}
		state = s_st4State;
		ret = sceKernelUnlockMutex(s_st4Mutex, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5874, ret);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4710, ret);
			*prmLen = 0;
			return ret;
		}
	}

	memcpy(&prmBuf[4], &state, 4u);
	*prmLen = 4u;
	return ret;
}

int pdTestTouchCmdSelfTest4Result(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int stat = 0;
	SceUInt32 timeout = 15000000u;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4746);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4753, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	if (s_st4Thread >= 0) {
		int res = sceKernelWaitThreadEnd(s_st4Thread, &stat, &timeout);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 5677, res);
			ret = res;
		}
		res = sceKernelDeleteThread(s_st4Thread);
		if (res < 0) {
			if (ret == 0) ret = res;
			pdDbgPrint("%s:%d: error: res=0x%x\n", "touchTest.c", 5686, res);
		} else {
			s_st4Thread = -1;
		}
	}

	if (s_st4Mutex >= 0) {
		int res = _setSelftest4State(-1);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "touchTest.c", 5701, res);
			if (ret == 0) ret = res;
		}
		res = sceKernelDeleteMutex(s_st4Mutex);
		if (res < 0) {
			if (ret == 0) ret = res;
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "touchTest.c", 5709, res);
		} else {
			s_st4Mutex = -1;
		}
	}

	if (stat < 0)
		ret = stat;
	if (ret != 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 4761, ret);
		*prmLen = 0;
		return ret;
	}

	prmBuf[4] = (SceUInt8)s_st4Ctx.result;
	memcpy(&prmBuf[5], &s_st4Ctx.errCnt, 4u);
	*prmLen = 5u;
	return 0;
}

int pdTestTouchCmdReadReg(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 port;
	SceUInt16 fromAddr, toAddr, addr;
	SceUInt32 outLen = 0;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4802);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 5u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4809, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	port = prmBuf[0];
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: Port Error : %d\n", "touchTest.c", 4817, port);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	fromAddr = (SceUInt16)(prmBuf[1] | ((SceUInt16)prmBuf[2] << 8));
	toAddr   = (SceUInt16)(prmBuf[3] | ((SceUInt16)prmBuf[4] << 8));
	if (fromAddr > toAddr) {
		pdDbgPrint("%s:%d: error: adrs Error : from(0x%04x) > To(0x%04x) \n",
		           "touchTest.c", 4831, fromAddr, toAddr);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	for (addr = fromAddr; ; ++addr) {
		SceUInt8 val = 0;
		ret = pdLibTouchDevReadReg(port, addr, &val);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchDevReadReg Error : nResult=0x%08x\n", "touchTest.c", 4842, ret);
			*prmLen = 0;
			return ret;
		}
		prmBuf[4u + outLen++] = val;
		if (addr == toAddr)
			break;
	}
	*prmLen = outLen;
	return ret;
}

int pdTestTouchCmdWriteReg(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 inLen, off;
	SceUInt8 port;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4880);
		return TOUCH_ERR_INVALID_ARG;
	}
	inLen = *prmLen;
	if (inLen <= 3u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4887, (long)inLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	if (((inLen - 1u) % 3u) != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4894, (long)inLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	port = prmBuf[0];
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: Port Error : %d\n", "touchTest.c", 4902, port);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	for (off = 1u; off < inLen; off += 3u) {
		SceUInt16 reg = (SceUInt16)(prmBuf[off] | ((SceUInt16)prmBuf[off + 1u] << 8));
		SceUInt8 val = prmBuf[off + 2u];
		ret = pdLibTouchDevWriteReg(port, reg, &val);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchDevWriteReg Error : nResult=0x%08x\n", "touchTest.c", 4914, ret);
			break;
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestTouchCmdResetPort(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 port;
	SceUInt8 state = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 4949);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 4956, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	port = prmBuf[0];
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: Port Error : %d\n", "touchTest.c", 4965, port);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	ret = pdLibTouchGetSamplingState(port, &state);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibTouchGetSamplingState Error : nResult=0x%08x\n", "touchTest.c", 4972, ret);
	} else if (state != 0u) {
		ret = TOUCH_ERR_ALREADY_STARTED;
		pdDbgPrint("%s:%d: error: Touch is busy nResult=0x%08x", "touchTest.c", 4978, ret);
	} else {
		ret = ScePdTouch_4CA60A34();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4985, ret);
		} else {
			ret = pdLibTouchDevResetPort(port);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4992, ret);
			} else {
				ret = ScePdTouch_E84C0074(port);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 4999, ret);
				} else {
					ret = ScePdTouch_0F5848A6();
					if (ret < 0)
						pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "touchTest.c", 5007, ret);
				}
			}
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestTouchCmdGetSelfTest3(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 5044);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 5051, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	if (prmBuf[0] > 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", 5059, TOUCH_ERR_INVALID_PORT, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_PORT;
	}
	ret = pdLibTouchDevExecReferenceValueReport();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5066, ret);
		*prmLen = 0;
		return ret;
	}
	memset(&prmBuf[4], 0, 6u);
	*prmLen = 6u;
	return ret;
}

static int _touchCmdRefDataStartCommon(SceUInt8 *prmBuf, SceUInt32 *prmLen, SceUInt8 mode, int lineBase)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", lineBase);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", lineBase + 7, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	if (prmBuf[0] > 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "touchTest.c", lineBase + 15, TOUCH_ERR_INVALID_PORT, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_PORT;
	}
	ret = _touchGetRefDataStart(prmBuf[0], mode);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", lineBase + 22, ret);
	*prmLen = 0;
	return ret;
}

static int _touchCmdRefDataResultCommon(SceUInt8 *prmBuf, SceUInt32 *prmLen, int lineBase)
{
	SceUInt16 *tmp;
	SceInt32 rows = 0, cols = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", lineBase);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", lineBase + 7, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	tmp = (SceUInt16 *)malloc(0x1B8u);
	if (tmp == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", lineBase + 16, TOUCH_ERR_NOMEM);
		*prmLen = 0;
		return TOUCH_ERR_NOMEM;
	}
	memset(tmp, 0, 0x1B8u);
	ret = _touchGetRefDataEnd(tmp, &rows, &cols);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", lineBase + 25, ret);
		*prmLen = 0;
	} else {
		SceUInt32 payloadBytes = (SceUInt32)((rows > 0 && cols > 0) ? (2 * rows * cols) : 0);
		prmBuf[4] = (SceUInt8)rows;
		prmBuf[5] = (SceUInt8)cols;
		if (payloadBytes > 0u)
			memcpy(&prmBuf[6], tmp, payloadBytes);
		*prmLen = 2u + payloadBytes;
	}
	free(tmp);
	return ret;
}

static int _touchCmdRefDataStateCommon(SceUInt8 *prmBuf, SceUInt32 *prmLen, int lineBase)
{
	SceInt32 state = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", lineBase);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", lineBase + 7, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	ret = _getRefDataState(&state);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", lineBase + 15, ret);
		*prmLen = 0;
	} else {
		memcpy(&prmBuf[4], &state, 4u);
		*prmLen = 4u;
	}
	return ret;
}

int pdTestTouchCmdRefDataStart11(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _touchCmdRefDataStartCommon(prmBuf, prmLen, 0x11u, 5107);
}

int pdTestTouchCmdRefDataResult11(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _touchCmdRefDataResultCommon(prmBuf, prmLen, 5164);
}

int pdTestTouchCmdRefDataState11(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _touchCmdRefDataStateCommon(prmBuf, prmLen, 5250);
}

int pdTestTouchCmdRefDataStart10(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _touchCmdRefDataStartCommon(prmBuf, prmLen, 0x10u, 5300);
}

int pdTestTouchCmdRefDataResult10(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _touchCmdRefDataResultCommon(prmBuf, prmLen, 5357);
}

int pdTestTouchCmdRefDataState10(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _touchCmdRefDataStateCommon(prmBuf, prmLen, 5443);
}

int pdTestTouchCmdIntPinCheck(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 port;
	SceUInt16 devInfo[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "touchTest.c", 5493);
		return TOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "touchTest.c", 5500, (long)*prmLen);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}
	port = prmBuf[0];
	if (port > 1u) {
		pdDbgPrint("%s:%d: error: Port Error : %d\n", "touchTest.c", 5508, port);
		*prmLen = 0;
		return TOUCH_ERR_INVALID_ARG;
	}

	if ((pdLibCommonGetHwType() & PD_HW_TYPE_USS_REV2) != 0 && port == 1u) {
		ret = pdLibTouchDevGetDeviceInfo(devInfo);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchDevGetDeviceInfo(), ret=0x%08x\n", "touchTest.c", 5520, ret);
			*prmLen = 0;
			return ret;
		}
		if (devInfo[2] == 0x4428u) {
			pdDbgPrint("%s:%d: debug: Cypress Int-Pin Check Skip\n", "touchTest.c", 5525);
			*prmLen = 0;
			return ret;
		}
	}

	ret = pdLibTouchDevExecIntPinCheck(port);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "touchTest.c", 5535, ret);
		if (ret == TOUCH_ERR_DEV_INT_PIN)
			ret = TOUCH_ERR_INT_PIN_FAIL;
	}
	*prmLen = 0;
	return ret;
}

int pdTestTouchMapErrorCode(int errCode)
{
	switch ((SceUInt32)errCode) {
	case 0xC0000001u: return (int)0x80EE4806;
	case 0xC0000002u: return (int)0x80EE4807;
	case 0xC0010001u: return (int)0x80EE4808;
	case 0xC0010002u: return (int)0x80EE4809;
	case 0xC0010003u: return (int)0x80EE480A;
	case 0xC0010004u: return (int)0x80EE4816;
	case 0xC0020001u: return (int)0x80EE480B;
	case 0xC0020002u: return (int)0x80EE480C;
	case 0xC0020003u: return (int)0x80EE480D;
	case 0xC0020004u: return (int)0x80EE480E;
	case 0xC0020005u: return (int)0x80EE480F;
	case 0xC0020006u: return (int)0x80EE4810;
	case 0xC0020007u: return (int)0x80EE4811;
	case 0xC0020008u: return (int)0x80EE4812;
	case 0xC0020009u: return (int)0x80EE4813;
	case 0xC002000Au: return (int)0x80EE4814;
	default:          return errCode;
	}
}

/* Convenience wrappers used by manual/dispatch callers */
int pdTestTouchSelfTest(int port)
{
	int res = 0;
	return pdLibTouchDevExecSelfTest((SceUInt8)port, &res);
}

int pdTestTouchPanelDraw(int port)
{
	return (port == 0) ? pdTestTouchFrontGrid() : pdTestTouchProbeTest();
}

int pdTestTouchFwUpdate(int port, const char *path)
{
	(void)path;
	return pdLibTouchUpdateFirm((SceUInt8)port, SCE_NULL, 0, SCE_NULL);
}

int pdTestTouchConfigUpdate(int port, const char *path)
{
	(void)path;
	return pdLibTouchDevUpdateConfig((SceUInt8)port, SCE_NULL, 0, SCE_NULL);
}

int pdTestTouchJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen)
{
	static SceUInt8 s_prm[65544];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;

	if (inLen > 65536u)
		return TOUCH_ERR_INVALID_ARG;
	if (inBuf != SCE_NULL && inLen > 0u)
		memcpy(s_prm, inBuf, inLen);

	switch (cmd) {
	case 0x0300: ret = pdTestTouchCmdGetDeviceInfo(s_prm, &prmLen); break;
	case 0x0301: ret = pdTestTouchCmdConfigUpdate(s_prm, &prmLen); break;
	case 0x0302: ret = pdTestTouchCmdMultiStart(s_prm, &prmLen); break;
	case 0x0303: ret = pdTestTouchCmdMultiStop(s_prm, &prmLen); break;
	case 0x0304: ret = pdTestTouchCmdMultiStatus(s_prm, &prmLen); break;
	case 0x0305: ret = pdTestTouchCmdFirmUpdate(s_prm, &prmLen); break;
	case 0x0306: ret = pdTestTouchCmdUnsupported(s_prm, &prmLen); break;
	case 0x0307: ret = pdTestTouchCmdTestStop(s_prm, &prmLen); break;
	case 0x0308: ret = pdTestTouchCmdGetPanelInfo(s_prm, &prmLen); break;
	case 0x0309: ret = pdTestTouchCmdJigStart(s_prm, &prmLen); break;
	case 0x030A: ret = pdTestTouchCmdJigStop(s_prm, &prmLen); break;
	case 0x030B: ret = pdTestTouchCmdJigGetData(s_prm, &prmLen); break;
	case 0x030C: ret = pdTestTouchCmdExecSelfTest(s_prm, &prmLen); break;
	case 0x030D: ret = pdTestTouchCmdExecSelfTest2(s_prm, &prmLen, 0); break;
	case 0x030E: ret = pdTestTouchCmdSelfTest4Start(s_prm, &prmLen); break;
	case 0x030F: ret = pdTestTouchCmdSelfTest4State(s_prm, &prmLen); break;
	case 0x0310: ret = pdTestTouchCmdSelfTest4Result(s_prm, &prmLen); break;
	case 0x0311: ret = pdTestTouchCmdReadReg(s_prm, &prmLen); break;
	case 0x0312: ret = pdTestTouchCmdWriteReg(s_prm, &prmLen); break;
	case 0x0313: ret = pdTestTouchCmdResetPort(s_prm, &prmLen); break;
	case 0x0314: ret = pdTestTouchCmdGetSelfTest3(s_prm, &prmLen); break;
	case 0x0315: ret = pdTestTouchCmdRefDataStart11(s_prm, &prmLen); break;
	case 0x0316: ret = pdTestTouchCmdRefDataResult11(s_prm, &prmLen); break;
	case 0x0317: ret = pdTestTouchCmdRefDataState11(s_prm, &prmLen); break;
	case 0x0318: ret = pdTestTouchCmdRefDataStart10(s_prm, &prmLen); break;
	case 0x0319: ret = pdTestTouchCmdRefDataResult10(s_prm, &prmLen); break;
	case 0x031A: ret = pdTestTouchCmdRefDataState10(s_prm, &prmLen); break;
	case 0x031B: ret = pdTestTouchCmdIntPinCheck(s_prm, &prmLen); break;
	default:     return TOUCH_ERR_INVALID_ARG;
	}

	if (outBuf != SCE_NULL && outLen != SCE_NULL && prmLen > 0u) {
		memcpy(outBuf, &s_prm[4], prmLen);
		*outLen = prmLen;
	} else if (outLen != SCE_NULL) {
		*outLen = 0;
	}
	return ret;
}
