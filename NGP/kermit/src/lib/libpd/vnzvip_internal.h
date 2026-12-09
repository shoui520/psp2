/*
 * NGP/kermit/src/lib/libpd/vnzvip_internal.h
 *
 * Internal shared context structures for libpdvnzvip, video/{encode,decode,m4v_decode,vdisp},
 * and audio/{audio,audio_decoder,fileio}.
 */

#ifndef KERMIT_LIBPD_VNZVIP_INTERNAL_H
#define KERMIT_LIBPD_VNZVIP_INTERNAL_H

#include "libpd.h"

#define VNZ_FRAME_PITCH       1024u
#define VNZ_FRAME_WIDTH       960u
#define VNZ_FRAME_HEIGHT      544u
#define VNZ_FRAME_BUF_SIZE    0x300000u  /* 3 MiB per slot, 2 slots = 6 MiB */

#define VNZ_CODEC_AVC_DEC     0x1001u    /* SCE_VIDEODEC_TYPE_HW_AVCDEC */
#define VNZ_CODEC_MPEG4_DEC   0x1002u    /* SCE_VIDEODEC_TYPE_HW_MPEG4DEC */
#define VNZ_CODEC_AVC_ENC     0x1002u    /* SCE_VIDEOENC_TYPE_HW_AVCENC */

#define VNZ_AUDIO_AT9         0x1003u
#define VNZ_AUDIO_MP3         0x1004u
#define VNZ_AUDIO_AAC         0x1005u
#define VNZ_AUDIO_CELP        0x1006u

#define VNZ_ERR_INVALID_ARG   ((int)0x80EE5801)
#define VNZ_ERR_MAX_OVER      ((int)0x80EE5802)
#define VNZ_ERR_NOT_STARTED   ((int)0x80EE5803)

typedef struct PdVnzVdispCtx {
	SceUID               evfId;         /* +0x00 */
	SceUInt32            pad04;         /* +0x04 */
	SceKernelLwMutexWork lwMutex;       /* +0x08 (32 bytes) */
	SceUID               threadId;      /* +0x28 */
	SceUID               fbMemUid;      /* +0x2C */
	SceUInt8            *fbBase;        /* +0x30 */
	SceInt32             writeIdx;      /* +0x34 */
	SceInt32             readIdx;       /* +0x38 */
	SceInt32             queuedCount;   /* +0x3C */
	SceInt32             frameLimit;    /* +0x40 */
	SceInt32             state;         /* +0x44 */
	SceInt32             frameCount;    /* +0x48 */
	SceUInt32            reserved4C;    /* +0x4C */
} PdVnzVdispCtx;

typedef struct PdVnzVideoEncCtx {
	SceUInt32  reserved00;
	SceUID     unmapMemUid;
	SceUID     ceUid;
	SceUInt32  vaVideoencCtx;
	SceUInt32  vaAvcencCtx;
	SceUInt32  vaAvcencFrame;
	SceUInt32  reserved18;
	SceUID     evfId;
	PdVnzVdispCtx *vdisp;
	void      *esBuf;
	void      *nalBuf;
	SceUInt32  frameMemSize;
	SceUInt32  esBufSize;
	SceUInt32  nalBufSize;
	void      *workBuf;
	SceUInt32  workBufSize;
	SceUInt32  pad40[2];
	void      *inputYuvBase;
	SceUID     inputYuvUid;
	void      *picBufBase;
	SceUID     picBufUid;
	SceUInt32  dispPitch;
	SceUInt32  dispWidth;
	SceUInt32  dispHeight;
	SceUInt32  srcPitch;
	SceUInt32  srcWidth;
	SceUInt32  srcHeight;
	SceUInt32  encPitch;
	SceUInt32  encWidth;
	SceUInt32  encHeight;
	SceUInt32  encCtrl[13];     /* +0x7C..0xAF */
	SceUInt8   presetLevel;
	SceUInt8   padB1[3];
	SceUInt32  padB4;
	SceUInt32  infoHeader[8];   /* +0xB8..0xD7 */
	SceUInt32  infoEntry[8];    /* +0xD8..0xF7 */
} PdVnzVideoEncCtx;

typedef struct PdVnzAuInfoEntry {
	SceUInt32 field0;
	SceUInt32 field1;
	SceUInt32 field2;
	SceUInt32 field3;
	SceUInt32 size;
	SceUInt32 field5;
	SceUInt32 dts;
	SceUInt32 pts;
} PdVnzAuInfoEntry;

typedef struct PdVnzInfoHeader {
	SceUInt32 magic;
	SceUInt32 version;
	SceUInt32 numFrames;
	SceUInt32 reserved[5];
} PdVnzInfoHeader;

typedef struct PdVnzVideoDecCtx {
	SceUID         evfId;
	PdVnzVdispCtx *vdisp;
	void          *infoBuf;
	void          *esBuf;
	SceUInt32      esBufSize;
	SceUInt32      infoSize;
	SceUInt32      maxEsSize;
	SceUInt32      reserved1C;
	SceUID         streamFd;
	SceUInt32      framePitch;
	SceUInt32      frameWidth;
	SceUInt32      frameHeight;
	SceUInt32      decCtrl[3];
	SceUInt32      codecType;
	const void    *memStreamPtr;
	SceUInt32      memStreamSize;
} PdVnzVideoDecCtx;

