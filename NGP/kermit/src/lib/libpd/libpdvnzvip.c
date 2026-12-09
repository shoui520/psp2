/*
 * NGP/kermit/src/lib/libpd/libpdvnzvip.c
 *
 * Factory VNZ-VIP (CodecEngine + AVC/MPEG-4 video encode/decode + audio)
 * multimedia stress controller used for power-consumption and GPU load tests.
 */

#include "vnzvip_internal.h"

typedef struct PdVnzVideoSlot {
	SceUID        threadId;
	SceUID        evfId;
	SceInt32      lastErr;
	SceUInt32     reserved0C;
	PdVnzVdispCtx vdisp;
} PdVnzVideoSlot;

typedef struct PdVnzAudioStartParam {
	SceInt32    mode;       /* 0 = MP3, 1 = AT9 */
	const char *filePath;
} PdVnzAudioStartParam;

volatile SceInt32 g_pdVnzStopVideo  = 0;
volatile SceInt32 g_pdVnzStopAudio  = 0;
volatile SceInt32 g_pdVnzDispEnable = 0;

static SceInt32       s_videoStartCnt = 0;
static SceInt32       s_nonAvcCount   = 0;
static SceUID         s_audioThreadId = -1;
static PdVnzVideoSlot s_videoSlots[2];
static char           s_streamPath[128];
static char           s_infoPath[128];
static char           s_audioPath[128];

static int _videoDecThread(SceSize args, void *argp)
{
	PdVnzVipStartParam param;
	PdVnzVideoDecCtx avcCtx;
	PdVnzVideoDecCtx m4vCtx;
	char localStream[128];
	char localInfo[128];
	SceInt32 slotIdx = s_videoStartCnt;
	PdVnzVideoSlot *slot = &s_videoSlots[slotIdx];
	int ret;

	(void)args;
	PD_LOG_DBG("libpdvnzvip.c", 501, "_videoDecThread() start\n");

	memcpy(&param, argp, sizeof(param));
	memset(&avcCtx, 0, sizeof(avcCtx));
	memset(&m4vCtx, 0, sizeof(m4vCtx));
	memset(&slot->vdisp, 0, sizeof(slot->vdisp));

	if (param.filePath != SCE_NULL) {
		memcpy(localStream, s_streamPath, sizeof(localStream));
		memcpy(localInfo,   s_infoPath,   sizeof(localInfo));
	}

	if (param.mode == 0) {
		avcCtx.codecType = VNZ_CODEC_AVC_DEC;
		if (param.filePath != SCE_NULL) {
			ret = pdVnzDecInit(&avcCtx, &slot->vdisp, localStream, localInfo,
			                   VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
			                   (SceUInt32)param.width, (SceUInt32)param.height, (SceUInt32)param.refFrames,
			                   SCE_NULL, 0, SCE_NULL, 0x500000u);
		} else {
			ret = pdVnzDecInit(&avcCtx, &slot->vdisp, SCE_NULL, SCE_NULL,
			                   VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
			                   (SceUInt32)param.width, (SceUInt32)param.height, (SceUInt32)param.refFrames,
			                   param.streamBuf, (SceUInt32)param.streamSize,
			                   param.infoBuf, (SceUInt32)param.infoSize);
		}
	} else if (param.mode == 2) {
		m4vCtx.codecType = VNZ_CODEC_MPEG4_DEC;
		s_nonAvcCount++;
		if (param.filePath != SCE_NULL) {
			ret = pdVnzM4vDecInit(&m4vCtx, &slot->vdisp, localStream, localInfo,
			                      VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
			                      (SceUInt32)param.width, (SceUInt32)param.height, (SceUInt32)param.refFrames,
			                      SCE_NULL, 0, SCE_NULL, (SceUInt32)param.infoSize);
		} else {
			ret = pdVnzM4vDecInit(&m4vCtx, &slot->vdisp, SCE_NULL, SCE_NULL,
			                      VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
			                      (SceUInt32)param.width, (SceUInt32)param.height, (SceUInt32)param.refFrames,
			                      param.streamBuf, (SceUInt32)param.streamSize,
			                      param.infoBuf, (SceUInt32)param.infoSize);
		}
	} else {
		avcCtx.codecType = VNZ_CODEC_MPEG4_DEC;
		s_nonAvcCount++;
		if (param.filePath != SCE_NULL) {
			ret = pdVnzDecInit(&avcCtx, &slot->vdisp, localStream, localInfo,
			                   VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
			                   (SceUInt32)param.width, (SceUInt32)param.height, (SceUInt32)param.refFrames,
			                   SCE_NULL, 0, SCE_NULL, 0x500000u);
		} else {
			ret = pdVnzDecInit(&avcCtx, &slot->vdisp, SCE_NULL, SCE_NULL,
			                   VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
			                   (SceUInt32)param.width, (SceUInt32)param.height, (SceUInt32)param.refFrames,
			                   param.streamBuf, (SceUInt32)param.streamSize,
			                   param.infoBuf, (SceUInt32)param.infoSize);
		}
	}

	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 564, "decInit(), ret=0x%08x\n", ret);
		goto finish;
	}

	ret = pdVnzVdispStart(&slot->vdisp, param.reserved);
	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 571, "vdispStart(), ret=0x%08x\n", ret);
	} else {
		ret = sceKernelSetEventFlag(slot->evfId, 1u);
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 578, "sceKernelSetEventFlag(), ret=0x%08x\n", ret);
		} else if (param.mode == 2) {
			do {
				ret = pdVnzM4vDecDecode(&m4vCtx, &slot->vdisp);
				if (ret < 0)
					PD_LOG_ERR("libpdvnzvip.c", 592, "decDecode(), ret=0x%08x\n", ret);
			} while (g_pdVnzStopVideo == 0);
		} else {
			do {
				ret = pdVnzDecDecode(&avcCtx, &slot->vdisp);
				if (ret < 0)
					PD_LOG_ERR("libpdvnzvip.c", 592, "decDecode(), ret=0x%08x\n", ret);
			} while (g_pdVnzStopVideo == 0);
		}

		pdVnzVdispSetState(&slot->vdisp, 5);
		{
			int er = pdVnzVdispEnd(&slot->vdisp);
			if (er < 0) {
				PD_LOG_ERR("libpdvnzvip.c", 606, "vdispEnd(), ret=0x%08x\n", er);
				ret = er;
			}
		}
	}

	{
		int tr = (param.mode == 2) ? pdVnzM4vDecTerm(&m4vCtx) : pdVnzDecTerm(&avcCtx);
		if (tr < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 620, "decTerm(), ret=0x%08x\n", tr);
			ret = tr;
		}
	}

