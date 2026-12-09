/*
 * NGP/kermit/src/lib/libpd/video/encode.c
 *
 * VNZ-VIP hardware AVC video encoder over SceVideoenc, SceAvcenc & SceCodecEngine.
 */

#include "vnzvip_internal.h"

#define ENC_CLEANUP_LIB        0x001
#define ENC_CLEANUP_UNMAP_BLK  0x004
#define ENC_CLEANUP_CE         0x010
#define ENC_CLEANUP_YUV_BUF    0x020
#define ENC_CLEANUP_PIC_BUF    0x040
#define ENC_CLEANUP_ENCODER    0x100

#define ENC_ERR_AGAIN          ((int)0x8062800A)

typedef struct AvcencInitParam {
	SceUInt32 size;
	SceUInt32 maxWidth;
	SceUInt32 maxHeight;
	SceUInt32 mode;
	SceUInt32 numStreams;
} AvcencInitParam;

typedef struct AvcencQueryParam {
	SceUInt32 encPitch;
	SceUInt32 encWidth;
	SceUInt32 encHeight;
	SceUInt32 outWidth;
	SceUInt32 outHeight;
	SceUInt32 reserved14;
	SceUInt32 bitrate;
	SceUInt32 maxBitrate;
	SceUInt8  preset;
	SceUInt8  level;
	SceUInt16 reserved22;
	SceUInt32 extra[4];
} AvcencQueryParam;

typedef struct AvcencMemInfo {
	SceUInt32 ctxMemSize;
	SceUInt32 frameMemSize;
	SceUInt32 esBufSize;
} AvcencMemInfo;

typedef struct AvcencFrameBuf {
	SceUInt32 size;
	SceUInt32 format;
	SceUInt32 pitch;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt32 reserved14[4];
	void     *base;
	SceUInt32 reserved28;
	SceUInt32 flags;
} AvcencFrameBuf;

typedef struct AvcencOutputEntry {
	SceUInt32 size;
	SceUInt32 dtsSec;
	SceUInt32 dtsSub;
	SceUInt32 dtsScale;
	SceUInt32 ptsSec;
	SceUInt32 ptsSub;
	SceUInt32 ptsScale;
	void     *esBuf;
	SceUInt32 esSize;
	SceUInt8  nalCount;
	SceUInt8  picType;
	SceUInt16 pad26;
} AvcencOutputEntry;

typedef struct AvcencOutputArray {
	SceUInt32          numOfOutput;
	SceUInt32          numOfElm;
	AvcencOutputEntry **pEntries;
	SceUInt32          reserved0C;
} AvcencOutputArray;

static SceUInt32 s_encBitrate = 0;

