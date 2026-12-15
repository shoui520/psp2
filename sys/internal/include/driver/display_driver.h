/*
 * SceDisplay (os0:kd/display.skprx): SceDisplayForDriver, the display's exports, each declared
 * once with its definition as the prototype.
 */

#pragma once

#include <scetypes.h>
#include <stdint.h>
#include <display.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* name unknown: a plane's frame buffer and who owns it (sceDisplayGetProcFrameBufInternal) */
typedef struct SceDisplayFrameBufInfo {
	SceSize size;			/* 0x00: sizeof(SceDisplayFrameBufInfo) */
	SceUID pid;			/* 0x04: the owner */
	SceUInt32 vblankcount;		/* 0x08: vblanks shown */
	uintptr_t paddr;		/* 0x0c: the base's physical address */
	SceDisplayFrameBuf framebuf;	/* 0x10 */
	SceUInt32 resolution;		/* 0x28 */
} SceDisplayFrameBufInfo;

_Static_assert(sizeof(SceDisplayFrameBufInfo) == 0x2c, "SceDisplayFrameBufInfo");

/* sceDisplaySetViewportConf / sceDisplayGetActualViewportConf (0x14 bytes). */
typedef struct SceDisplayViewportConf {
	SceSize size;			/* 0x00: sizeof(SceDisplayViewportConf) */
	SceUInt32 x;			/* 0x04: in a 960x544 frame */
	SceUInt32 y;			/* 0x08 */
	SceUInt32 width;		/* 0x0c */
	SceUInt32 height;		/* 0x10 */
} SceDisplayViewportConf;

/* vitasdk: ksceDisplayGetActualViewportConf */
int sceDisplayGetActualViewportConf(SceUInt32 head, SceUInt32 plane, SceDisplayViewportConf *conf);
int sceDisplayGetDeviceType(SceUInt32 head, SceUInt32 *type);	/* vitasdk: ksceDisplayGetDeviceType */
/* vitasdk: ksceDisplaySetBrightness */
int sceDisplaySetBrightness(SceUInt32 head, SceUInt32 brightness);

/* Extended frame buffer parameter accepted when frameBuf.size is 0x1c. */
typedef struct DisplayFrameBufParam {
	SceDisplayFrameBuf frameBuf;
	SceUInt32 resolution;
} DisplayFrameBufParam;

_Static_assert(sizeof(DisplayFrameBufParam) == 28,
	       "extended display frame buffer parameter size");
_Static_assert(offsetof(DisplayFrameBufParam, resolution) == 24,
	       "extended display frame buffer resolution");

/* sceDisplayGetResolutionInfoInternal (0x1c bytes). */
typedef struct SceDisplayResolutionInfo {
	SceSize size;			/* 0x00: sizeof(SceDisplayResolutionInfo) */
	SceUInt32 vic;			/* 0x04 */
	SceUInt32 width;		/* 0x08 */
	SceUInt32 height;		/* 0x0c */
	SceUInt32 mode;			/* 0x10 */
	int interlaced;			/* 0x14 */
	float refreshRate;		/* 0x18 */
} SceDisplayResolutionInfo;

_Static_assert(sizeof(SceDisplayResolutionInfo) == 28,
	       "display resolution information size");
_Static_assert(offsetof(SceDisplayResolutionInfo, vic) == 4,
	       "display resolution VIC");
_Static_assert(offsetof(SceDisplayResolutionInfo, width) == 8,
	       "display resolution width");
_Static_assert(offsetof(SceDisplayResolutionInfo, height) == 12,
	       "display resolution height");
_Static_assert(offsetof(SceDisplayResolutionInfo, mode) == 16,
	       "display resolution mode");
_Static_assert(offsetof(SceDisplayResolutionInfo, interlaced) == 20,
	       "display interlaced output");
_Static_assert(offsetof(SceDisplayResolutionInfo, refreshRate) == 24,
	       "display refresh rate");

int sceDisplayGetResolutionInfoInternal(SceUInt32 head,
		SceDisplayResolutionInfo *info);

/* vitasdk: ksceDisplaySetOutputMode */
int sceDisplaySetOutputMode(SceUInt32 head, SceUInt32 vic, SceUInt32 mode);
int __attribute__((pcs("aapcs-vfp"))) sceDisplaySetScaleConf(float scale,
		SceUInt32 head, SceUInt32 plane, SceUInt32 flags);
int sceDisplayEnableHead(SceUInt32 head);
int sceDisplayDisableHead(SceUInt32 head);
/* vitasdk: ksceDisplaySetColorSpaceMode */
int sceDisplaySetColorSpaceMode(SceUInt32 head, int mode);

/* capture the frame being shown on head into fb (by DMA) */
/* vitasdk: ksceDisplayCaptureFrameBufDMACInternal */
int sceDisplayCaptureFrameBufDMACInternal(SceUID pid, int head, int index, SceDisplayFrameBuf *fb);

/* the frame buffer set on head (index 0: current) */
int sceDisplayGetFrameBufInternal(int head, int index, SceDisplayFrameBuf *fb, int sync);

void SceDisplayForDriver_086DEFB6(SceUInt32 *status, SceUID pid);
int SceDisplayForDriver_332C5410(int head);
int SceDisplayForDriver_BC76296A(int enable);
/* vitasdk: ksceDisplaySetMergeConf */
int sceDisplaySetMergeConf(SceUInt32 head, SceUInt32 setting, SceUInt32 alpha);