finish:
	slot->lastErr = ret;
	if (param.mode != 0)
		s_nonAvcCount--;
	sceKernelExitThread(ret);
	return ret;
}

static int _videoEncThread(SceSize args, void *argp)
{
	const PdVnzVipStartParam *param = (const PdVnzVipStartParam *)argp;
	PdVnzVideoEncCtx encCtx;
	SceInt32 slotIdx = s_videoStartCnt;
	PdVnzVideoSlot *slot = &s_videoSlots[slotIdx];
	int ret;

	(void)args;
	memset(&encCtx, 0, sizeof(encCtx));
	memset(&slot->vdisp, 0, sizeof(slot->vdisp));
	s_nonAvcCount++;

	ret = pdVnzEncInit(&encCtx, &slot->vdisp,
	                   VNZ_FRAME_PITCH, VNZ_FRAME_WIDTH, VNZ_FRAME_HEIGHT,
	                   640, 640, 480, 640, 480, 1,
	                   640, 640, 480, 640, 480,
	                   1500000, 1800000, 4, 0x500000u);
	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 433, "encInit(), ret=0x%08x\n", ret);
		goto finish;
	}

	ret = pdVnzVdispStart(&slot->vdisp, param != SCE_NULL ? param->reserved : 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 440, "vdispStart(), ret=0x%08x\n", ret);
	} else {
		ret = sceKernelSetEventFlag(slot->evfId, 1u);
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 447, "sceKernelSetEventFlag(), ret=0x%08x\n", ret);
		} else {
			do {
				ret = pdVnzEncEncode(&encCtx, &slot->vdisp);
				if (ret < 0)
					PD_LOG_ERR("libpdvnzvip.c", 455, "encEncode(), ret=0x%08x\n", ret);
			} while (g_pdVnzStopVideo == 0);
		}

		pdVnzVdispSetState(&slot->vdisp, 5);
		{
			int er = pdVnzVdispEnd(&slot->vdisp);
			if (er < 0) {
				PD_LOG_ERR("libpdvnzvip.c", 469, "vdispEnd(), ret=0x%08x\n", er);
				ret = er;
			}
		}
	}

	{
		int tr = pdVnzEncTerm(&encCtx);
		if (tr < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 476, "decTerm(), ret=0x%08x\n", tr);
			ret = tr;
		}
	}