static int enc_cleanup(PdVnzVideoEncCtx *ctx, SceUInt32 mask)
{
	if ((mask & ENC_CLEANUP_ENCODER) != 0)
		sceAvcencDeleteEncoder(ctx->encCtrl);
	if ((mask & ENC_CLEANUP_LIB) != 0)
		sceVideoencTermLibrary(VNZ_CODEC_AVC_ENC);

	if ((mask & ENC_CLEANUP_CE) != 0) {
		if (ctx->vaVideoencCtx != 0) {
			sceCodecEngineFreeMemoryFromUnmapMemBlock(ctx->ceUid, ctx->vaVideoencCtx);
			ctx->vaVideoencCtx = 0;
		}
		if (ctx->vaAvcencCtx != 0) {
			sceCodecEngineFreeMemoryFromUnmapMemBlock(ctx->ceUid, ctx->vaAvcencCtx);
			ctx->vaAvcencCtx = 0;
		}
		if (ctx->vaAvcencFrame != 0) {
			sceCodecEngineFreeMemoryFromUnmapMemBlock(ctx->ceUid, ctx->vaAvcencFrame);
			ctx->vaAvcencFrame = 0;
		}
		sceCodecEngineCloseUnmapMemBlock(ctx->ceUid);
		ctx->ceUid = 0;
	}

	if ((mask & ENC_CLEANUP_UNMAP_BLK) != 0 && ctx->unmapMemUid >= 0)
		sceKernelFreeMemBlock(ctx->unmapMemUid);

	if ((mask & ENC_CLEANUP_PIC_BUF) != 0) {
		if (ctx->picBufUid >= 0)
			sceKernelFreeMemBlock(ctx->picBufUid);
		ctx->picBufBase = SCE_NULL;
	}
	if ((mask & ENC_CLEANUP_YUV_BUF) != 0) {
		if (ctx->inputYuvUid >= 0)
			sceKernelFreeMemBlock(ctx->inputYuvUid);
		ctx->inputYuvBase = SCE_NULL;
	}

	if (ctx->workBuf != SCE_NULL) { free(ctx->workBuf); ctx->workBuf = SCE_NULL; }
	if (ctx->esBuf != SCE_NULL)   { free(ctx->esBuf);   ctx->esBuf = SCE_NULL; }
	if (ctx->nalBuf != SCE_NULL)  { free(ctx->nalBuf);  ctx->nalBuf = SCE_NULL; }

	if (ctx->evfId >= 0) {
		int r = sceKernelDeleteEventFlag(ctx->evfId);
		ctx->evfId = -1;
		return r;
	}
	return 0;
}

