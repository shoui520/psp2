/*
 * NGP/kermit/src/lib/libpd/video/decode.c
 *
 * VNZ-VIP hardware AVC video decoder over SceVideodec / SceAvcdec.
 */

#include "vnzvip_internal.h"

#define DEC_CLEANUP_LIB       0x01
#define DEC_CLEANUP_DECODER   0x04
#define DEC_CLEANUP_FILE      0x08

#define DEC_ERR_AGAIN         ((int)0x8062700A)

typedef struct AvcdecQueryInfo {
	SceUInt32 horizontal;
	SceUInt32 vertical;
	SceUInt32 numOfRefFrames;
} AvcdecQueryInfo;

typedef struct AvcdecBuf {
	void     *pBuf;
	SceUInt32 size;
} AvcdecBuf;

typedef struct AvcdecTimeStamp {
	SceUInt32 upper;
	SceUInt32 lower;
} AvcdecTimeStamp;

typedef struct AvcdecAu {
	AvcdecTimeStamp pts;
	AvcdecTimeStamp dts;
	AvcdecBuf       es;
} AvcdecAu;

typedef struct AvcdecPicture {
	SceUInt32 size;
	SceUInt32 pixelType;
	SceUInt32 pitch;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt32 reserved14[10];
	void     *pPicture0;
	void     *pPicture1;
	SceUInt32 reserved44[8];
} AvcdecPicture;

typedef struct AvcdecArrayPicture {
	SceUInt32       numOfOutput;
	SceUInt32       numOfElm;
	AvcdecPicture **pPicture;
} AvcdecArrayPicture;