finish:
	slot->lastErr = ret;
	s_nonAvcCount--;
	sceKernelExitThread(ret);
	return ret;
}

static int _audioDecThread(SceSize args, void *argp)
{
	const PdVnzAudioStartParam *param = (const PdVnzAudioStartParam *)argp;
	SceUInt32 codecType;
	int ret = VNZ_ERR_INVALID_ARG;

	(void)args;
	PD_LOG_DBG("libpdvnzvip.c", 645, "_audioDecThread() start\n");

	if (param->mode == 0) {
		codecType = VNZ_AUDIO_MP3;
	} else if (param->mode == 1) {
		codecType = VNZ_AUDIO_AT9;
	} else {
		PD_LOG_ERR("libpdvnzvip.c", 654, "invalid audio mode=%d\n", param->mode);
		sceKernelExitThread(ret);
		return ret;
	}

	do {
		ret = pdVnzAudioLibInit(codecType, s_audioPath);
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 663, "audioInit(), ret=0x%08x\n", ret);
			break;
		}
		ret = pdVnzAudioMain();
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 671, "audioMain(), ret=0x%08x\n", ret);
			pdVnzAudioLibTerm();
			break;
		}
		ret = pdVnzAudioLibTerm();
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 679, "audioTerm(), ret=0x%08x\n", ret);
			break;
		}
	} while (g_pdVnzStopAudio == 0);

	PD_LOG_DBG("libpdvnzvip.c", 687, "_audioDecThread() end, ret=0x%08x\n", ret);
	sceKernelExitThread(ret);
	return ret;
}

int pdLibVnzVipVideoStart(const PdVnzVipStartParam *param)
{
	SceKernelThreadEntry entry;
	PdVnzVideoSlot *slot;
	SceUInt32 timeout = 2000000;
	SceUInt32 outBits = 0;
	char name[64];
	int ret;

	if (s_videoStartCnt > 1) {
		PD_LOG_ERR("libpdvnzvip.c", 78, "Video Staret Max Over, startCnt=%d\n", s_videoStartCnt);
		return VNZ_ERR_MAX_OVER;
	}

	if ((SceUInt32)(param->mode - 1) <= 2u && s_nonAvcCount != 0)
		return VNZ_ERR_MAX_OVER;

	slot = &s_videoSlots[s_videoStartCnt];
	memset(slot, 0, sizeof(*slot));
	slot->threadId = -1;
	slot->evfId    = -1;

	if (param->mode == 3) {
		if (param->filePath != SCE_NULL || param->streamBuf != SCE_NULL || param->infoBuf != SCE_NULL) {
			PD_LOG_ERR("libpdvnzvip.c", 99, "encode filename or dataAddress Error\n");
			return VNZ_ERR_INVALID_ARG;
		}
		entry = _videoEncThread;
	} else {
		if (param->filePath != SCE_NULL) {
			memset(s_streamPath, 0, sizeof(s_streamPath));
			memset(s_infoPath,   0, sizeof(s_infoPath));
			strncpy(s_streamPath, param->filePath, 121);
			sprintf(s_infoPath, "%s%s", s_streamPath, ".info");
		} else if (param->streamBuf == SCE_NULL || param->infoBuf == SCE_NULL) {
			PD_LOG_ERR("libpdvnzvip.c", 114, "param Null Error\n");
			return VNZ_ERR_INVALID_ARG;
		}
		entry = _videoDecThread;
	}

	memset(name, 0, sizeof(name));
	sprintf(name, "pdLibVnzVipVideo_%d", s_videoStartCnt);

	ret = sceKernelCreateEventFlag(name, 0x1000, 0, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 135, "sceKernelCreateEventFlag() ret=0x%x\n", ret);
		return ret;
	}
	slot->evfId = ret;

	ret = sceKernelCreateThread(name, entry, 0x10000100, 0x100000u, 0, 0x70000, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 147, "sceKernelCreateThread(), ret=0x%08x\n", ret);
		return ret;
	}
	g_pdVnzStopVideo = 0;
	slot->threadId   = ret;

	ret = sceKernelStartThread(slot->threadId, sizeof(*param), (void *)param);
	if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 155, "sceKernelStartThread(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = sceKernelWaitEventFlag(slot->evfId, 1u, 5u, &outBits, &timeout);
	if (slot->lastErr < 0) {
		ret = slot->lastErr;
		slot->lastErr = 0;
	} else if (ret < 0) {
		PD_LOG_ERR("libpdvnzvip.c", 169, "sceKernelWaitEventFlag(), ret=0x%08x\n", ret);
	}

	s_videoStartCnt++;
	return ret;
}

