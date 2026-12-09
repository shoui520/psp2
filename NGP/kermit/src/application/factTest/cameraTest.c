/*
 * NGP/kermit/src/application/factTest/cameraTest.c
 *
 * Camera preview, BMP capture, and automated image-quality test handlers
 * for Sony's SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

#define CAM_ERR_INVALID_ARG      ((int)0x80EE8401)
#define CAM_ERR_CAPBUF_FULL      ((int)0x80EE84D0)
#define CAM_ERR_CAP_TIMEOUT      ((int)0x80EE84D1)
#define CAM_ERR_ALREADY_STARTED  ((int)0x80EE84D2)
#define CAM_ERR_NOT_STARTED      ((int)0x80EE84D3)
#define CAM_ERR_INVALID_PARAM    ((int)0x80EE84D4)
#define CAM_ERR_ALREADY_OPEN     ((int)0x80EE4802)
#define CAM_ERR_NO_FAIL_IMAGE    ((int)0x80EE4815)
#define CAM_ERR_SYS_INVALID_ARG  ((int)0x80010016)
#define CAM_ERR_NO_FRAME         ((int)0x802E000F)

#define CAM_EVTF_EXIT            0x0001u
#define CAM_EVTF_FREEZE          0x0002u
#define CAM_EVTF_CHANGE_DEV      0x0004u
#define CAM_EVTF_CAPTURE         0x0008u
#define CAM_EVTF_EXEC_WHITE_ALL  0x0010u
#define CAM_EVTF_EXEC_COLOR_ALL  0x0020u
#define CAM_EVTF_EXEC_WHITE_DOT  0x0040u
#define CAM_EVTF_EXEC_WHITE_SPOT 0x0080u
#define CAM_EVTF_EXEC_WHITE_SHAD 0x0100u
#define CAM_EVTF_EXEC_COLOR_SQ   0x0200u
#define CAM_EVTF_EXEC_COLOR_FLR  0x0400u
#define CAM_EVTF_EXEC_COLOR_RESO 0x0800u
#define CAM_EVTF_EXEC_COLOR_RGB  0x1000u
#define CAM_EVTF_EXEC_COLOR_SOL  0x2000u

#define CAM_CMD_ACK_FREEZE       0x0001u
#define CAM_CMD_ACK_CAPTURE      0x0002u
#define CAM_CMD_ACK_EXEC         0x0004u
#define CAM_CMD_ACK_CHANGE_DEV   0x0008u
#define CAM_CMD_ACK_READY        0x0010u

#define CAM_CAPTURE_MAX          6
#define CAM_BMP_MAX_SIZE         0x12C036u /* 640*480*4 + 54 */

typedef struct CamResEntry {
	SceUInt16 width;
	SceUInt16 height;
	SceUInt16 resId;
} CamResEntry;

typedef struct CamExecEntry {
	SceUInt32 evBit;
	SceInt32  testIdx;
} CamExecEntry;

typedef struct CamCaptureSlot {
	SceUID    memUid;
	void     *buf;
	SceUInt32 bmpSize;
	SceInt32  devNum;
	SceInt32  state;   /* 0=free, 1=requested, 2=valid */
	SceInt32  errCode;
} CamCaptureSlot;

typedef struct CamFrameTrack {
	SceUInt64 lastFrame;
	SceInt32  updated;
	SceInt32  reserved;
} CamFrameTrack;

typedef struct CamBmpSrc {
	void     *fb;
	SceInt32  width;
	SceInt32  height;
	SceInt32  pitch;
} CamBmpSrc;

static const CamResEntry s_camResTable[] = {
	{ 160, 120, 3 },
	{ 176, 144, 5 },
	{ 320, 240, 2 },
	{ 352, 288, 4 },
	{ 480, 272, 6 },
	{ 640, 360, 8 },
	{ 640, 480, 1 },
	{   0,   0, 0 }
};

static const CamExecEntry s_camExecTable[] = {
	{ CAM_EVTF_EXEC_WHITE_ALL,  0 },
	{ CAM_EVTF_EXEC_COLOR_ALL,  1 },
	{ CAM_EVTF_EXEC_WHITE_DOT,  2 },
	{ CAM_EVTF_EXEC_WHITE_SPOT, 3 },
	{ CAM_EVTF_EXEC_WHITE_SHAD, 4 },
	{ CAM_EVTF_EXEC_COLOR_SQ,   5 },
	{ CAM_EVTF_EXEC_COLOR_FLR,  6 },
	{ CAM_EVTF_EXEC_COLOR_RESO, 7 },
	{ CAM_EVTF_EXEC_COLOR_RGB,  8 },
	{ CAM_EVTF_EXEC_COLOR_SOL,  9 },
	{ 0u,                       10 }
};

static SceUID         s_camEvt = -1;
static SceUID         s_camThread = -1;
static SceUID         s_camCmdEvt = -1;
static SceUID         s_camFrameMutex = -1;
static SceUInt16      s_camActiveRes = 1;
static SceUInt16      s_camCfgRes = 1;
static SceUInt16      s_camCfgFps = 60;

static void          *s_camActiveFb = SCE_NULL;
static SceInt32       s_camPendingDev = 0;
static SceInt32       s_camRunning = 0;
static CamCaptureSlot s_camFailSlot = { -1, SCE_NULL, 0, 0, 0, 0 };
static CamFrameTrack  s_camFrameTrack[2];
static SceInt32       s_camCurDev = 0;
static CamCaptureSlot s_camCaptureSlots[CAM_CAPTURE_MAX];

static int _cameraTestThread(SceSize args, void *argp);

static int _cameraLookupResolution(SceUInt16 resId, SceUInt16 *outW, SceUInt16 *outH)
{
	int i;
	if (outW == SCE_NULL || outH == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1124, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	for (i = 0; s_camResTable[i].resId != 0u; ++i) {
		if (s_camResTable[i].resId == resId) {
			*outW = s_camResTable[i].width;
			*outH = s_camResTable[i].height;
			return 0;
		}
	}
	return CAM_ERR_INVALID_ARG;
}

static int _cameraSetFrameBuf(void)
{
	SceDisplayFrameBuf fbParam;
	int ret = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), s_camActiveFb, 960, 0);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1363, ret);
	return ret;
}

static int _cameraClearFb(void *fb)
{
	if (fb == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1394, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	memset(fb, 0, 0x1FE000u);
	return 0;
}

static int _cameraAllocCaptureSlots(CamCaptureSlot *slots, int count)
{
	int i, ret = 0;

	if (slots == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1938, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (count == 0)
		return CAM_ERR_INVALID_ARG;

	for (i = 0; i < count; ++i) {
		SceUID uid = sceKernelAllocMemBlock("cameraCaptureBuffer", 0x0C208060u, 0x130000u, SCE_NULL);
		if (uid < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1856, uid);
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1949, uid);
			return uid;
		}
		slots[i].memUid = uid;
		ret = sceKernelGetMemBlockBase(uid, &slots[i].buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1949, ret);
			return ret;
		}
	}
	return ret;
}