int pdVnzEncInit(PdVnzVideoEncCtx *ctx, PdVnzVdispCtx *vdisp,
                 SceUInt32 dispPitch, SceUInt32 dispWidth, SceUInt32 dispHeight,
                 SceUInt32 srcPitch, SceUInt32 srcWidth, SceUInt32 srcHeight,
                 SceUInt32 maxW, SceUInt32 maxH, SceUInt32 mode,
                 SceUInt32 encPitch, SceUInt32 encWidth, SceUInt32 encHeight,
                 SceUInt32 outW, SceUInt32 outH,
                 SceUInt32 bitrate, SceUInt32 maxBitrate, SceUInt8 level, SceUInt32 bufSize)
{
	AvcencInitParam initParam;
	AvcencQueryParam queryParam;
	AvcencMemInfo memInfo;
	SceUInt32 libMemSize = 0;
	SceUInt32 unmapMemParam[5];
	void *base = SCE_NULL;
	SceSize unmapSize, yuvSize, picSize;
	SceUInt8 *p;
	SceSize i;
	int ret;

	ctx->evfId        = -1;
	ctx->inputYuvUid  = -1;
	ctx->esBuf        = SCE_NULL;
	ctx->nalBuf       = SCE_NULL;
	ctx->inputYuvBase = SCE_NULL;

	ctx->evfId = sceKernelCreateEventFlag("encEventFlag", 0x1000, 1, SCE_NULL);
	if (ctx->evfId < 0) {
		PD_LOG_ERR("video/encode.c", 184, "* %s: ERROR! sceKernelCreateEventFlag() 0x%08x\n",
		           "encInit", ctx->evfId);
		return ctx->evfId;
	}
	vdisp->evfId = ctx->evfId;

	ctx->dispPitch   = dispPitch;
	ctx->dispWidth   = dispWidth;
	ctx->dispHeight  = dispHeight;
	ctx->srcPitch    = srcPitch;
	ctx->srcWidth    = srcWidth;
	ctx->srcHeight   = srcHeight;
	ctx->encPitch    = encPitch;
	ctx->encWidth    = encWidth;
	ctx->encHeight   = encHeight;
	ctx->presetLevel = level;
	s_encBitrate     = bitrate;

	memset(&initParam, 0, sizeof(initParam));
	initParam.size       = sizeof(initParam);
	initParam.maxWidth   = maxW;
	initParam.maxHeight  = maxH;
	initParam.mode       = mode;
	initParam.numStreams = 1;

	memset(&queryParam, 0, sizeof(queryParam));
	queryParam.encPitch   = encPitch;
	queryParam.encWidth   = encWidth;
	queryParam.encHeight  = encHeight;
	queryParam.outWidth   = outW;
	queryParam.outHeight  = outH;
	queryParam.bitrate    = bitrate;
	queryParam.maxBitrate = maxBitrate;
	queryParam.preset     = 3;
	queryParam.level      = level;

	memset(ctx->infoHeader, 0, sizeof(ctx->infoHeader));
	memset(ctx->infoEntry, 0, sizeof(ctx->infoEntry));
	ctx->infoHeader[0] = 0x49464E42u; /* 'BNFI' */
	ctx->infoHeader[1] = 0x31303030u; /* '0001' */

	ret = sceVideoencQueryMemSize(VNZ_CODEC_AVC_ENC, 0, &initParam, &libMemSize);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 260, "* %s: ERROR! sceVideoencQueryMemSize() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, 0);
		return ret;
	}

	ret = sceAvcencSetAvailablePreset(VNZ_CODEC_AVC_ENC, 3);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 277, "* %s: ERROR! sceAvcencSetAvailablePreset() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, 0);
		return ret;
	}

	memset(&memInfo, 0, sizeof(memInfo));
	ret = sceAvcencQueryEncoderMemSize(VNZ_CODEC_AVC_ENC, &queryParam, &memInfo);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 285, "* %s: ERROR! sceAvcencQueryEncoderMemSize() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, 0);
		return ret;
	}

	ctx->workBufSize  = 1024;
	ctx->nalBufSize   = memInfo.esBufSize;
	ctx->esBufSize    = (bufSize + 0xFFFFFu) & ~0xFFFFFu;
	ctx->esBuf        = malloc(ctx->esBufSize);
	if (ctx->esBuf == SCE_NULL) {
		PD_LOG_ERR("video/encode.c", 303, "* %s: ERROR! sceKernelGetMemBlockBase() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, 0);
		return -1;
	}

	ctx->workBuf = malloc(ctx->workBufSize);
	if (ctx->workBuf == SCE_NULL) {
		PD_LOG_ERR("video/encode.c", 310, "* %s: ERROR! sceKernelGetMemBlockBase() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, 0);
		return -1;
	}

	ctx->nalBuf = malloc(ctx->nalBufSize);
	if (ctx->nalBuf == SCE_NULL) {
		PD_LOG_ERR("video/encode.c", 317, "* %s: ERROR! sceKernelGetMemBlockBase() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, 0);
		return -1;
	}

	ctx->frameMemSize = memInfo.frameMemSize;
	memset(ctx->encCtrl, 0, sizeof(ctx->encCtrl));
	ctx->encCtrl[5] = (SceUInt32)(uintptr_t)ctx->workBuf;
	ctx->encCtrl[6] = ctx->workBufSize;

	unmapSize = (memInfo.frameMemSize + libMemSize + memInfo.ctxMemSize + 0x1FFFFFu) & ~0xFFFFFu;
	ctx->unmapMemUid = sceKernelAllocMemBlock("encoderUnmapMemBlock", 0x0D808060u, unmapSize, SCE_NULL);
	if (ctx->unmapMemUid < 0) {
		PD_LOG_ERR("video/encode.c", 342,
		           "* %s: ERROR! sceKernelAllocMemBlock() encoderUnmapMemBlock 0x%08x\n",
		           "encInit", ctx->unmapMemUid);
		enc_cleanup(ctx, 0);
		return -1;
	}

	ret = sceKernelGetMemBlockBase(ctx->unmapMemUid, &base);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 351, "* %s: ERROR! sceKernelGetMemBlockBase() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, ENC_CLEANUP_UNMAP_BLK);
		return -1;
	}

	ctx->ceUid = sceCodecEngineOpenUnmapMemBlock(base, unmapSize);
	if (ctx->ceUid < 0) {
		PD_LOG_ERR("video/encode.c", 358, "* %s: ERROR! sceCodecEngineOpenUnmapMemBlock() 0x%08x\n",
		           "encInit", ctx->ceUid);
		enc_cleanup(ctx, ENC_CLEANUP_UNMAP_BLK);
		return -1;
	}

	ctx->vaVideoencCtx = sceCodecEngineAllocMemoryFromUnmapMemBlock(ctx->ceUid, libMemSize, 0x40000);
	if (ctx->vaVideoencCtx == 0) {
		PD_LOG_ERR("video/encode.c", 372,
		           "* %s: ERROR! sceCodecEngineAllocMemoryFromUnmapMemBlock() vaVideoencContext 0x%08x\n",
		           "encInit", 0);
		enc_cleanup(ctx, ENC_CLEANUP_UNMAP_BLK | ENC_CLEANUP_CE);
		return -1;
	}

	ctx->vaAvcencCtx = sceCodecEngineAllocMemoryFromUnmapMemBlock(ctx->ceUid, memInfo.ctxMemSize, 0x40000);
	if (ctx->vaAvcencCtx == 0) {
		PD_LOG_ERR("video/encode.c", 380,
		           "* %s: ERROR! sceCodecEngineAllocMemoryFromUnmapMemBlock() vaAvcencContext 0x%08x\n",
		           "encInit", 0);
		enc_cleanup(ctx, ENC_CLEANUP_UNMAP_BLK | ENC_CLEANUP_CE);
		return -1;
	}

	ctx->vaAvcencFrame = sceCodecEngineAllocMemoryFromUnmapMemBlock(ctx->ceUid, memInfo.frameMemSize, 0x40000);
	if (ctx->vaAvcencFrame == 0) {
		PD_LOG_ERR("video/encode.c", 388,
		           "* %s: ERROR! sceCodecEngineAllocMemoryFromUnmapMemBlock() vaAvcencFrame 0x%08x\n",
		           "encInit", 0);
		enc_cleanup(ctx, ENC_CLEANUP_UNMAP_BLK | ENC_CLEANUP_CE);
		return -1;
	}

	ctx->encCtrl[1] = ctx->vaAvcencCtx;
	ctx->encCtrl[2] = memInfo.ctxMemSize;
	ctx->encCtrl[3] = ctx->vaAvcencFrame;
	ctx->encCtrl[4] = memInfo.frameMemSize;

	memset(unmapMemParam, 0, sizeof(unmapMemParam));
	unmapMemParam[3] = ctx->vaVideoencCtx;
	unmapMemParam[4] = libMemSize;

	ret = sceVideoencInitLibraryWithUnmapMem(VNZ_CODEC_AVC_ENC, unmapMemParam, 0, &initParam);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 410,
		           "* %s: ERROR! sceVideoencInitLibraryWithUnmapMem() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, ENC_CLEANUP_UNMAP_BLK | ENC_CLEANUP_CE);
		return ret;
	}

	ret = sceAvcencCreateEncoder(VNZ_CODEC_AVC_ENC, ctx->encCtrl, &queryParam);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 459, "* %s: ERROR! sceAvcencCreateEncoder() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, ENC_CLEANUP_LIB | ENC_CLEANUP_UNMAP_BLK | ENC_CLEANUP_CE);
		return ret;
	}

	yuvSize = (((((srcPitch + 31u) & ~31u) * 15u * srcHeight) >> 1) + 0xFFFFFu) & ~0xFFFFFu;
	ctx->inputYuvUid = sceKernelAllocMemBlock("inputYuvFrameBuf",
	                                          SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
	                                          yuvSize, SCE_NULL);
	if (ctx->inputYuvUid < 0) {
		PD_LOG_ERR("video/encode.c", 472, "* %s: ERROR! sceKernelAllocMemBlock() 0x%08x\n",
		           "encInit", ctx->inputYuvUid);
		enc_cleanup(ctx, ENC_CLEANUP_ENCODER | ENC_CLEANUP_LIB | ENC_CLEANUP_UNMAP_BLK | ENC_CLEANUP_CE);
		return -1;
	}

	ret = sceKernelGetMemBlockBase(ctx->inputYuvUid, &ctx->inputYuvBase);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 481, "* %s: ERROR! sceKernelGetMemBlockBase() 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, ENC_CLEANUP_ENCODER | ENC_CLEANUP_LIB | ENC_CLEANUP_UNMAP_BLK |
		                 ENC_CLEANUP_CE | ENC_CLEANUP_YUV_BUF);
		return -1;
	}

	p = (SceUInt8 *)ctx->inputYuvBase;
	for (i = 0; i < yuvSize; ++i)
		p[i] = (SceUInt8)((rand() % 219) + 16);

	picSize = (((((encPitch + 31u) & ~31u) * 3u * encHeight) >> 1) + 0xFFFFFu) & ~0xFFFFFu;
	ctx->picBufUid = sceKernelAllocMemBlock("encPictureBuf",
	                                        SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
	                                        picSize, SCE_NULL);
	if (ctx->picBufUid < 0) {
		PD_LOG_ERR("video/encode.c", 503,
		           "* %s: ERROR! sceKernelAllocMemBlock() encPictureBufMemBlock 0x%08x\n",
		           "encInit", ctx->picBufUid);
		enc_cleanup(ctx, ENC_CLEANUP_ENCODER | ENC_CLEANUP_LIB | ENC_CLEANUP_UNMAP_BLK |
		                 ENC_CLEANUP_CE | ENC_CLEANUP_YUV_BUF);
		return -1;
	}

	ret = sceKernelGetMemBlockBase(ctx->picBufUid, &ctx->picBufBase);
	if (ret < 0) {
		PD_LOG_ERR("video/encode.c", 512,
		           "* %s: ERROR! sceKernelGetMemBlockBase() encPictureBufMemBlock 0x%08x\n",
		           "encInit", ret);
		enc_cleanup(ctx, ENC_CLEANUP_ENCODER | ENC_CLEANUP_LIB | ENC_CLEANUP_UNMAP_BLK |
		                 ENC_CLEANUP_CE | ENC_CLEANUP_YUV_BUF | ENC_CLEANUP_PIC_BUF);
		return -1;
	}

	ctx->vdisp = vdisp;
	return ret;
}