int pdLibVnzVipVideoStop(void)
{
	SceInt32 total = s_videoStartCnt;
	SceUInt32 timeout = 15000000;
	int firstErr = 0;
	int i;

	if (total == 0) {
		PD_LOG_ERR("libpdvnzvip.c", 189, "Video Non Start\n");
		return VNZ_ERR_NOT_STARTED;
	}

	g_pdVnzStopVideo = 1;
	for (i = 0; i < total; ++i) {
		PdVnzVideoSlot *slot = &s_videoSlots[i];
		if (slot->threadId != -1) {
			int wr = sceKernelWaitThreadEnd(slot->threadId, SCE_NULL, &timeout);
			if (slot->lastErr < 0) {
				if (firstErr == 0)
					firstErr = slot->lastErr;
				slot->lastErr = 0;
			} else if (wr < 0) {
				PD_LOG_ERR("libpdvnzvip.c", 212, "sceKernelWaitThreadEnd(), ret=0x%08x\n", wr);
				if (firstErr == 0)
					firstErr = wr;
			}

			{
				int dr = sceKernelDeleteThread(slot->threadId);
				if (dr < 0) {
					if (firstErr == 0)
						firstErr = dr;
					PD_LOG_ERR("libpdvnzvip.c", 220, "sceKernelDeleteThreadEnd(), ret=0x%08x\n", dr);
				} else {
					slot->threadId = -1;
					s_videoStartCnt--;
				}
			}
		}

		if (slot->evfId != -1) {
			int er = sceKernelDeleteEventFlag(slot->evfId);
			if (er < 0) {
				if (firstErr == 0)
					firstErr = er;
				PD_LOG_ERR("libpdvnzvip.c", 234, "sceKernelDeleteEventFlag(), ret=0x%08x\n", er);
			} else {
				slot->evfId = -1;
			}
		}
	}

	return firstErr;
}

int pdLibVnzVipDispOn(void)
{
	g_pdVnzDispEnable = 1;
	return 0;
}

int pdLibVnzVipDispOff(void)
{
	g_pdVnzDispEnable = 0;
	return 0;
}

int pdLibVnzVipGetFrame(void *dstBuf, SceSize size)
{
	PdVnzVdispCtx *vdisp = &s_videoSlots[0].vdisp;

	if (vdisp->state == 5 || vdisp->state == 0)
		return 0;

	sceKernelLockLwMutex(&vdisp->lwMutex, 1, SCE_NULL);
	if (vdisp->fbBase != SCE_NULL)
		memcpy(dstBuf, vdisp->fbBase + (VNZ_FRAME_BUF_SIZE * (SceUInt32)vdisp->readIdx), size);
	sceKernelUnlockLwMutex(&vdisp->lwMutex, 1);
	return 0;
}