static int _cameraFreeCaptureSlots(CamCaptureSlot *slots, int count)
{
	int i, ret = CAM_ERR_INVALID_ARG;

	if (slots == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1983, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (count == 0)
		return CAM_ERR_INVALID_ARG;

	for (i = 0; i < count; ++i) {
		if (slots[i].memUid < 0) {
			ret = CAM_ERR_INVALID_ARG;
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1991, ret);
		} else {
			ret = sceKernelFreeMemBlock(slots[i].memUid);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1904, ret);
				pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1991, ret);
			} else {
				slots[i].memUid = -1;
			}
		}
		memset(&slots[i], 0, sizeof(CamCaptureSlot));
		slots[i].memUid = -1;
	}
	return ret;
}

static int _cameraEncodeBmp(const CamBmpSrc *src, SceUInt8 *dstBmp)
{
	SceUInt32 fileSize;
	SceUInt32 *dstPx;
	SceInt32 y, x;

	if (src == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1433, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (dstBmp == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1438, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}

	fileSize = (SceUInt32)(4 * src->width * src->height + 54);
	if (fileSize > CAM_BMP_MAX_SIZE) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1443, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}

	memset(dstBmp, 0, 54u);
	dstBmp[0] = 'B';
	dstBmp[1] = 'M';
	dstBmp[2] = (SceUInt8)(fileSize & 0xFFu);
	dstBmp[3] = (SceUInt8)((fileSize >> 8) & 0xFFu);
	dstBmp[4] = (SceUInt8)((fileSize >> 16) & 0xFFu);
	dstBmp[5] = (SceUInt8)((fileSize >> 24) & 0xFFu);
	dstBmp[10] = 54;
	dstBmp[14] = 40;
	dstBmp[18] = (SceUInt8)(src->width & 0xFF);
	dstBmp[19] = (SceUInt8)((src->width >> 8) & 0xFF);
	dstBmp[20] = (SceUInt8)((src->width >> 16) & 0xFF);
	dstBmp[21] = (SceUInt8)((src->width >> 24) & 0xFF);
	dstBmp[22] = (SceUInt8)(src->height & 0xFF);
	dstBmp[23] = (SceUInt8)((src->height >> 8) & 0xFF);
	dstBmp[24] = (SceUInt8)((src->height >> 16) & 0xFF);
	dstBmp[25] = (SceUInt8)((src->height >> 24) & 0xFF);
	dstBmp[26] = 1;
	dstBmp[28] = 32;

	dstPx = (SceUInt32 *)(dstBmp + 54);
	for (y = src->height - 1; y >= 0; --y) {
		const SceUInt8 *row = (const SceUInt8 *)src->fb + 4 * src->pitch * y;
		for (x = 0; x < src->width; ++x) {
			SceUInt32 r = row[x * 4 + 0];
			SceUInt32 g = row[x * 4 + 1];
			SceUInt32 b = row[x * 4 + 2];
			*dstPx++ = (r << 16) | (g << 8) | b;
		}
	}
	return 0;
}

static int _cameraSetFrameUpdated(SceUInt32 dev, SceInt32 updated)
{
	int ret;

	if (dev > 1u) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2147, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	ret = sceKernelLockMutex(s_camFrameMutex, 1, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2153, ret);
		return ret;
	}
	s_camFrameTrack[dev].updated = updated;
	ret = sceKernelUnlockMutex(s_camFrameMutex, 1);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2161, ret);
	return ret;
}

static int _cameraThreadOpen(SceInt32 dev)
{
	SceUID uid;
	int ret;
	SceInt32 argDev = dev;

	pdDbgPrint("%s:%d: debug: %s(%d) called\n", "cameraTest.c", 417, "_cameraThreadOpen", dev);
	if (s_camEvt != -1) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 422, CAM_ERR_ALREADY_OPEN);
		return CAM_ERR_ALREADY_OPEN;
	}
	if (s_camThread != -1) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 427, CAM_ERR_ALREADY_OPEN);
		return CAM_ERR_ALREADY_OPEN;
	}

	uid = sceKernelCreateEventFlag("cameraTestEvt", 0, 0, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 434, uid);
		return uid;
	}
	s_camEvt = uid;

	uid = sceKernelCreateThread("CameraTestThread", _cameraTestThread,
	                            FACT_THREAD_PRIO_LOW, 0x40000u, 0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 448, uid);
		return uid;
	}
	s_camThread = uid;

	ret = sceKernelStartThread(uid, sizeof(argDev), &argDev);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 457, ret);
	return ret;
}

static int _cameraChangeDevice(SceUInt32 dev)
{
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 5000000u;
	int ret;

	if (dev > 1u) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2542, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	s_camPendingDev = (SceInt32)dev;
	ret = sceKernelSetEventFlag(s_camEvt, CAM_EVTF_CHANGE_DEV);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2550, ret);
		return ret;
	}
	ret = sceKernelWaitEventFlag(s_camCmdEvt, CAM_CMD_ACK_CHANGE_DEV, 5u, &outBits, &timeout);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2560, ret);
	return ret;
}

static int _cameraExecImgTestEvent(SceUInt32 evBit)
{
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 3000000u;
	int ret;

	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 990, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}
	ret = sceKernelSetEventFlag(s_camEvt, evBit);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 996, ret);
		return ret;
	}
	ret = sceKernelWaitEventFlag(s_camCmdEvt, CAM_CMD_ACK_EXEC, 5u, &outBits, &timeout);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1007, ret);
		return ret;
	}
	return s_camFailSlot.errCode;
}