typedef struct PdVnzAudioStreamCtx {
	const char *filePath;
	SceUInt32   fileSize;
	SceUInt8   *esBuf;
	SceUInt32   esBufAllocSize;
	SceUInt32   esOffset;
	SceUInt32   esTotalSize;
} PdVnzAudioStreamCtx;

typedef struct PdVnzAudioPcmCtx {
	SceUInt32   reserved0;
	SceUInt32   reserved1;
	SceUInt8   *pcmBuf;
	SceUInt32   pcmBufSize;
	SceUInt32   pcmOffset;
	SceUInt32   reserved5;
} PdVnzAudioPcmCtx;

typedef struct PdVnzAudioOutCfg {
	SceInt32    portId;
	SceUInt32   portType;
	SceUInt32   grain;
	SceUInt32   freq;
	SceUInt32   mode;
	int         vol[2];
	SceUInt32   channels;
} PdVnzAudioOutCfg;

extern volatile SceInt32 g_pdVnzStopVideo;
extern volatile SceInt32 g_pdVnzStopAudio;
extern volatile SceInt32 g_pdVnzDispEnable;

/* video/vdisp.c */
int  pdVnzVdispStart(PdVnzVdispCtx *ctx, SceInt32 frameLimit);
int  pdVnzVdispEnd(PdVnzVdispCtx *ctx);
int  pdVnzVdispSetState(PdVnzVdispCtx *ctx, SceInt32 state);
void *pdVnzVdispGetWriteBuf(PdVnzVdispCtx *ctx);
void pdVnzVdispCommitFrame(PdVnzVdispCtx *ctx);

/* video/encode.c */
int  pdVnzEncInit(PdVnzVideoEncCtx *ctx, PdVnzVdispCtx *vdisp,
                  SceUInt32 dispPitch, SceUInt32 dispWidth, SceUInt32 dispHeight,
                  SceUInt32 srcPitch, SceUInt32 srcWidth, SceUInt32 srcHeight,
                  SceUInt32 maxW, SceUInt32 maxH, SceUInt32 mode,
                  SceUInt32 encPitch, SceUInt32 encWidth, SceUInt32 encHeight,
                  SceUInt32 outW, SceUInt32 outH,
                  SceUInt32 bitrate, SceUInt32 maxBitrate, SceUInt8 level, SceUInt32 bufSize);
int  pdVnzEncEncode(PdVnzVideoEncCtx *ctx, PdVnzVdispCtx *vdisp);
int  pdVnzEncTerm(PdVnzVideoEncCtx *ctx);

/* video/decode.c */
int  pdVnzDecReadStream(const char *path, void *buf, SceUInt32 bufSize);
int  pdVnzDecInit(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp,
                  const char *streamPath, const char *infoPath,
                  SceUInt32 dispPitch, SceUInt32 dispWidth, SceUInt32 dispHeight,
                  SceUInt32 maxW, SceUInt32 maxH, SceUInt32 refFrames,
                  const void *memStream, SceUInt32 memStreamSize,
                  const void *memInfo, SceUInt32 memInfoSize);
int  pdVnzDecDecode(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp);
int  pdVnzDecTerm(PdVnzVideoDecCtx *ctx);

/* video/m4v_decode.c */
int  pdVnzM4vDecInit(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp,
                     const char *streamPath, const char *infoPath,
                     SceUInt32 dispPitch, SceUInt32 dispWidth, SceUInt32 dispHeight,
                     SceUInt32 maxW, SceUInt32 maxH, SceUInt32 refFrames,
                     const void *memStream, SceUInt32 memStreamSize,
                     const void *memInfo, SceUInt32 memInfoSize);
int  pdVnzM4vDecDecode(PdVnzVideoDecCtx *ctx, PdVnzVdispCtx *vdisp);
int  pdVnzM4vDecTerm(PdVnzVideoDecCtx *ctx);

/* audio/fileio.c */
int  pdVnzAudioGetFileSize(const char *path, SceUInt32 *outSize);
int  pdVnzAudioReadFile(const char *path, void *buf, SceSize size);

/* audio/audio_decoder.c */
int  pdVnzAudioDecoderInit(SceUInt32 codecType, void *pCtrl,
                           PdVnzAudioStreamCtx *stream, PdVnzAudioOutCfg *outCfg,
                           void *pInfoOut);
int  pdVnzAudioDecoderShutdown(SceUInt32 codecType, void *pCtrl);
int  pdVnzAudioDecoderDecode(SceUInt32 codecType, void *pCtrl,
                             PdVnzAudioStreamCtx *stream, PdVnzAudioPcmCtx *pcm);

/* audio/audio.c */
int  pdVnzAudioLibInit(SceUInt32 codecType, const char *filePath);
int  pdVnzAudioMain(void);
int  pdVnzAudioLibTerm(void);

#endif /* KERMIT_LIBPD_VNZVIP_INTERNAL_H */
