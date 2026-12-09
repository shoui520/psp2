/*
 * NGP/kermit/src/lib/libpd/video/m4v_decode.c
 *
 * VNZ-VIP hardware MPEG-4 Part 2 video decoder over SceVideodec / SceM4vdec.
 */

#include "vnzvip_internal.h"

#define M4V_CLEANUP_LIB       0x01
#define M4V_CLEANUP_DECODER   0x40
#define M4V_CLEANUP_FILE      0x80

#define M4V_ERR_AGAIN         ((int)0x8062700A)

typedef struct M4vdecQueryInfo {
	SceUInt32 horizontal;
	SceUInt32 vertical;
	SceUInt32 numOfRefFrames;
} M4vdecQueryInfo;

typedef struct M4vdecBuf {
	void     *pBuf;
	SceUInt32 size;
} M4vdecBuf;

typedef struct M4vdecTimeStamp {
	SceUInt32 upper;
	SceUInt32 lower;
} M4vdecTimeStamp;

typedef struct M4vdecAu {
	M4vdecTimeStamp pts;
	M4vdecTimeStamp dts;
	M4vdecBuf       es;
} M4vdecAu;

typedef struct M4vdecPicture {
	SceUInt32 size;
	SceUInt32 pixelType;
	SceUInt32 pitch;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt32 reserved14[10];
	void     *pPicture0;
	void     *pPicture1;
	SceUInt32 reserved44[8];
} M4vdecPicture;

typedef struct M4vdecArrayPicture {
	SceUInt32       numOfOutput;
	SceUInt32       numOfElm;
	M4vdecPicture **pPicture;
} M4vdecArrayPicture;

static int m4v_cleanup(PdVnzVideoDecCtx *ctx, SceUInt32 mask)
{
	if ((mask & M4V_CLEANUP_DECODER) != 0)
		sceM4vdecDeleteDecoder(ctx->decCtrl);
	if ((mask & M4V_CLEANUP_LIB) != 0)
		sceVideodecTermLibrary(ctx->codecType);
	if ((mask & M4V_CLEANUP_FILE) != 0 && ctx->streamFd != -1) {
		sceIoClose(ctx->streamFd);
		ctx->streamFd = -1;
	}
	if (ctx->esBuf != SCE_NULL) {
		free(ctx->esBuf);
		ctx->esBuf = SCE_NULL;
	}
	if (ctx->infoBuf != SCE_NULL) {
		free(ctx->infoBuf);
		ctx->infoBuf = SCE_NULL;
	}
	if (ctx->evfId >= 0) {
		int r = sceKernelDeleteEventFlag(ctx->evfId);
		ctx->evfId = -1;
		return r;
	}
	return 0;
}