static int _cameraTestThread(SceSize args, void *argp)
{
	SceCameraRead camRead;
	SceUInt16 width = 0, height = 0;
	PdPoint pt0, pt1, pt2, pt3;
	int logCountdown = 5;
	int frozen = 0;
	int dev, ret;
	(void)args;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n", "cameraTest.c", 583, "_cameraTestThread");
	ret = pdTestStopSetFramebufThread();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 588, ret);
		goto cleanup;
	}

	s_camFrameTrack[0].lastFrame = (SceUInt64)-1;
	ret = _cameraSetFrameUpdated(0, 0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 597, ret);
		goto cleanup;
	}
	s_camFrameTrack[1].lastFrame = (SceUInt64)-1;
	ret = _cameraSetFrameUpdated(1, 0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 597, ret);
		goto cleanup;
	}

	pdLibSetPoint(&pt0, 50, 50);
	pdLibSetPoint(&pt1, 50, 100);
	pdLibSetPoint(&pt2, 0, 0);

	ret = _cameraLookupResolution(s_camActiveRes, &width, &height);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 607, ret);
		goto cleanup;
	}
	pdLibSetPoint(&pt3, width, height);

	s_camCurDev = (argp != SCE_NULL) ? *(const SceInt32 *)argp : 0;

	memset(&camRead, 0, sizeof(camRead));
	camRead.size = sizeof(camRead);
	ret = pdLibCameraInitFrameBuf(&camRead);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1052, ret);
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 623, ret);
		goto cleanup;
	}
	ret = pdLibCameraDevInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1058, ret);
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 623, ret);
		goto cleanup;
	}

	ret = _cameraClearFb(s_camActiveFb);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 629, ret);
		goto cleanup;
	}
	ret = pdTestSetCurrentFrameBuffer(s_camActiveFb);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 636, ret);
		goto cleanup;
	}
	ret = sceKernelSetEventFlag(s_camCmdEvt, CAM_CMD_ACK_READY);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 643, ret);
		goto cleanup;
	}

	for (dev = 0; dev < 2; ++dev) {
		SceCameraInfo info;
		SceUInt16 rw = 0, rh = 0;
		memset(&info, 0, sizeof(info));
		info.size = sizeof(info);
		info.priority = 0;
		info.format = 5; /* RGBA */
		info.resolution = s_camCfgRes;
		info.framerate = s_camCfgFps;
		ret = _cameraLookupResolution(s_camCfgRes, &rw, &rh);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1181, ret);
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 651, ret);
			goto cleanup;
		}
		info.width = rw;
		info.height = rh;
		info.pIBase = g_factFbParam[dev].base;
		info.sizeIBase = (SceSize)(4u * rw * rh);
		info.pitch = (SceUInt16)(4u * (960u - rw));
		ret = pdLibCameraOpenStart(dev, &info);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: cam[%d] ret=0x%x\n", "cameraTest.c", 1196, dev, ret);
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 651, ret);
			goto cleanup;
		}
		s_camActiveRes = s_camCfgRes;
	}

	ret = _cameraSetFrameBuf();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 658, ret);
		goto cleanup;
	}

	for (;;) {
		SceUInt32 outBits = 0;

		ret = sceDisplayWaitVblankStart();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 667, ret);
			goto cleanup;
		}
		ret = sceKernelPollEventFlag(s_camEvt, 0x3FFFu, 5u, &outBits);
		if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 676, ret);
			goto cleanup;
		}
		if ((outBits & CAM_EVTF_EXIT) != 0u) {
			pdDbgPrint("%s:%d: debug: recv EVTF_CAMERATEST_EXIT\n", "cameraTest.c", 682);
			goto cleanup;
		}
		if ((outBits & CAM_EVTF_FREEZE) != 0u) {
			frozen ^= 1;
			pdDbgPrint("%s:%d: debug: recv EVTF_CAMERATEST_FREEZE\n", "cameraTest.c", 689);
			ret = sceKernelSetEventFlag(s_camCmdEvt, CAM_CMD_ACK_FREEZE);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 693, ret);
				goto cleanup;
			}
		}
		if ((outBits & CAM_EVTF_CHANGE_DEV) != 0u) {
			pdDbgPrint("%s:%d: debug: recv EVTF_CAMERATEST_CHANGE_DEVICE (%d)\n",
			           "cameraTest.c", 700, s_camPendingDev);
			s_camCurDev = s_camPendingDev;
			s_camActiveFb = g_factFbParam[s_camPendingDev].base;
			ret = pdTestSetCurrentFrameBuffer(s_camActiveFb);
			if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 710, ret); goto cleanup; }
			ret = _cameraClearFb(s_camActiveFb);
			if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 716, ret); goto cleanup; }
			ret = _cameraSetFrameBuf();
			if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 723, ret); goto cleanup; }
			camRead.frame = 0;
			ret = sceKernelSetEventFlag(s_camCmdEvt, CAM_CMD_ACK_CHANGE_DEV);
			if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 733, ret); goto cleanup; }
		}
		if ((outBits & CAM_EVTF_CAPTURE) != 0u) {
			CamCaptureSlot *slot = SCE_NULL;
			CamBmpSrc bmpSrc;
			int si;

			pdDbgPrint("%s:%d: debug: recv EVTF_CAMERATEST_CAPTURE\n", "cameraTest.c", 745);
			for (si = 0; si < CAM_CAPTURE_MAX; ++si) {
				if (s_camCaptureSlots[si].state == 1) {
					slot = &s_camCaptureSlots[si];
					break;
				}
			}
			if (slot == SCE_NULL) {
				pdDbgPrint("%s:%d: error: no keep capture buf\n", "cameraTest.c", 749);
			} else {
				ret = _cameraLookupResolution(s_camActiveRes, &width, &height);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 756, ret);
					goto cleanup;
				}
				bmpSrc.fb = s_camActiveFb;
				bmpSrc.width = width;
				bmpSrc.height = height;
				bmpSrc.pitch = 960;
				ret = _cameraEncodeBmp(&bmpSrc, (SceUInt8 *)slot->buf);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 764, ret);
					goto cleanup;
				}
				slot->state = 2;
				slot->devNum = s_camCurDev;
				slot->bmpSize = (SceUInt32)(4 * width * height + 54);
				ret = sceKernelSetEventFlag(s_camCmdEvt, CAM_CMD_ACK_CAPTURE);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 774, ret);
					goto cleanup;
				}
			}
		}
		if (outBits > 0x0Fu) {
			int ei;
			pdDbgPrint("%s:%d: debug: recv EVTF_CAMERATEST_EXEC:%08x\n", "cameraTest.c", 782, outBits);
			for (ei = 0; s_camExecTable[ei].evBit != 0u; ++ei) {
				if ((outBits & s_camExecTable[ei].evBit) != 0u) {
					SceUInt16 ew = 0, eh = 0;
					PdCameraImgSurface imgSurf;
					int testRes = 0;

					s_camFailSlot.state = 0;
					s_camFailSlot.errCode = 0;
					ret = _cameraLookupResolution(s_camActiveRes, &ew, &eh);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 893, ret);
						continue;
					}
					imgSurf.fb = s_camActiveFb;
					imgSurf.width = ew;
					imgSurf.height = eh;
					imgSurf.pitch = 960;
					imgSurf.flags = 1;

					switch (s_camExecTable[ei].testIdx) {
					case 0: testRes = pdLibCameraImgExecWhiteAll(&imgSurf); break;
					case 1: testRes = pdLibCameraImgExecColorAll(&imgSurf); break;
					case 2: testRes = pdLibCameraImgExecWhiteDot(&imgSurf); break;
					case 3: testRes = pdLibCameraImgExecWhiteSpot(&imgSurf); break;
					case 4: testRes = pdLibCameraImgExecWhiteShading(&imgSurf); break;
					case 5: testRes = pdLibCameraImgExecColorSquare(&imgSurf); break;
					case 6: testRes = pdLibCameraImgExecColorFlare(&imgSurf); break;
					case 7: testRes = pdLibCameraImgExecColorReso(&imgSurf); break;
					case 8: testRes = pdLibCameraImgExecColorRgb(&imgSurf); break;
					case 9: testRes = pdLibCameraImgExecColorSolari(&imgSurf); break;
					default:
						pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 939, CAM_ERR_INVALID_ARG);
						continue;
					}

					if (g_factInfo.camera_autotest_pass != 1 && testRes < 0) {
						SceUInt16 fw = 0, fh = 0;
						SceInt32 errX = 0, errY = 0;
						int bmpRet = _cameraLookupResolution(s_camActiveRes, &fw, &fh);
						if (bmpRet < 0) {
							pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2412, bmpRet);
							pdDbgPrint("%s:%d: error: res=0x%08x\n", "cameraTest.c", 960, bmpRet);
						} else {
							CamBmpSrc failSrc;
							failSrc.fb = s_camActiveFb;
							failSrc.width = fw;
							failSrc.height = fh;
							failSrc.pitch = 960;
							bmpRet = _cameraEncodeBmp(&failSrc, (SceUInt8 *)s_camFailSlot.buf);
							if (bmpRet < 0) {
								pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2420, bmpRet);
								pdDbgPrint("%s:%d: error: res=0x%08x\n", "cameraTest.c", 960, bmpRet);
							} else {
								s_camFailSlot.state = 2;
								s_camFailSlot.devNum = s_camCurDev;
								s_camFailSlot.bmpSize = (SceUInt32)(4 * fw * fh + 54);
							}
						}
						pdLibCameraImgTestGetErrPos(&errX, &errY);
						s_camFailSlot.errCode = pdTestTouchMapErrorCode(testRes);
						pdDbgPrint("%s:%d: error: ret=0x%08x: (x.y)=(%d,%d)\n",
						           "cameraTest.c", 970, s_camFailSlot.errCode, errX, errY);
					}
					sceKernelSetEventFlag(s_camCmdEvt, CAM_CMD_ACK_EXEC);
				}
			}
		}

		if (frozen)
			continue;

		if ((SceUInt32)s_camCurDev > 1u) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1313, CAM_ERR_INVALID_ARG);
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 796, CAM_ERR_INVALID_ARG);
			goto cleanup;
		}
		ret = pdLibCameraRead(s_camCurDev, &camRead);
		if (ret < 0 && ret != CAM_ERR_NO_FRAME) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 1327, ret);
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 796, ret);
			goto cleanup;
		}
		if (logCountdown > 0) {
			--logCountdown;
			pdDbgPrint("%s:%d: debug: camRead.qwFrame = %lld\n", "cameraTest.c", 800, (long long)camRead.frame);
		}
		if (s_camFrameTrack[s_camCurDev].lastFrame == camRead.frame) {
			ret = _cameraSetFrameUpdated((SceUInt32)s_camCurDev, 0);
			if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 808, ret); goto cleanup; }
		} else {
			ret = _cameraSetFrameUpdated((SceUInt32)s_camCurDev, 1);
			if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 815, ret); goto cleanup; }
		}
		s_camFrameTrack[s_camCurDev].lastFrame = camRead.frame;
	}