int pdLibVnzVipGetStartCount(void)
{
	return s_videoStartCnt;
}

int pdLibVnzVipGetCount(int mode, int *outCnt)
{
	if (mode > 0 && outCnt != SCE_NULL) {
		outCnt[0] = s_videoSlots[0].vdisp.frameCount;
		if (mode != 1)
			outCnt[1] = s_videoSlots[1].vdisp.frameCount;
	}
	return 0;
}

int pdLibVnzVipAudioStart(const void *param)
{
	const PdVnzAudioStartParam *ap = (const PdVnzAudioStartParam *)param;
	int ret;

	if (s_audioThreadId >= 0) {
		ret = VNZ_ERR_MAX_OVER;
		PD_LOG_ERR("libpdvnzvip.c", 316, "Audio Staret Max Over, thId=0x%08x\n", s_audioThreadId);
	} else {
		memset(s_audioPath, 0, sizeof(s_audioPath));
		strncpy(s_audioPath, ap->filePath, sizeof(s_audioPath));
		PD_LOG_DBG("libpdvnzvip.c", 324, "pdLibVnzVipAudioStart() Start\n");
		ret = sceKernelCreateThread("pdLibVnzVipAudio", _audioDecThread,
		                            0x10000100, 0x40000u, 0, 0x70000, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 332, "sceKernelCreateThread(), ret=0x%08x\n", ret);
		} else {
			s_audioThreadId  = ret;
			g_pdVnzStopAudio = 0;
			ret = sceKernelStartThread(s_audioThreadId, sizeof(*ap), (void *)ap);
			if (ret < 0)
				PD_LOG_ERR("libpdvnzvip.c", 340, "sceKernelStartThread(), ret=0x%08x\n", ret);
		}
	}

	PD_LOG_DBG("libpdvnzvip.c", 345, "pdLibVnzVipAudioStart() End, ret=0x%x\n", ret);
	return ret;
}

int pdLibVnzVipAudioStop(void)
{
	SceUInt32 timeout = 10000000;
	int ret;

	PD_LOG_DBG("libpdvnzvip.c", 357, "pdLibVnzVipAudioStop() Start\n");
	g_pdVnzStopAudio = 1;
	if (s_audioThreadId < 0) {
		ret = VNZ_ERR_NOT_STARTED;
	} else {
		ret = sceKernelWaitThreadEnd(s_audioThreadId, SCE_NULL, &timeout);
		if (ret < 0) {
			PD_LOG_ERR("libpdvnzvip.c", 366, "sceKernelWaitThreadEnd(), ret=0x%08x\n", ret);
		} else {
			ret = sceKernelDeleteThread(s_audioThreadId);
			if (ret < 0)
				PD_LOG_ERR("libpdvnzvip.c", 372, "sceKernelDeleteThread(), ret=0x%08x\n", ret);
			else
				s_audioThreadId = -1;
		}
	}

	PD_LOG_DBG("libpdvnzvip.c", 379, "pdLibVnzVipAudioStop() End, ret=0x%x\n", ret);
	return ret;
}

int pdLibVnzVipStopAll(void)
{
	if (s_videoStartCnt > 0)
		pdLibVnzVipVideoStop();
	if (s_audioThreadId >= 0)
		pdLibVnzVipAudioStop();
	return 0;
}

int pdLibVnzVipInit(void)
{
	return 0;
}

int pdLibVnzVipTerm(void)
{
	return pdLibVnzVipStopAll();
}

int pdLibVnzVipStartDecode(const char *filePath, int codecType)
{
	PdVnzVipStartParam p;

	memset(&p, 0, sizeof(p));
	p.mode     = codecType;
	p.filePath = filePath;
	p.width    = 960;
	p.height   = 544;
	return pdLibVnzVipVideoStart(&p);
}

int pdLibVnzVipStopDecode(void)
{
	return pdLibVnzVipVideoStop();
}

int pdLibVideoEncStop(int mode)
{
	(void)mode;
	return pdLibVnzVipVideoStop();
}

int pdLibVideoDecStop(void)
{
	return pdLibVnzVipVideoStop();
}