static int dec_cleanup(PdVnzVideoDecCtx *ctx, SceUInt32 mask)
{
	if ((mask & DEC_CLEANUP_DECODER) != 0)
		sceAvcdecDeleteDecoder(ctx->decCtrl);
	if ((mask & DEC_CLEANUP_LIB) != 0)
		sceVideodecTermLibrary(ctx->codecType);
	if ((mask & DEC_CLEANUP_FILE) != 0 && ctx->streamFd != -1) {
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

int pdVnzDecReadStream(const char *path, void *buf, SceUInt32 bufSize)
{
	SceIoStat stat;
	SceUID fd;
	SceInt32 remain;
	char *dst = (char *)buf;
	int ret;

	ret = sceIoGetstat(path, &stat);
	if (ret < 0) {
		PD_LOG_ERR("video/decode.c", 438, "* %s: ERROR! sceIoGetstat() 0x%08x\n",
		           "readStream", ret);
		return ret;
	}
	if (bufSize < (SceUInt32)stat.st_size) {
		PD_LOG_ERR("video/decode.c", 443, "* %s: ERROR! file too large (bufSize %d byte\n)\n",
		           "readStream", bufSize);
		return -1;
	}

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		PD_LOG_ERR("video/decode.c", 449, "* %s: ERROR! sceIoOpen() 0x%08x\n",
		           "readStream", fd);
		return fd;
	}

	remain = (SceInt32)stat.st_size;
	while (remain > 0) {
		SceSSize n = sceIoRead(fd, dst, (SceSize)remain);
		if (n < 0 || n > remain) {
			PD_LOG_ERR("video/decode.c", 457, "* %s: ERROR! sceIoRead() 0x%08x\n",
			           "readStream", n);
			sceIoClose(fd);
			return -1;
		}
		remain -= n;
		dst    += n;
	}

	ret = sceIoClose(fd);
	if (ret < 0) {
		PD_LOG_ERR("video/decode.c", 467, "* %s: ERROR! sceIoClose() 0x%08x\n",
		           "readStream", ret);
		return ret;
	}
	return (int)stat.st_size;
}

int pdVnzDecInit(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp,
                 const char *streamPath, const char *infoPath,
                 SceUInt32 dispPitch, SceUInt32 dispWidth, SceUInt32 dispHeight,
                 SceUInt32 maxW, SceUInt32 maxH, SceUInt32 refFrames,
                 const void *memStream, SceUInt32 memStreamSize,
                 const void *memInfo, SceUInt32 memInfoSize)
{
	AvcdecQueryInfo queryInfo;
	AvcdecBuf memInfoBuf;
	SceUInt32 libInitInfo[4];
	int ret;

	ctx->evfId       = -1;
	ctx->streamFd    = -1;
	ctx->infoBuf     = SCE_NULL;
	ctx->esBuf       = SCE_NULL;
	ctx->vdisp       = vdisp;
	ctx->framePitch  = dispPitch;
	ctx->frameWidth  = dispWidth;
	ctx->frameHeight = dispHeight;
	ctx->memStreamPtr  = memStream;
	ctx->memStreamSize = memStreamSize;

	ctx->evfId = sceKernelCreateEventFlag("decEventFlag", 0x1000, 1, SCE_NULL);
	if (ctx->evfId < 0) {
		PD_LOG_ERR("video/decode.c", 120, "* %s: ERROR! sceKernelCreateEventFlag() 0x%08x\n",
		           "decInit", ctx->evfId);
		return ctx->evfId;
	}
	vdisp->evfId = ctx->evfId;

	if (streamPath != SCE_NULL && infoPath != SCE_NULL) {
		ctx->streamFd = sceIoOpen(streamPath, SCE_O_RDONLY, 0);
		if (ctx->streamFd < 0) {
			PD_LOG_ERR("video/decode.c", 136, "* %s: ERROR! sceIoOpen() 0x%08x\n",
			           "decInit", ctx->streamFd);
			dec_cleanup(ctx, 0);
			return ctx->streamFd;
		}
		ctx->infoBuf = malloc(memInfoSize);
		if (ctx->infoBuf == SCE_NULL) {
			dec_cleanup(ctx, DEC_CLEANUP_FILE);
			return -1;
		}
		ret = pdVnzDecReadStream(infoPath, ctx->infoBuf, memInfoSize);
		if (ret < 0) {
			dec_cleanup(ctx, DEC_CLEANUP_FILE);
			return ret;
		}
	} else if (memInfo != SCE_NULL && memInfoSize != 0) {
		ctx->infoBuf = malloc(memInfoSize);
		if (ctx->infoBuf == SCE_NULL) {
			dec_cleanup(ctx, 0);
			return -1;
		}
		memcpy(ctx->infoBuf, memInfo, memInfoSize);
	}

	ctx->esBufSize = 0x100000u;
	ctx->esBuf     = malloc(ctx->esBufSize);
	if (ctx->esBuf == SCE_NULL) {
		dec_cleanup(ctx, DEC_CLEANUP_FILE);
		return -1;
	}

	memset(libInitInfo, 0, sizeof(libInitInfo));
	libInitInfo[0] = sizeof(libInitInfo);
	ret = sceVideodecInitLibraryInternal(ctx->codecType, libInitInfo);
	if (ret < 0) {
		PD_LOG_ERR("video/decode.c", 180, "* %s: ERROR! sceVideodecInitLibraryInternal() 0x%08x\n",
		           "decInit", ret);
		dec_cleanup(ctx, DEC_CLEANUP_FILE);
		return ret;
	}

	queryInfo.horizontal     = maxW;
	queryInfo.vertical       = maxH;
	queryInfo.numOfRefFrames = refFrames;
	memset(&memInfoBuf, 0, sizeof(memInfoBuf));
	ret = sceAvcdecQueryDecoderMemSizeInternal(ctx->codecType, &queryInfo, &memInfoBuf);
	if (ret < 0) {
		PD_LOG_ERR("video/decode.c", 195, "* %s: ERROR! sceAvcdecQueryDecoderMemSizeInternal() 0x%08x\n",
		           "decInit", ret);
		dec_cleanup(ctx, DEC_CLEANUP_LIB | DEC_CLEANUP_FILE);
		return ret;
	}

	ret = sceAvcdecCreateDecoderInternal(ctx->codecType, ctx->decCtrl, &queryInfo);
	if (ret < 0) {
		PD_LOG_ERR("video/decode.c", 215, "* %s: ERROR! sceAvcdecCreateDecoderInternal() 0x%08x\n",
		           "decInit", ret);
		dec_cleanup(ctx, DEC_CLEANUP_LIB | DEC_CLEANUP_FILE);
		return ret;
	}

	return 0;
}

int pdVnzDecDecode(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp)
{
	AvcdecArrayPicture arrayPic;
	AvcdecAu au;
	AvcdecPicture pic;
	AvcdecPicture *pPic = &pic;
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
			PD_LOG_ERR("video/decode.c", 285, "sceIoLseek(), ret=0x%08x\n", (int)sr);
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
			ret = sceAvcdecDecodeStop(ctx->decCtrl, &arrayPic);
			sceKernelGetProcessTimeLow();
			if (ret < 0) {
				PD_LOG_ERR("video/decode.c", 377, "* %s: ERROR! sceAvcdecDecodeStop() 0x%08x\n",
				           "decDecode", ret);
				return ret;
			}
			if (arrayPic.numOfOutput == 0) {
				running = 0;
				pdVnzVdispSetState(ctx->vdisp, 4);
				continue;
			}
		} else {
			if (lastErr != DEC_ERR_AGAIN) {
				const PdVnzAuInfoEntry *ent = &entries[frameIdx];
				if (ctx->streamFd == -1) {
					memcpy(ctx->esBuf, (const SceUInt8 *)ctx->memStreamPtr + memOff, ent->size);
					memOff += ent->size;
					if (memOff >= ctx->memStreamSize)
						memOff = 0;
				} else {
					SceSSize n = sceIoRead(ctx->streamFd, ctx->esBuf, ent->size);
					if (n < 0 || (SceUInt32)n > ent->size) {
						PD_LOG_ERR("video/decode.c", 328, "* %s: ERROR! sceIoRead() 0x%08x\n",
						           "decDecode", n);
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
			ret = sceAvcdecDecode(ctx->decCtrl, &au, &arrayPic);
			vdisp->frameCount++;
			sceKernelGetProcessTimeLow();

			if (ret == DEC_ERR_AGAIN) {
				lastErr = DEC_ERR_AGAIN;
			} else if (ret < 0) {
				PD_LOG_ERR("video/decode.c", 364, "* %s: ERROR! sceAvcdecDecode() 0x%08x\n",
				           "decDecode", ret);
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

int pdVnzDecTerm(PdVnzVideoDecCtx *ctx)
{
	return dec_cleanup(ctx, DEC_CLEANUP_DECODER | DEC_CLEANUP_LIB | DEC_CLEANUP_FILE);
}