cleanup:
	{
		int res, finalRet, closeRet = 0;
		s_camActiveFb = g_factFbParam[0].base;
		res = pdTestSetCurrentFrameBuffer(s_camActiveFb);
		if (res < 0) pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 830, res);
		res = _cameraClearFb(g_factFbParam[0].base);
		if (res < 0) pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 836, res);
		res = _cameraClearFb(g_factFbParam[1].base);
		if (res < 0) pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 840, res);
		finalRet = pdTestStartSetFramebufThread();
		if (finalRet < 0) pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 846, finalRet);
		pdDbgPrint("%s:%d: debug: cameraTest thread END\n", "cameraTest.c", 849);
		for (dev = 0; dev < 2; ++dev) {
			closeRet = pdLibCameraStopClose(dev);
			if (closeRet < 0) {
				pdDbgPrint("%s:%d: error: cam[%d] ret=0x%x\n", "cameraTest.c", 1238, dev, closeRet);
				pdDbgPrint("%s:%d: error: res=0x%x\n", "cameraTest.c", 854, closeRet);
			}
		}
		if (finalRet == 0 && closeRet < 0)
			finalRet = closeRet;
		sceKernelExitThread(finalRet);
		return finalRet;
	}
}

int cameraTestGetCaptureNum(int *outNum)
{
	int i, cnt = 0;
	if (outNum == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1729, CAM_ERR_SYS_INVALID_ARG);
		return CAM_ERR_SYS_INVALID_ARG;
	}
	for (i = 0; i < CAM_CAPTURE_MAX; ++i) {
		if (s_camCaptureSlots[i].state == 2)
			++cnt;
	}
	*outNum = cnt;
	return 0;
}

int cameraTestGetCaptureInfo(int index, void *dstFb, SceUInt32 pitch)
{
	int i, seen = 0;
	const SceUInt8 *src;
	SceUInt8 *dst;
	int y, x;

	if (index < 0 || index >= CAM_CAPTURE_MAX) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1777, CAM_ERR_SYS_INVALID_ARG);
		return CAM_ERR_SYS_INVALID_ARG;
	}
	if (dstFb == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1782, CAM_ERR_SYS_INVALID_ARG);
		return CAM_ERR_SYS_INVALID_ARG;
	}
	if ((SceInt32)pitch <= 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 1787, CAM_ERR_SYS_INVALID_ARG);
		return CAM_ERR_SYS_INVALID_ARG;
	}

	for (i = 0; i < CAM_CAPTURE_MAX; ++i) {
		if (s_camCaptureSlots[i].state == 2) {
			if (seen++ == index)
				break;
		}
	}
	if (i == CAM_CAPTURE_MAX)
		return 0;

	src = (const SceUInt8 *)s_camCaptureSlots[i].buf + 54;
	dst = (SceUInt8 *)dstFb + 4u * pitch * 479u;
	for (y = 0; y < 480; ++y) {
		for (x = 0; x < 640; ++x) {
			dst[x * 4 + 0] = src[x * 4 + 2];
			dst[x * 4 + 1] = src[x * 4 + 1];
			dst[x * 4 + 2] = src[x * 4 + 0];
			dst[x * 4 + 3] = 0;
		}
		src += 640 * 4;
		dst -= 4u * pitch;
	}
	return 0;
}

int pdTestCameraInit(void)
{
	int i, ret;

	memset(s_camCaptureSlots, 0, sizeof(s_camCaptureSlots));
	for (i = 0; i < CAM_CAPTURE_MAX; ++i)
		s_camCaptureSlots[i].memUid = -1;

	ret = _cameraAllocCaptureSlots(s_camCaptureSlots, CAM_CAPTURE_MAX);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2060, ret);
		return ret;
	}

	memset(&s_camFailSlot, 0, sizeof(s_camFailSlot));
	s_camFailSlot.memUid = -1;
	ret = _cameraAllocCaptureSlots(&s_camFailSlot, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2073, ret);
		return ret;
	}

	s_camActiveFb = g_factFbParam[s_camCurDev].base;
	if (s_camActiveFb == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2080, ret);
		return ret;
	}

	ret = pdLibCameraImgTestInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2087, ret);
		return ret;
	}

	s_camEvt = -1;
	s_camThread = -1;
	s_camFrameMutex = -1;
	s_camCmdEvt = -1;

	ret = sceKernelCreateMutex("cameraFrameCountMutex", 0, 0, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2102, ret);
		return ret;
	}
	s_camFrameMutex = ret;

	ret = sceKernelCreateEventFlag("cameraTestCmdEvt", 0, 0, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2110, ret);
		return ret;
	}
	s_camCmdEvt = ret;
	s_camCurDev = 0;
	return 0;
}