int pdVnzM4vDecInit(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp,
                    const char *streamPath, const char *infoPath,
                    SceUInt32 dispPitch, SceUInt32 dispWidth, SceUInt32 dispHeight,
                    SceUInt32 maxW, SceUInt32 maxH, SceUInt32 refFrames,
                    const void *memStream, SceUInt32 memStreamSize,
                    const void *memInfo, SceUInt32 memInfoSize)
{
	M4vdecQueryInfo queryInfo;
	M4vdecBuf memInfoBuf;
	SceUInt32 libInitInfo[4];
	int ret;

	ctx->evfId         = -1;
	ctx->streamFd      = -1;
	ctx->infoBuf       = SCE_NULL;
	ctx->esBuf         = SCE_NULL;
	ctx->vdisp         = vdisp;
	ctx->framePitch    = dispPitch;
	ctx->frameWidth    = dispWidth;
	ctx->frameHeight   = dispHeight;
	ctx->memStreamPtr  = memStream;
	ctx->memStreamSize = memStreamSize;

	ctx->evfId = sceKernelCreateEventFlag("m4vDecEventFlag", 0x1000, 1, SCE_NULL);
	if (ctx->evfId < 0) {
		PD_LOG_ERR("video/m4v_decode.c", 120, "* %s: ERROR! sceKernelCreateEventFlag() 0x%08x\n",
		           "m4vDecInit", ctx->evfId);
		return ctx->evfId;
	}
	vdisp->evfId = ctx->evfId;

	if (streamPath != SCE_NULL && infoPath != SCE_NULL) {
		ctx->streamFd = sceIoOpen(streamPath, SCE_O_RDONLY, 0);
		if (ctx->streamFd < 0) {
			PD_LOG_ERR("video/m4v_decode.c", 136, "* %s: ERROR! sceIoOpen() 0x%08x\n",
			           "m4vDecInit", ctx->streamFd);
			m4v_cleanup(ctx, 0);
			return ctx->streamFd;
		}
		ctx->infoBuf = malloc(memInfoSize);
		if (ctx->infoBuf == SCE_NULL) {
			m4v_cleanup(ctx, M4V_CLEANUP_FILE);
			return -1;
		}
		ret = pdVnzDecReadStream(infoPath, ctx->infoBuf, memInfoSize);
		if (ret < 0) {
			m4v_cleanup(ctx, M4V_CLEANUP_FILE);
			return ret;
		}
	} else if (memInfo != SCE_NULL && memInfoSize != 0) {
		ctx->infoBuf = malloc(memInfoSize);
		if (ctx->infoBuf == SCE_NULL) {
			m4v_cleanup(ctx, 0);
			return -1;
		}
		memcpy(ctx->infoBuf, memInfo, memInfoSize);
	}

	ctx->esBufSize = 0x100000u;
	ctx->esBuf     = malloc(ctx->esBufSize);
	if (ctx->esBuf == SCE_NULL) {
		m4v_cleanup(ctx, M4V_CLEANUP_FILE);
		return -1;
	}

	memset(libInitInfo, 0, sizeof(libInitInfo));
	libInitInfo[0] = sizeof(libInitInfo);
	ret = sceVideodecInitLibraryInternal(ctx->codecType, libInitInfo);
	if (ret < 0) {
		PD_LOG_ERR("video/m4v_decode.c", 180, "* %s: ERROR! sceVideodecInitLibraryInternal() 0x%08x\n",
		           "m4vDecInit", ret);
		m4v_cleanup(ctx, M4V_CLEANUP_FILE);
		return ret;
	}

	queryInfo.horizontal     = maxW;
	queryInfo.vertical       = maxH;
	queryInfo.numOfRefFrames = refFrames;
	memset(&memInfoBuf, 0, sizeof(memInfoBuf));
	ret = sceM4vdecQueryDecoderMemSizeInternal(ctx->codecType, &queryInfo, &memInfoBuf);
	if (ret < 0) {
		PD_LOG_ERR("video/m4v_decode.c", 195, "* %s: ERROR! sceM4vdecQueryDecoderMemSizeInternal() 0x%08x\n",
		           "m4vDecInit", ret);
		m4v_cleanup(ctx, M4V_CLEANUP_LIB | M4V_CLEANUP_FILE);
		return ret;
	}

	ret = sceM4vdecCreateDecoderInternal(ctx->codecType, ctx->decCtrl, &queryInfo);
	if (ret < 0) {
		PD_LOG_ERR("video/m4v_decode.c", 215, "* %s: ERROR! sceM4vdecCreateDecoderInternal() 0x%08x\n",
		           "m4vDecInit", ret);
		m4v_cleanup(ctx, M4V_CLEANUP_LIB | M4V_CLEANUP_FILE);
		return ret;
	}

	return 0;
}