/* vitasdk: ksceDisplayWaitSetFrameBufInternal */
int sceDisplayWaitSetFrameBufInternal(SceUInt32 head, SceUInt32 plane);
int sceDisplaySetFrameBufInternal(int head, int plane, const SceDisplayFrameBuf *pParam, int sync);
int sceDisplaySetInvertColors(int head, int enable);	/* vitasdk: ksceDisplaySetInvertColors */
int sceDisplayWaitSetFrameBuf(void);
int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *pParam, int sync);
/* vitasdk: ksceDisplayWaitVblankStartMultiInternal */
int sceDisplayWaitVblankStartMultiInternal(int head, unsigned int vcount);
/* vitasdk: ksceDisplayWaitSetFrameBufCBInternal */
int sceDisplayWaitSetFrameBufCBInternal(SceUInt32 head, SceUInt32 plane);
/* vitasdk: ksceDisplayGetProcFrameBufInternal */
int sceDisplayGetProcFrameBufInternal(SceUID pid, int head, int plane, SceDisplayFrameBufInfo *info);
int SceDisplayForDriver_3D95D478(SceUInt32 head, int mode);
int sceDisplayWaitVblankStartMulti(unsigned int vcount);
int sceDisplayWaitVblankStartCB(void);
/* vitasdk: ksceDisplayRegisterVblankStartCallbackInternal */
int sceDisplayRegisterVblankStartCallbackInternal(int head, SceUID uid);
int sceDisplayUnregisterVblankStartCallback(SceUID uid);
/* vitasdk: ksceDisplayGetMaximumFrameBufResolution */
int sceDisplayGetMaximumFrameBufResolution(int *width, int *height);
/* vitasdk: ksceDisplayWaitVblankStartMultiCBInternal */
int sceDisplayWaitVblankStartMultiCBInternal(int head, unsigned int vcount);
/* vitasdk: ksceDisplayWaitSetFrameBufMultiCBInternal */
int sceDisplayWaitSetFrameBufMultiCBInternal(SceUInt32 head, SceUInt32 plane, SceUInt32 vcount);
int sceDisplayRegisterFrameBufCallback(SceUID uid);	/* vitasdk: ksceDisplayRegisterFrameBufCallback */
int sceDisplayWaitVblankStartMultiCB(unsigned int vcount);
/* vitasdk: ksceDisplayGetRefreshRateInternal */
int sceDisplayGetRefreshRateInternal(SceUInt32 head, float *rate, int *interlaced);
int sceDisplayRegisterVblankStartCallback(SceUID uid);
int sceDisplayWaitSetFrameBufMultiCB(unsigned int vcount);
int sceDisplayGetVcountInternal(int head);
int sceDisplayWaitVblankStartCBInternal(int head);	/* vitasdk: ksceDisplayWaitVblankStartCBInternal */
int sceDisplayWaitVblankStart(void);
int sceDisplayWaitSetFrameBufCB(void);
/* vitasdk: ksceDisplayUnregisterVblankStartCallbackInternal */
int sceDisplayUnregisterVblankStartCallbackInternal(int head, SceUID uid);
/* vitasdk: ksceDisplayCaptureFrameBufIFTU */
int sceDisplayCaptureFrameBufIFTU(SceUID pid, SceDisplayFrameBuf *fb);
/* vitasdk: ksceDisplaySetOwner */
int sceDisplaySetOwner(int head, int plane, SceUID pid);
int sceDisplayWaitVblankStartInternal(int head);
int sceDisplayGetPrimaryHead(void);
/* vitasdk: ksceDisplayGetOutputMode */
int sceDisplayGetOutputMode(SceUInt32 head, SceUInt32 *vic, SceUInt32 *mode);
/* vitasdk: ksceDisplayCaptureFrameBufIFTUInternal */
int sceDisplayCaptureFrameBufIFTUInternal(SceUID pid, SceUInt32 head, SceUInt32 plane, SceDisplayFrameBuf *fb);
int sceDisplayWaitSetFrameBufMulti(unsigned int vcount);
/* vitasdk: ksceDisplaySetViewportConf */
int sceDisplaySetViewportConf(SceUInt32 head, SceUInt32 plane, const SceDisplayViewportConf *conf);
int sceDisplayGetFrameBuf(SceDisplayFrameBuf *pParam, int sync);
/* vitasdk: ksceDisplayCaptureFrameBufDMAC */
int sceDisplayCaptureFrameBufDMAC(SceUID pid, SceDisplayFrameBuf *fb);
/* vitasdk: ksceDisplayWaitSetFrameBufMultiInternal */
int sceDisplayWaitSetFrameBufMultiInternal(SceUInt32 head, SceUInt32 plane, SceUInt32 vcount);
/* vitasdk: ksceDisplayRegisterFrameBufCallbackInternal */
int sceDisplayRegisterFrameBufCallbackInternal(int head, SceUID uid);
int _sceDisplayGetMaximumFrameBufResolution(int *pWidth, int *pHeight);
int sceDisplayGetRefreshRate(float *pFps);
int sceDisplayGetVcount(void);
int sceDisplayGetVcountInternalForUser(SceUInt32 head);
int sceDisplayRegisterVblankStartCallbackForUser(SceUID uid);
int sceDisplayUnregisterVblankStartCallbackForUser(SceUID uid);
int sceDisplayWaitSetFrameBufForUser(void);
int sceDisplayWaitSetFrameBufCBForUser(void);
int sceDisplayWaitSetFrameBufMultiForUser(SceUInt32 vcount);
int sceDisplayWaitSetFrameBufMultiCBForUser(SceUInt32 vcount);
int sceDisplayWaitVblankStartForUser(void);
int sceDisplayWaitVblankStartCBForUser(void);
int sceDisplayWaitVblankStartMultiForUser(SceUInt32 vcount);
int sceDisplayWaitVblankStartMultiCBForUser(SceUInt32 vcount);

#ifdef __cplusplus
}
#endif