int pdTestCameraTerm(void)
{
	int res, ret;

	if (s_camCmdEvt != -1) {
		res = sceKernelDeleteEventFlag(s_camCmdEvt);
		if (res < 0) pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2301, res);
		else s_camCmdEvt = -1;
	}
	if (s_camFrameMutex >= 0) {
		res = sceKernelDeleteMutex(s_camFrameMutex);
		if (res < 0) pdDbgPrint("%s:%d: error: rets=0x%08x\n", "cameraTest.c", 2311, res);
		else s_camFrameMutex = -1;
	}
	res = pdLibCameraImgTestTerm();
	if (res < 0) pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2321, res);
	res = _cameraFreeCaptureSlots(s_camCaptureSlots, CAM_CAPTURE_MAX);
	if (res < 0) pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2328, res);
	ret = _cameraFreeCaptureSlots(&s_camFailSlot, 1);
	if (ret < 0) pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2335, ret);
	return ret;
}

/* =========================================================================
 * Jig Command Handlers (37 commands matching 0x8100E9C0..0x81011990)
 * ========================================================================= */

int pdTestCameraCmdOpen(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 5000000u;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 2672, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 2679, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2687, CAM_ERR_ALREADY_STARTED);
		return CAM_ERR_ALREADY_STARTED;
	}

	s_camFailSlot.state = 0;
	s_camFailSlot.errCode = 0;
	ret = _cameraThreadOpen(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2700, ret);
		return ret;
	}
	ret = sceKernelWaitEventFlag(s_camCmdEvt, CAM_CMD_ACK_READY, 5u, &outBits, &timeout);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2710, ret);
		return ret;
	}
	*prmLen = 0;
	s_camRunning = 1;
	return ret;
}

int pdTestCameraCmdClose(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int stat = 0;
	SceUInt32 timeout = 5000000u;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 2739, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 2746, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2754, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}

	pdDbgPrint("%s:%d: debug: %s() called\n", "cameraTest.c", 490, "_cameraThreadClose");
	if (s_camEvt != -1) {
		int res = sceKernelSetEventFlag(s_camEvt, CAM_EVTF_EXIT);
		if (res < 0) {
			ret = res;
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "cameraTest.c", 495, res);
		}
	}
	if (s_camThread != -1) {
		int res = sceKernelWaitThreadEnd(s_camThread, &stat, &timeout);
		if (res < 0) {
			pdDbgPrint("%s:%d: error: res=0x%x\n", "cameraTest.c", 506, res);
			if (ret == 0) ret = res;
		}
		res = sceKernelDeleteThread(s_camThread);
		if (res < 0) {
			if (ret == 0) ret = res;
			pdDbgPrint("%s:%d: error: res=0x%x\n", "cameraTest.c", 514, res);
		} else {
			s_camThread = -1;
		}
	}
	if (s_camEvt != -1) {
		int res = sceKernelDeleteEventFlag(s_camEvt);
		if (res < 0) {
			if (ret == 0) ret = res;
			pdDbgPrint("%s:%d: error: res=0x%08x\n", "cameraTest.c", 526, res);
		} else {
			s_camEvt = -1;
		}
	}

	if (stat < 0) ret = stat;
	if (ret != 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2760, ret);
		return ret;
	}
	s_camRunning = 0;
	g_factJigStopFlag = 1;
	return 0;
}

int pdTestCameraCmdSelectDev(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 2790, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 2797, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2803, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}
	if (prmBuf[0] > 1u) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2810, CAM_ERR_INVALID_PARAM);
		return CAM_ERR_INVALID_PARAM;
	}
	ret = _cameraChangeDevice(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2817, ret);
	else
		*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetResolution(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 2845, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 2852, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = CAM_ERR_INVALID_ARG;
	} else {
		SceUInt8 resId = prmBuf[0];
		if ((resId >= 1u && resId <= 6u) || resId == 8u) {
			s_camCfgRes = resId;
			ret = 0;
		} else {
			pdDbgPrint("%s:%d: error: resolution=%d ret=0x%08x\n",
			           "cameraTest.c", 2870, resId, CAM_ERR_INVALID_ARG);
			ret = CAM_ERR_INVALID_ARG;
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetFramerate(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 2899, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 2906, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = CAM_ERR_INVALID_ARG;
	} else {
		SceUInt8 fps = prmBuf[0];
		switch (fps) {
		case 3: case 5: case 7: case 10: case 15: case 20:
		case 24: case 25: case 30: case 60: case 120:
			s_camCfgFps = fps;
			ret = 0;
			break;
		default:
			pdDbgPrint("%s:%d: error: framerate=%d ret=0x%08x\n",
			           "cameraTest.c", 2928, fps, CAM_ERR_INVALID_ARG);
			ret = CAM_ERR_INVALID_ARG;
			break;
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdFreeze(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 1000000u;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 2953, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 2960, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2967, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}

	ret = sceKernelSetEventFlag(s_camEvt, CAM_EVTF_FREEZE);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2592, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2974, ret);
		return ret;
	}
	ret = sceKernelWaitEventFlag(s_camCmdEvt, CAM_CMD_ACK_FREEZE, 5u, &outBits, &timeout);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2602, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2974, ret);
	}
	return ret;
}

int pdTestCameraCmdCapture(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 5000000u;
	int i, waitCnt, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3000, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3007, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3015, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}

	for (i = 0; i < CAM_CAPTURE_MAX; ++i) {
		if (s_camCaptureSlots[i].state == 0)
			break;
	}
	if (i == CAM_CAPTURE_MAX) {
		pdDbgPrint("%s:%d: error: capture buffer is full ret=0x%08x\n",
		           "cameraTest.c", 3024, CAM_ERR_CAPBUF_FULL);
		return CAM_ERR_CAPBUF_FULL;
	}

	s_camCaptureSlots[i].state = 1;
	ret = sceKernelSetEventFlag(s_camEvt, CAM_EVTF_CAPTURE);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 2634, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3032, ret);
		return ret;
	}
	ret = sceKernelWaitEventFlag(s_camCmdEvt, CAM_CMD_ACK_CAPTURE, 5u, &outBits, &timeout);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 2644, ret);
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3032, ret);
		return ret;
	}

	for (waitCnt = 2000; waitCnt > 0; --waitCnt) {
		if (s_camCaptureSlots[i].state == 2)
			return 0;
		sceKernelDelayThread(1000);
	}
	pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3050, CAM_ERR_CAP_TIMEOUT);
	return CAM_ERR_CAP_TIMEOUT;
}

int pdTestCameraCmdGetCaptureList(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 cnt = 0;
	SceUInt8 *dst;
	int i;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3078, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3085, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3092, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}

	dst = &prmBuf[8];
	for (i = 0; i < CAM_CAPTURE_MAX; ++i) {
		if (s_camCaptureSlots[i].state == 2) {
			SceUInt32 sz = s_camCaptureSlots[i].bmpSize;
			dst[0] = (SceUInt8)(i + 1);
			dst[1] = (SceUInt8)s_camCaptureSlots[i].devNum;
			dst[2] = (SceUInt8)(sz & 0xFFu);
			dst[3] = (SceUInt8)((sz >> 8) & 0xFFu);
			dst[4] = (SceUInt8)((sz >> 16) & 0xFFu);
			dst[5] = (SceUInt8)((sz >> 24) & 0xFFu);
			dst += 6;
			++cnt;
		}
	}
	memcpy(&prmBuf[4], &cnt, 4u);
	*prmLen = (SceUInt32)(dst - &prmBuf[4]);
	return 0;
}