int pdVnzM4vDecDecode(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp)
{
	M4vdecArrayPicture arrayPic;
	M4vdecAu au;
	M4vdecPicture pic;
	M4vdecPicture *pPic = &pic;
	const PdVnzInfoHeader *hdr;
	const PdVnzAuInfoEntry *entries;
	SceUInt32 outBits = 0;
	SceUInt32 frameIdx = 0;
	SceUInt32 memOff = 0;
	int lastErr = 0;
	int running = 1;
	int ret = 0;

	if (ctx->streamFd != -1) {
		SceOff sr = sceIoLseek(ctx->streamFd, 0, SCE_SEEK_SET);
		if (sr < 0) {
			PD_LOG_ERR("video/m4v_decode.c", 285, "sceIoLseek(), ret=0x%08x\n", (int)sr);
			return (int)sr;
		}
	}

	hdr     = (const PdVnzInfoHeader *)ctx->infoBuf;
	entries = (const PdVnzAuInfoEntry *)((const SceUInt8 *)ctx->infoBuf + sizeof(PdVnzInfoHeader));

	memset(&pic, 0, sizeof(pic));
	pic.size      = sizeof(pic);
	pic.pixelType = 0;
	pic.pitch     = ctx->framePitch;
	pic.width     = ctx->frameWidth;
	pic.height    = ctx->frameHeight;

	arrayPic.numOfOutput = 0;
	arrayPic.numOfElm    = 1;
	arrayPic.pPicture    = &pPic;

	while (running) {
		void *wb = pdVnzVdispGetWriteBuf(ctx->vdisp);
		if (wb == SCE_NULL) {
			sceKernelWaitEventFlag(ctx->evfId, 1u, 5u, &outBits, SCE_NULL);
			continue;
		}

		pic.pPicture0 = wb;
		pic.pPicture1 = SCE_NULL;

		if (hdr == SCE_NULL || frameIdx >= hdr->numFrames || g_pdVnzStopVideo != 0) {
			sceKernelGetProcessTimeLow();
			ret = sceM4vdecDecodeStop(ctx->decCtrl, &arrayPic);
			sceKernelGetProcessTimeLow();
			if (ret < 0) {
				PD_LOG_ERR("video/m4v_decode.c", 377, "* %s: ERROR! sceM4vdecDecodeStop() 0x%08x\n",
				           "m4vDecDecode", ret);
				return ret;
			}
			if (arrayPic.numOfOutput == 0) {
				running = 0;
				pdVnzVdispSetState(ctx->vdisp, 4);
				continue;
			}
		} else {
			if (lastErr != M4V_ERR_AGAIN) {
				const PdVnzAuInfoEntry *ent = &entries[frameIdx];
				if (ctx->streamFd == -1) {
					memcpy(ctx->esBuf, (const SceUInt8 *)ctx->memStreamPtr + memOff, ent->size);
					memOff += ent->size;
					if (memOff >= ctx->memStreamSize)
						memOff = 0;
				} else {
					SceSSize n = sceIoRead(ctx->streamFd, ctx->esBuf, ent->size);
					if (n < 0 || (SceUInt32)n > ent->size) {
						PD_LOG_ERR("video/m4v_decode.c", 328, "* %s: ERROR! sceIoRead() 0x%08x\n",
						           "m4vDecDecode", n);
						return -1;
					}
				}
				au.pts.upper = 0;
				au.pts.lower = ent->pts;
				au.dts.upper = 0;
				au.dts.lower = ent->dts;
				au.es.pBuf   = ctx->esBuf;
				au.es.size   = ent->size;
			}

			sceKernelGetProcessTimeLow();
			ret = sceM4vdecDecode(ctx->decCtrl, &au, &arrayPic);
			vdisp->frameCount++;
			sceKernelGetProcessTimeLow();

			if (ret == M4V_ERR_AGAIN) {
				lastErr = M4V_ERR_AGAIN;
			} else if (ret < 0) {
				PD_LOG_ERR("video/m4v_decode.c", 364, "* %s: ERROR! sceM4vdecDecode() 0x%08x\n",
				           "m4vDecDecode", ret);
				return ret;
			} else {
				frameIdx++;
				lastErr = 0;
			}
		}

		if (arrayPic.numOfOutput != 0) {
			pdVnzVdispCommitFrame(ctx->vdisp);
			arrayPic.numOfOutput = 0;
		}
	}

	return ret;
}

int pdVnzM4vDecTerm(PdVnzVideoDecCtx *ctx)
{
	return m4v_cleanup(ctx, M4V_CLEANUP_DECODER | M4V_CLEANUP_LIB | M4V_CLEANUP_FILE);
}