int pdVnzEncEncode(PdVnzVideoEncCtx *ctx, PdVnzVdispCtx *vdisp)
{
	AvcencOutputEntry outEntry;
	AvcencOutputEntry *pOutEntry = &outEntry;
	AvcencOutputArray outArray;
	AvcencFrameBuf dispFb, srcFb, encFb;
	SceUInt8 nalInfo[12];
	SceUInt32 outBits = 0;
	SceUInt32 frameIdx = 0;
	int lastErr = 0;
	int running = 1;
	int ret = 0;

	memset(&dispFb, 0, sizeof(dispFb));
	dispFb.size   = sizeof(dispFb);
	dispFb.pitch  = ctx->dispPitch;
	dispFb.width  = (ctx->dispWidth > ctx->encWidth) ? ctx->encWidth : ctx->dispWidth;
	dispFb.height = (ctx->dispHeight > ctx->encHeight) ? ctx->encHeight : ctx->dispHeight;

	memset(&outEntry, 0, sizeof(outEntry));
	outEntry.size   = sizeof(outEntry);
	outEntry.esBuf  = ctx->nalBuf;
	outEntry.esSize = ctx->nalBufSize;

	memset(&outArray, 0, sizeof(outArray));
	outArray.numOfOutput = 0;
	outArray.numOfElm    = 1;
	outArray.pEntries    = &pOutEntry;

	sceKernelGetProcessTimeLow();

	while (running) {
		void *wb = pdVnzVdispGetWriteBuf(ctx->vdisp);
		if (wb == SCE_NULL) {
			sceKernelWaitEventFlag(ctx->evfId, 1u, 5u, &outBits, SCE_NULL);
			continue;
		}
		dispFb.base = wb;

		if (frameIdx > 3000u || g_pdVnzStopVideo != 0) {
			sceKernelGetProcessTimeLow();
			ret = sceAvcencEncodeStop(ctx->encCtrl, &outArray);
			sceKernelGetProcessTimeLow();
			if (ret < 0) {
				PD_LOG_ERR("video/encode.c", 863, "* %s: ERROR! sceAvcencEncodeStop() 0x%08x\n",
				           "encEncode", ret);
				return ret;
			}
			if (outArray.numOfOutput == 0) {
				running = 0;
				pdVnzVdispSetState(ctx->vdisp, 4);
			}
		} else {
			if (lastErr != ENC_ERR_AGAIN) {
				SceUInt32 stride = (((((ctx->srcPitch + 31u) & ~31u) * 3u * ctx->srcHeight) >> 1) + 255u) & ~255u;

				memset(&srcFb, 0, sizeof(srcFb));
				srcFb.size   = sizeof(srcFb);
				srcFb.format = 16;
				srcFb.pitch  = ctx->srcPitch;
				srcFb.width  = ctx->srcWidth;
				srcFb.height = ctx->srcHeight;
				srcFb.base   = (SceUInt8 *)ctx->inputYuvBase + stride * (frameIdx % 5u);

				memset(&encFb, 0, sizeof(encFb));
				encFb.size   = sizeof(encFb);
				encFb.format = 16;
				encFb.pitch  = ctx->encPitch;
				encFb.width  = ctx->encWidth;
				encFb.height = ctx->encHeight;
				encFb.base   = ctx->picBufBase;
				encFb.flags  = 1;
			}

			sceKernelGetProcessTimeLow();
			ret = sceAvcencCsc(&encFb, &srcFb);
			if (ret < 0) {
				PD_LOG_ERR("video/encode.c", 827,
				           "* %s: ERROR! sceAvcencCsc() phase1 ERR ret = [0x%08x] \n",
				           "encEncode", ret);
				return ret;
			}

			ret = sceAvcencCsc(&dispFb, &srcFb);
			if (ret < 0) {
				PD_LOG_ERR("video/encode.c", 833,
				           "* %s: ERROR! sceAvcencCsc() phase2 ERR ret = [0x%08x] \n",
				           "encEncode", ret);
				return ret;
			}

			ret = sceAvcencEncode(ctx->encCtrl, &encFb, &outArray);
			vdisp->frameCount++;
			sceKernelGetProcessTimeLow();

			if (ret == ENC_ERR_AGAIN) {
				lastErr = ENC_ERR_AGAIN;
			} else if (ret >= 0) {
				frameIdx++;
				lastErr = 0;
			} else {
				PD_LOG_ERR("video/encode.c", 847, "* %s: ERROR! sceAvcencEncode() 0x%08x\n",
				           "encEncode", ret);
				return ret;
			}
		}

		if (outArray.numOfOutput != 0) {
			SceUInt32 n;
			outArray.numOfOutput = 0;
			for (n = 0; n < outEntry.nalCount; ++n) {
				int nr = sceAvcencGetNalUnit(ctx->encCtrl, n, nalInfo);
				if (nr < 0) {
					PD_LOG_ERR("video/encode.c", 919, "* %s: ERROR! sceAvcencGetNalUnit() 0x%08x\n",
					           "encEncode", nr);
					return nr;
				}
			}
			ctx->infoHeader[2]++;
			ret = 0;
		}
		pdVnzVdispCommitFrame(ctx->vdisp);
	}

	sceKernelGetProcessTimeLow();
	return ret;
}

int pdVnzEncTerm(PdVnzVideoEncCtx *ctx)
{
	return enc_cleanup(ctx, ENC_CLEANUP_ENCODER | ENC_CLEANUP_LIB | ENC_CLEANUP_UNMAP_BLK |
	                        ENC_CLEANUP_CE | ENC_CLEANUP_YUV_BUF | ENC_CLEANUP_PIC_BUF);
}