int pdTestCameraCmdReadCapture(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 slotId;
	SceUInt32 offset, remain;
	const CamCaptureSlot *slot;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3142, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 5u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3149, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3156, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}
	slotId = prmBuf[0];
	if (slotId == 0u || slotId > CAM_CAPTURE_MAX) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3163, CAM_ERR_INVALID_PARAM);
		return CAM_ERR_INVALID_PARAM;
	}
	slot = &s_camCaptureSlots[slotId - 1u];
	if (slot->state != 2) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3181, CAM_ERR_INVALID_PARAM);
		return CAM_ERR_INVALID_PARAM;
	}
	offset = (SceUInt32)prmBuf[1] | ((SceUInt32)prmBuf[2] << 8) |
	         ((SceUInt32)prmBuf[3] << 16) | ((SceUInt32)prmBuf[4] << 24);
	if (offset >= slot->bmpSize) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3188, CAM_ERR_INVALID_PARAM);
		return CAM_ERR_INVALID_PARAM;
	}

	remain = slot->bmpSize - offset;
	if (remain > 0xFFEEu)
		remain = 0xFFEEu;

	prmBuf[4] = slotId;
	prmBuf[5] = (SceUInt8)slot->devNum;
	memcpy(&prmBuf[6], &slot->bmpSize, 4u);
	memcpy(&prmBuf[10], &offset, 4u);
	memcpy(&prmBuf[14], &remain, 4u);
	memcpy(&prmBuf[18], (const SceUInt8 *)slot->buf + offset, remain);
	*prmLen = 14u + remain;
	return 0;
}

int pdTestCameraCmdClearCapture(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 slotId;
	CamCaptureSlot *slot;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3248, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3255, CAM_ERR_INVALID_ARG, (long)*prmLen);
		return CAM_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3263, CAM_ERR_NOT_STARTED);
		return CAM_ERR_NOT_STARTED;
	}
	slotId = prmBuf[0];
	if (slotId == 0u || slotId > CAM_CAPTURE_MAX) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3269, CAM_ERR_INVALID_PARAM);
		return CAM_ERR_INVALID_PARAM;
	}
	slot = &s_camCaptureSlots[slotId - 1u];
	if (slot->state != 2) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3279, CAM_ERR_INVALID_PARAM);
		return CAM_ERR_INVALID_PARAM;
	}
	slot->state = 0;
	slot->bmpSize = 0;
	return 0;
}

int pdTestCameraCmdGetFailInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 errX = 0, errY = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3310, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3317, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camFailSlot.state != 2) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3324, CAM_ERR_NO_FAIL_IMAGE);
		*prmLen = 0;
		return CAM_ERR_NO_FAIL_IMAGE;
	}

	pdLibCameraImgTestGetErrPos(&errX, &errY);
	memcpy(&prmBuf[4], &s_camFailSlot.errCode, 4u);
	memcpy(&prmBuf[8], &errX, 4u);
	memcpy(&prmBuf[12], &errY, 4u);
	memcpy(&prmBuf[16], &s_camFailSlot.bmpSize, 4u);
	prmBuf[20] = (SceUInt8)s_camFailSlot.devNum;
	*prmLen = 17u;
	return 0;
}

int pdTestCameraCmdReadFailImage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 offset, remain;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3376, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3383, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}
	if (s_camRunning != 1) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3389, CAM_ERR_NOT_STARTED);
		*prmLen = 0;
		return CAM_ERR_NOT_STARTED;
	}
	if (s_camFailSlot.state != 2) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3406, CAM_ERR_NO_FAIL_IMAGE);
		*prmLen = 0;
		return CAM_ERR_NO_FAIL_IMAGE;
	}

	offset = (SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
	         ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24);
	if (offset >= s_camFailSlot.bmpSize) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3413, CAM_ERR_INVALID_PARAM);
		*prmLen = 0;
		return CAM_ERR_INVALID_PARAM;
	}

	remain = s_camFailSlot.bmpSize - offset;
	if (remain > 0xFFF0u)
		remain = 0xFFF0u;

	memcpy(&prmBuf[4], &s_camFailSlot.bmpSize, 4u);
	memcpy(&prmBuf[8], &offset, 4u);
	memcpy(&prmBuf[12], &remain, 4u);
	memcpy(&prmBuf[16], (const SceUInt8 *)s_camFailSlot.buf + offset, remain);
	*prmLen = 12u + remain;
	return 0;
}

static int _cameraExecSimpleCmd(SceUInt8 *prmBuf, SceUInt32 *prmLen, SceUInt32 evBit, int lineBase)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", lineBase, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", lineBase + 7, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = CAM_ERR_INVALID_ARG;
	} else {
		ret = _cameraExecImgTestEvent(evBit);
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdExecWhiteAll(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_WHITE_ALL, 3474);
}

int pdTestCameraCmdSetWhiteDotParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3511, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3518, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt32 val;
		memcpy(&val, prmBuf, 4u);
		ret = pdLibCameraImgSetWhiteDotParam(&val);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3527, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetWhiteSpotParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3558, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 36u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3567, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt32 buf[9];
		memcpy(buf, prmBuf, 36u);
		ret = pdLibCameraImgSetWhiteSpotParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3613, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetWhiteShadingParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3645, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 8u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3652, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt32 buf[2];
		memcpy(buf, prmBuf, 8u);
		ret = pdLibCameraImgSetWhiteShadingParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3670, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdExecWhiteDot(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_WHITE_DOT, 3701);
}

int pdTestCameraCmdExecWhiteSpot(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_WHITE_SPOT, 3737);
}

int pdTestCameraCmdExecWhiteShading(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_WHITE_SHAD, 3774);
}

int pdTestCameraCmdGetWhiteParams(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 dot = 0;
	SceUInt32 spot[9];
	SceUInt32 shading[2];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3815, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3822, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}
	ret = pdLibCameraImgGetWhiteDotParam(&dot);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3835, ret);
		*prmLen = 0;
		return ret;
	}
	memset(spot, 0, sizeof(spot));
	ret = pdLibCameraImgGetWhiteSpotParam(spot);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3848, ret);
		*prmLen = 0;
		return ret;
	}
	memset(shading, 0, sizeof(shading));
	ret = pdLibCameraImgGetWhiteShadingParam(shading);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3861, ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(&prmBuf[4], &dot, 4u);
	memcpy(&prmBuf[8], spot, 36u);
	memcpy(&prmBuf[44], shading, 8u);
	*prmLen = 48u;
	return 0;
}

int pdTestCameraCmdExecColorAll(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_COLOR_ALL, 3892);
}

int pdTestCameraCmdSetColorSquareParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 3931, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 3938, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt32 buf[8];
		memcpy(buf, prmBuf, 32u);
		ret = pdLibCameraImgSetColorSquareParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 3990, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetColorFlareParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4023, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 38u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4030, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt8 buf[40];
		memset(buf, 0, sizeof(buf));
		memcpy(buf, prmBuf, 38u);
		ret = pdLibCameraImgSetColorFlareParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4097, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetColorResoParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4130, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 52u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4137, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt32 buf[13];
		memcpy(buf, prmBuf, 52u);
		ret = pdLibCameraImgSetColorResoParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4214, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetColorRgbParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4247, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 76u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4254, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt32 buf[19];
		memcpy(buf, prmBuf, 76u);
		ret = pdLibCameraImgSetColorRgbParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4366, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetColorSolariParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4400, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 29u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4407, CAM_ERR_INVALID_ARG, (long)*prmLen);
		ret = pdTestTouchMapErrorCode(CAM_ERR_INVALID_ARG);
	} else {
		SceUInt8 buf[32];
		memset(buf, 0, sizeof(buf));
		memcpy(buf, prmBuf, 29u);
		ret = pdLibCameraImgSetColorSolariParam(buf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4460, ret);
			ret = pdTestTouchMapErrorCode(ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdExecColorSquare(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_COLOR_SQ, 4493);
}

int pdTestCameraCmdExecColorFlare(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_COLOR_FLR, 4529);
}

int pdTestCameraCmdExecColorReso(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_COLOR_RESO, 4566);
}

int pdTestCameraCmdExecColorRgb(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_COLOR_RGB, 4605);
}

int pdTestCameraCmdExecColorSolari(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return _cameraExecSimpleCmd(prmBuf, prmLen, CAM_EVTF_EXEC_COLOR_SOL, 4644);
}

int pdTestCameraCmdGetColorParams(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 sq[32], flr[38], reso[52], rgb[76], sol[29];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4687, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4694, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}

	memset(sq, 0, sizeof(sq));
	ret = pdLibCameraImgGetColorSquareParam(sq);
	if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4707, ret); *prmLen = 0; return ret; }

	memset(flr, 0, sizeof(flr));
	ret = pdLibCameraImgGetColorFlareParam(flr);
	if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4721, ret); *prmLen = 0; return ret; }

	memset(reso, 0, sizeof(reso));
	ret = pdLibCameraImgGetColorResoParam(reso);
	if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4734, ret); *prmLen = 0; return ret; }

	memset(rgb, 0, sizeof(rgb));
	ret = pdLibCameraImgGetColorRgbParam(rgb);
	if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4747, ret); *prmLen = 0; return ret; }

	memset(sol, 0, sizeof(sol));
	ret = pdLibCameraImgGetColorSolariParam(sol);
	if (ret < 0) { pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 4760, ret); *prmLen = 0; return ret; }

	memcpy(&prmBuf[4],   sq,   32u);
	memcpy(&prmBuf[36],  flr,  38u);
	memcpy(&prmBuf[74],  reso, 52u);
	memcpy(&prmBuf[126], rgb,  76u);
	memcpy(&prmBuf[202], sol,  29u);
	*prmLen = 227u;
	return 0;
}

int pdTestCameraCmdGetWhiteResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int res;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4788, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4795, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}
	res = pdLibCameraImgGetWhiteResult(&prmBuf[4], 8u);
	*prmLen = (res >= 0) ? (SceUInt32)res : 0u;
	return (res >= 0) ? 0 : CAM_ERR_INVALID_ARG;
}

int pdTestCameraCmdGetColorResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int res;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4829, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 4836, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}
	res = pdLibCameraImgGetColorResult(&prmBuf[4], 28u);
	*prmLen = (res >= 0) ? (SceUInt32)res : 0u;
	return (res >= 0) ? 0 : CAM_ERR_INVALID_ARG;
}

int pdTestCameraCmdSetWhiteAllParams(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4875, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 48u) {
		pdDbgPrint("%s:%d: error: invalid param length ret=0x%08x\n", "cameraTest.c", 4882, CAM_ERR_INVALID_ARG);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}

	{
		SceUInt32 dot, spot[9], shading[2];
		memcpy(&dot, &prmBuf[0], 4u);
		ret = pdLibCameraImgSetWhiteDotParam(&dot);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param white test dot ret=0x%08x\n", "cameraTest.c", 4893, ret);
			*prmLen = 0;
			return ret;
		}
		memcpy(spot, &prmBuf[4], 36u);
		ret = pdLibCameraImgSetWhiteSpotParam(spot);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param white test spot ret=0x%08x\n", "cameraTest.c", 4904, ret);
			*prmLen = 0;
			return ret;
		}
		memcpy(shading, &prmBuf[40], 8u);
		ret = pdLibCameraImgSetWhiteShadingParam(shading);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param white test shading ret=0x%08x\n", "cameraTest.c", 4914, ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdSetColorAllParams(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 4948, CAM_ERR_INVALID_ARG);
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 227u) {
		pdDbgPrint("%s:%d: error: invalid param length ret=0x%08x\n", "cameraTest.c", 4955, CAM_ERR_INVALID_ARG);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}

	{
		SceUInt8 sq[32], flr[40], reso[52], rgb[76], sol[32];
		memcpy(sq, &prmBuf[0], 32u);
		ret = pdLibCameraImgSetColorSquareParam(sq);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param color test square ret=0x%08x\n", "cameraTest.c", 4966, ret);
			*prmLen = 0;
			return ret;
		}
		memset(flr, 0, sizeof(flr));
		memcpy(flr, &prmBuf[32], 38u);
		ret = pdLibCameraImgSetColorFlareParam(flr);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param color test flare ret=0x%08x\n", "cameraTest.c", 4977, ret);
			*prmLen = 0;
			return ret;
		}
		memcpy(reso, &prmBuf[70], 52u);
		ret = pdLibCameraImgSetColorResoParam(reso);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param white test resorution ret=0x%08x\n", "cameraTest.c", 4988, ret);
			*prmLen = 0;
			return ret;
		}
		memcpy(rgb, &prmBuf[122], 76u);
		ret = pdLibCameraImgSetColorRgbParam(rgb);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param white test RGB ret=0x%08x\n", "cameraTest.c", 4999, ret);
			*prmLen = 0;
			return ret;
		}
		memset(sol, 0, sizeof(sol));
		memcpy(sol, &prmBuf[198], 29u);
		ret = pdLibCameraImgSetColorSolariParam(sol);
		if (ret < 0) {
			ret = pdTestTouchMapErrorCode(ret);
			pdDbgPrint("%s:%d: error: invalid param white test solari ret=0x%08x\n", "cameraTest.c", 5010, ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCameraCmdReadRegBurst(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 timeout = 5000000u;
	SceUInt32 outBits = 0;
	SceUInt8 mode, dev;
	int i, ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "cameraTest.c", 5046, CAM_ERR_INVALID_ARG);
		if (prmLen != SCE_NULL) *prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "cameraTest.c", 5053, CAM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}

	mode = prmBuf[0];
	dev  = prmBuf[1];
	if (dev > 1u) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 5062, CAM_ERR_INVALID_PARAM);
		*prmLen = 0;
		return CAM_ERR_INVALID_PARAM;
	}

	if (mode == 0u) {
		if (s_camRunning != 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 5069, CAM_ERR_ALREADY_STARTED);
			*prmLen = 0;
			return CAM_ERR_ALREADY_STARTED;
		}
		ret = _cameraThreadOpen(dev);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%x\n", "cameraTest.c", 5075, ret);
			*prmLen = 0;
			return ret;
		}
		ret = sceKernelWaitEventFlag(s_camCmdEvt, CAM_CMD_ACK_READY, 5u, &outBits, &timeout);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 5085, ret);
			*prmLen = 0;
			return ret;
		}
		s_camRunning = 1;
		ret = _cameraChangeDevice(dev);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _cameraChangeDevice() : 0x%08x\n", "cameraTest.c", 5094, ret);
			*prmLen = 0;
			return ret;
		}
	} else if (mode == 1u) {
		if (s_camRunning != 1) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 5101, CAM_ERR_NOT_STARTED);
			*prmLen = 0;
			return CAM_ERR_NOT_STARTED;
		}
		ret = _cameraChangeDevice(dev);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 5108, ret);
			*prmLen = 0;
			return ret;
		}
	} else if (mode == 2u) {
		if (s_camRunning != 1) {
			pdDbgPrint("%s:%d: error: ret=0x%08x\n", "cameraTest.c", 5115, CAM_ERR_NOT_STARTED);
			*prmLen = 0;
			return CAM_ERR_NOT_STARTED;
		}
	} else {
		pdDbgPrint("%s:%d: error: Invalid parameter : %d\n", "cameraTest.c", 5120, mode);
		*prmLen = 0;
		return CAM_ERR_INVALID_ARG;
	}

	for (i = 0; i < 256; ++i) {
		SceUInt8 val = 0;
		ret = ScePdCamera_4323AC5A(dev, 0x5693u, &val);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: scePdCameraReadRegister() : 0x%08x\n", "cameraTest.c", 5131, ret);
		prmBuf[4 + i] = val;
		sceKernelDelayThread(16600);
	}
	*prmLen = 256u;
	return ret;
}

int pdTestCameraPreview(int dev)
{
	int ret = _cameraThreadOpen(dev);
	if (ret < 0)
		return ret;
	return _cameraChangeDevice((SceUInt32)dev);
}

int pdTestCameraImgAutoTest(int dev, int testType)
{
	(void)dev;
	return _cameraExecImgTestEvent((testType == 0) ? CAM_EVTF_EXEC_WHITE_ALL : CAM_EVTF_EXEC_COLOR_ALL);
}

int pdTestCameraJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                       SceUInt8 *outBuf, SceSize *outLen)
{
	static SceUInt8 s_prm[65568];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;

	if (inLen > 65536u)
		return CAM_ERR_INVALID_ARG;
	if (inBuf != SCE_NULL && inLen > 0u)
		memcpy(s_prm, inBuf, inLen);

	switch (cmd) {
	case 0x0400: ret = pdTestCameraCmdOpen(s_prm, &prmLen); break;
	case 0x0401: ret = pdTestCameraCmdClose(s_prm, &prmLen); break;
	case 0x0402: ret = pdTestCameraCmdSelectDev(s_prm, &prmLen); break;
	case 0x0403: ret = pdTestCameraCmdSetResolution(s_prm, &prmLen); break;
	case 0x0404: ret = pdTestCameraCmdSetFramerate(s_prm, &prmLen); break;
	case 0x0405: ret = pdTestCameraCmdFreeze(s_prm, &prmLen); break;
	case 0x0406: ret = pdTestCameraCmdCapture(s_prm, &prmLen); break;
	case 0x0407: ret = pdTestCameraCmdGetCaptureList(s_prm, &prmLen); break;
	case 0x0408: ret = pdTestCameraCmdReadCapture(s_prm, &prmLen); break;
	case 0x0409: ret = pdTestCameraCmdClearCapture(s_prm, &prmLen); break;
	case 0x040A: ret = pdTestCameraCmdGetFailInfo(s_prm, &prmLen); break;
	case 0x040B: ret = pdTestCameraCmdReadFailImage(s_prm, &prmLen); break;
	case 0x040C: ret = pdTestCameraCmdExecWhiteAll(s_prm, &prmLen); break;
	case 0x040D: ret = pdTestCameraCmdSetWhiteDotParam(s_prm, &prmLen); break;
	case 0x040E: ret = pdTestCameraCmdSetWhiteSpotParam(s_prm, &prmLen); break;
	case 0x040F: ret = pdTestCameraCmdSetWhiteShadingParam(s_prm, &prmLen); break;
	case 0x0410: ret = pdTestCameraCmdExecWhiteDot(s_prm, &prmLen); break;
	case 0x0411: ret = pdTestCameraCmdExecWhiteSpot(s_prm, &prmLen); break;
	case 0x0412: ret = pdTestCameraCmdExecWhiteShading(s_prm, &prmLen); break;
	case 0x0413: ret = pdTestCameraCmdGetWhiteParams(s_prm, &prmLen); break;
	case 0x0414: ret = pdTestCameraCmdExecColorAll(s_prm, &prmLen); break;
	case 0x0415: ret = pdTestCameraCmdSetColorSquareParam(s_prm, &prmLen); break;
	case 0x0416: ret = pdTestCameraCmdSetColorFlareParam(s_prm, &prmLen); break;
	case 0x0417: ret = pdTestCameraCmdSetColorResoParam(s_prm, &prmLen); break;
	case 0x0418: ret = pdTestCameraCmdSetColorRgbParam(s_prm, &prmLen); break;
	case 0x0419: ret = pdTestCameraCmdSetColorSolariParam(s_prm, &prmLen); break;
	case 0x041A: ret = pdTestCameraCmdExecColorSquare(s_prm, &prmLen); break;
	case 0x041B: ret = pdTestCameraCmdExecColorFlare(s_prm, &prmLen); break;
	case 0x041C: ret = pdTestCameraCmdExecColorReso(s_prm, &prmLen); break;
	case 0x041D: ret = pdTestCameraCmdExecColorRgb(s_prm, &prmLen); break;
	case 0x041E: ret = pdTestCameraCmdExecColorSolari(s_prm, &prmLen); break;
	case 0x041F: ret = pdTestCameraCmdGetColorParams(s_prm, &prmLen); break;
	case 0x0420: ret = pdTestCameraCmdGetWhiteResult(s_prm, &prmLen); break;
	case 0x0421: ret = pdTestCameraCmdGetColorResult(s_prm, &prmLen); break;
	case 0x0422: ret = pdTestCameraCmdSetWhiteAllParams(s_prm, &prmLen); break;
	case 0x0423: ret = pdTestCameraCmdSetColorAllParams(s_prm, &prmLen); break;
	case 0x0424: ret = pdTestCameraCmdReadRegBurst(s_prm, &prmLen); break;
	default:     return CAM_ERR_INVALID_ARG;
	}

	if (outBuf != SCE_NULL && outLen != SCE_NULL && prmLen > 0u) {
		memcpy(outBuf, &s_prm[4], prmLen);
		*outLen = prmLen;
	} else if (outLen != SCE_NULL) {
		*outLen = 0;
	}
	return ret;
}
