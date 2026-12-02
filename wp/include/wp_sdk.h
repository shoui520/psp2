#ifndef WP_INCLUDE_WP_SDK_H
#define WP_INCLUDE_WP_SDK_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t SceUID;
typedef uint32_t SceSize;
typedef int32_t SceSSize;
typedef int64_t SceOff;
typedef uint8_t SceUChar8;
typedef uint16_t SceUInt16;
typedef uint32_t SceUInt32;
typedef uint64_t SceUInt64;
typedef int32_t SceInt32;
typedef int64_t SceInt64;
typedef float SceFloat;
typedef float SceFloat32;
typedef int SceBool;

#ifndef SCE_OK
#define SCE_OK 0
#endif

/* =========================================================================
 * 0.996.070 Process & Libc Params
 * ========================================================================= */
typedef struct WpLibcParam {
	uint32_t size;
	uint32_t reservedWord;
	uint32_t *heapSizePtr;
	uint32_t *heapSizeDefaultPtr;
	uint32_t *heapExtendedAllocPtr;
	uint32_t *heapDelayedAllocPtr;
	uint32_t sdkVersion;
	uint32_t paramVersion;
	void *mallocReplace;
	void *newReplace;
} WpLibcParam;

typedef struct WpProcessParam {
	uint32_t size;
	uint32_t magic;
	uint32_t version;
	uint32_t fwVersion;
	const char *mainThreadName;
	int32_t mainThreadPriority;
	uint32_t mainThreadStackSize;
	uint32_t mainThreadAttr;
	const char *processName;
	uint32_t preloadDisabled;
	uint32_t mainThreadCpuAffinityMask;
	const WpLibcParam *libcParam;
} WpProcessParam;

/* =========================================================================
 * SceLibKernel / SceSysmem / SceThreadmgr / SceIofilemgr / SceProcessmgr
 * ========================================================================= */
#define WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE       0x0C208060U
#define WP_KERNEL_MEMBLOCK_TYPE_USER_RW               0x0C20D060U
#define WP_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW  0x0C80D060U
#define WP_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW         0x09408060U

#define WP_SCE_O_RDONLY  0x0001
#define WP_SCE_O_WRONLY  0x0002
#define WP_SCE_O_RDWR    0x0003
#define WP_SCE_O_APPEND  0x0100
#define WP_SCE_O_CREAT   0x0200
#define WP_SCE_O_TRUNC   0x0400

#define WP_SCE_SEEK_SET  0
#define WP_SCE_SEEK_CUR  1
#define WP_SCE_SEEK_END  2

typedef struct WpKernelLwMutexWork {
	uint64_t data[4];
} WpKernelLwMutexWork;

typedef struct WpKernelLwMutexOptParam {
	SceSize size;
} WpKernelLwMutexOptParam;

typedef int (*WpKernelThreadEntry)(SceSize args, void *argp);

typedef struct WpSceDateTime {
	uint16_t year;
	uint16_t month;
	uint16_t day;
	uint16_t hour;
	uint16_t minute;
	uint16_t second;
	uint32_t microsecond;
} WpSceDateTime;

typedef struct WpIoStat {
	int32_t stMode;
	uint32_t stAttr;
	SceOff stSize;
	WpSceDateTime stCtime;
	WpSceDateTime stAtime;
	WpSceDateTime stMtime;
	uint32_t stPrivate[6];
} WpIoStat;

typedef struct WpIoDirent {
	WpIoStat dStat;
	char dName[256];
	void *dPrivate;
	int32_t reserved;
} WpIoDirent;

extern SceUID sceKernelAllocMemBlock(const char *name, uint32_t type, int size, const void *opt);
extern int32_t sceKernelFreeMemBlock(SceUID uid);
extern int32_t sceKernelGetMemBlockBase(SceUID uid, void **basep);
extern SceUID sceKernelFindMemBlockByAddr(const void *addr, SceSize size);

extern SceUID sceKernelCreateThread(const char *name, WpKernelThreadEntry entry, int initPriority,
	int stackSize, uint32_t attr, int cpuAffinityMask, const void *opt);
extern int32_t sceKernelStartThread(SceUID thid, SceSize arglen, const void *argp);
extern int32_t sceKernelWaitThreadEnd(SceUID thid, int *stat, uint32_t *timeout);
extern int32_t sceKernelWaitThreadEndCB(SceUID thid, int *stat, uint32_t *timeout);
extern int32_t sceKernelDeleteThread(SceUID thid);
extern int32_t sceKernelExitThread(int status);
extern int32_t sceKernelExitDeleteThread(int status);
extern SceUID sceKernelGetThreadId(void);
extern int32_t sceKernelGetThreadExitStatus(SceUID thid, int *status);
extern int32_t sceKernelDelayThread(uint32_t delayUsec);
extern int32_t sceKernelChangeThreadCpuAffinityMask(SceUID thid, int mask);
extern int32_t sceKernelChangeThreadVfpException(int clearMask, int setMask);

extern int32_t sceKernelCreateLwMutex(WpKernelLwMutexWork *work, const char *name, uint32_t attr,
	int initCount, const WpKernelLwMutexOptParam *opt);
extern int32_t sceKernelDeleteLwMutex(WpKernelLwMutexWork *work);
extern int32_t SceLibKernel_A7819967(WpKernelLwMutexWork *work, int lockCount, uint32_t *timeout);
extern int32_t SceLibKernel_499EA781(WpKernelLwMutexWork *work, int unlockCount);
static inline int32_t wpLockLwMutex(WpKernelLwMutexWork *work)
{
	return SceLibKernel_A7819967(work, 1, NULL);
}
static inline int32_t wpUnlockLwMutex(WpKernelLwMutexWork *work)
{
	return SceLibKernel_499EA781(work, 1);
}

extern SceUID sceKernelCreateMutex(const char *name, uint32_t attr, int initCount, const void *opt);
extern int32_t sceKernelDeleteMutex(SceUID id);
extern int32_t sceKernelCloseMutex(SceUID id);
extern int32_t sceKernelLockMutex(SceUID id, int lockCount, uint32_t *timeout);
extern int32_t sceKernelTryLockMutex(SceUID id, int lockCount);
extern int32_t sceKernelUnlockMutex(SceUID id, int unlockCount);

extern SceUID sceKernelCreateCond(const char *name, uint32_t attr, SceUID mutexId, const void *opt);
extern int32_t sceKernelDeleteCond(SceUID id);
extern int32_t sceKernelWaitCond(SceUID id, uint32_t *timeout);
extern int32_t sceKernelSignalCond(SceUID id);

extern SceUID sceKernelCreateSema_16XX(const char *name, uint32_t attr, int initVal, int maxVal, const void *opt);
extern int32_t sceKernelDeleteSema(SceUID id);
extern int32_t sceKernelCloseSema(SceUID id);
extern int32_t sceKernelWaitSema(SceUID id, int signal, uint32_t *timeout);
extern int32_t sceKernelSignalSema(SceUID id, int signal);

extern SceUID sceKernelCreateEventFlag(const char *name, uint32_t attr, uint32_t initPattern, const void *opt);
extern int32_t sceKernelDeleteEventFlag(SceUID id);
extern int32_t sceKernelSetEventFlag(SceUID id, uint32_t bits);
extern int32_t sceKernelClearEventFlag(SceUID id, uint32_t bits);
extern int32_t sceKernelWaitEventFlag(SceUID id, uint32_t bits, uint32_t waitMode, uint32_t *outBits, uint32_t *timeout);
extern int32_t sceKernelWaitEventFlagCB(SceUID id, uint32_t bits, uint32_t waitMode, uint32_t *outBits, uint32_t *timeout);

extern SceUID sceKernelCreateTimer(const char *name, uint32_t attr, const void *opt);
extern int32_t sceKernelDeleteTimer(SceUID id);
extern int32_t sceKernelStartTimer(SceUID id);
extern int32_t sceKernelStopTimer(SceUID id);
extern int64_t sceKernelGetTimerTime(SceUID id);
extern int32_t sceKernelSetTimerTime(SceUID id, int64_t timeVal);

extern uint64_t sceKernelGetProcessTimeWide(void);
extern int32_t sceKernelPowerTick(int type);

extern SceUID sceIoOpen(const char *path, int flags, int mode);
extern int32_t sceIoClose(SceUID fd);
extern int32_t sceIoRead(SceUID fd, void *buf, SceSize len);
extern int32_t sceIoWrite(SceUID fd, const void *buf, SceSize len);
extern SceOff sceIoLseek(SceUID fd, SceOff offset, int whence);
extern int32_t sceIoGetstat(const char *path, WpIoStat *stat);
extern SceUID sceIoDopen(const char *dirname);
extern int32_t sceIoDread(SceUID dirFd, WpIoDirent *dir);
extern int32_t sceIoDclose(SceUID dirFd);

extern int32_t sceClibPrintf(const char *fmt, ...);
extern int32_t sceClibVprintf(const char *fmt, va_list ap);
extern void *sceClibMemcpy(void *dst, const void *src, SceSize n);
extern void *sceClibMemset(void *dst, int c, SceSize n);
extern int32_t sceClibMemcmp(const void *a, const void *b, SceSize n);
extern int32_t sceClibStrncasecmp(const char *a, const char *b, SceSize n);
extern char *sceClibStrrchr(const char *s, int c);
extern void *sceClibMspaceCreate(void *base, SceSize capacity);
extern void sceClibMspaceDestroy(void *mspace);
extern void *sceClibMspaceMalloc(void *mspace, SceSize size);
extern void *sceClibMspaceMemalign(void *mspace, SceSize alignment, SceSize size);
extern void sceClibMspaceFree(void *mspace, void *ptr);

/* =========================================================================
 * SceDisplay / SceGxm
 * ========================================================================= */
#define WP_DISPLAY_WIDTH  960
#define WP_DISPLAY_HEIGHT 544
#define WP_DISPLAY_STRIDE 960

typedef struct WpDisplayFrameBuf {
	SceSize size;
	void *base;
	uint32_t pitch;
	uint32_t pixelformat;
	uint32_t width;
	uint32_t height;
} WpDisplayFrameBuf;

extern int32_t sceDisplaySetFrameBuf(const WpDisplayFrameBuf *pParam, int sync);
extern int32_t sceDisplayWaitVblankStartMulti(uint32_t vcount);
extern int32_t sceDisplayWaitSetFrameBuf(void);
extern int32_t sceDisplayWaitSetFrameBufMulti(uint32_t vcount);
extern int32_t sceDisplayGetVcount(void);

typedef struct SceGxmContext SceGxmContext;
typedef struct SceGxmRenderTarget SceGxmRenderTarget;
typedef struct SceGxmSyncObject SceGxmSyncObject;
typedef struct SceGxmShaderPatcher SceGxmShaderPatcher;
typedef struct SceGxmRegisteredProgram *SceGxmShaderPatcherId;
typedef struct SceGxmProgram SceGxmProgram;
typedef struct SceGxmProgramParameter SceGxmProgramParameter;
typedef struct SceGxmVertexProgram SceGxmVertexProgram;
typedef struct SceGxmFragmentProgram SceGxmFragmentProgram;

typedef struct WpGxmInitializeParams {
	uint32_t flags;
	uint32_t displayQueueMaxPendingCount;
	void (*displayQueueCallback)(const void *callbackData);
	uint32_t displayQueueCallbackDataSize;
	SceSize parameterBufferSize;
} WpGxmInitializeParams;

typedef struct WpGxmContextParams {
	void *hostMem;
	SceSize hostMemSize;
	void *vdmRingBufferMem;
	SceSize vdmRingBufferMemSize;
	void *vertexRingBufferMem;
	SceSize vertexRingBufferMemSize;
	void *fragmentRingBufferMem;
	SceSize fragmentRingBufferMemSize;
	void *fragmentUsseRingBufferMem;
	SceSize fragmentUsseRingBufferMemSize;
	uint32_t fragmentUsseRingBufferOffset;
} WpGxmContextParams;

typedef struct WpGxmRenderTargetParams {
	uint32_t flags;
	uint16_t width;
	uint16_t height;
	uint16_t scenesPerFrame;
	uint16_t multisampleMode;
	uint32_t multisampleLocations;
	SceUID driverMemBlock;
} WpGxmRenderTargetParams;

typedef struct WpGxmColorSurface {
	uint32_t pbeEmitWords[6];
	uint32_t outputRegisterSize;
	uint32_t backgroundTex[4];
} WpGxmColorSurface;

typedef struct WpGxmDepthStencilSurface {
	uint32_t zlsControl;
	void *depthData;
	void *stencilData;
	float backgroundDepth;
	uint32_t backgroundControl;
} WpGxmDepthStencilSurface;

typedef struct WpGxmTexture {
	uint32_t controlWords[4];
} WpGxmTexture;

typedef struct WpGxmNotification {
	volatile uint32_t *address;
	uint32_t value;
} WpGxmNotification;

typedef struct WpGxmVertexAttribute {
	uint16_t streamIndex;
	uint16_t offset;
	uint8_t format;
	uint8_t componentCount;
	uint16_t regIndex;
} WpGxmVertexAttribute;

typedef struct WpGxmVertexStream {
	uint16_t stride;
	uint16_t indexSource;
} WpGxmVertexStream;

typedef struct WpGxmBlendInfo {
	uint8_t colorMask;
	uint8_t colorFunc : 4;
	uint8_t alphaFunc : 4;
	uint8_t colorSrc : 4;
	uint8_t colorDst : 4;
	uint8_t alphaSrc : 4;
	uint8_t alphaDst : 4;
} WpGxmBlendInfo;

typedef struct WpGxmShaderPatcherParams {
	void *userData;
	void *(*hostAllocCallback)(void *userData, SceSize size);
	void (*hostFreeCallback)(void *userData, void *mem);
	void *(*bufferAllocCallback)(void *userData, SceSize size);
	void (*bufferFreeCallback)(void *userData, void *mem);
	void *bufferMem;
	SceSize bufferMemSize;
	void *(*vertexUsseAllocCallback)(void *userData, SceSize size, uint32_t *usseOffset);
	void (*vertexUsseFreeCallback)(void *userData, void *mem);
	void *vertexUsseMem;
	SceSize vertexUsseMemSize;
	uint32_t vertexUsseOffset;
	void *(*fragmentUsseAllocCallback)(void *userData, SceSize size, uint32_t *usseOffset);
	void (*fragmentUsseFreeCallback)(void *userData, void *mem);
	void *fragmentUsseMem;
	SceSize fragmentUsseMemSize;
	uint32_t fragmentUsseOffset;
} WpGxmShaderPatcherParams;

extern int32_t sceGxmInitialize(const WpGxmInitializeParams *params);
extern int32_t sceGxmTerminate(void);
extern int32_t sceGxmCreateContext(const WpGxmContextParams *params, SceGxmContext **context);
extern int32_t sceGxmDestroyContext(SceGxmContext *context);
extern int32_t sceGxmCreateRenderTarget(const WpGxmRenderTargetParams *params, SceGxmRenderTarget **renderTarget);
extern int32_t sceGxmDestroyRenderTarget(SceGxmRenderTarget *renderTarget);
extern int32_t sceGxmColorSurfaceInit(WpGxmColorSurface *surface, uint32_t colorFormat, uint32_t surfaceType,
	uint32_t scaleMode, uint32_t outputRegisterSize, uint32_t width, uint32_t height, uint32_t strideInPixels, void *data);
extern int32_t sceGxmDepthStencilSurfaceInit(WpGxmDepthStencilSurface *surface, uint32_t depthStencilFormat,
	uint32_t surfaceType, uint32_t strideInSamples, void *depthData, void *stencilData);
extern int32_t sceGxmDepthStencilSurfaceInitDisabled(WpGxmDepthStencilSurface *surface);
extern int32_t sceGxmSyncObjectCreate(SceGxmSyncObject **syncObject);
extern int32_t sceGxmSyncObjectDestroy(SceGxmSyncObject *syncObject);
extern int32_t sceGxmMapMemory(void *base, SceSize size, uint32_t attribs);
extern int32_t sceGxmUnmapMemory(void *base);
extern int32_t sceGxmMapVertexUsseMemory(void *base, SceSize size, uint32_t *offset);
extern int32_t sceGxmUnmapVertexUsseMemory(void *base);
extern int32_t sceGxmMapFragmentUsseMemory(void *base, SceSize size, uint32_t *offset);
extern int32_t sceGxmUnmapFragmentUsseMemory(void *base);
extern int32_t sceGxmBeginScene(SceGxmContext *context, uint32_t flags, const SceGxmRenderTarget *renderTarget,
	const void *validRegion, SceGxmSyncObject *vertexSyncObject, SceGxmSyncObject *fragmentSyncObject,
	const WpGxmColorSurface *colorSurface, const WpGxmDepthStencilSurface *depthStencilSurface);
extern int32_t sceGxmMidSceneFlush(SceGxmContext *context, uint32_t flags, SceGxmSyncObject *vertexSyncObject,
	const WpGxmNotification *vertexNotification);
extern int32_t sceGxmEndScene(SceGxmContext *context, const WpGxmNotification *vertexNotification,
	const WpGxmNotification *fragmentNotification);
extern int32_t sceGxmFinish(SceGxmContext *context);
extern int32_t sceGxmPadHeartbeat(const WpGxmColorSurface *displaySurface, SceGxmSyncObject *displaySyncObject);
extern int32_t sceGxmDisplayQueueAddEntry(SceGxmSyncObject *oldBuffer, SceGxmSyncObject *newBuffer, const void *callbackData);
extern int32_t sceGxmNotificationWait(const WpGxmNotification *notification);
extern volatile uint32_t *sceGxmGetNotificationRegion(void);

extern int32_t sceGxmShaderPatcherCreate(const WpGxmShaderPatcherParams *params, SceGxmShaderPatcher **shaderPatcher);
extern int32_t sceGxmShaderPatcherDestroy(SceGxmShaderPatcher *shaderPatcher);
extern int32_t sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *shaderPatcher, const SceGxmProgram *programHeader,
	SceGxmShaderPatcherId *programId);
extern int32_t sceGxmShaderPatcherUnregisterProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmShaderPatcherId programId);
extern int32_t sceGxmShaderPatcherCreateVertexProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmShaderPatcherId programId,
	const WpGxmVertexAttribute *attributes, uint32_t attributeCount, const WpGxmVertexStream *streams,
	uint32_t streamCount, SceGxmVertexProgram **vertexProgram);
extern int32_t sceGxmShaderPatcherCreateFragmentProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmShaderPatcherId programId,
	uint32_t outputFormat, uint32_t multisampleMode, const WpGxmBlendInfo *blendInfo,
	const SceGxmProgram *vertexProgram, SceGxmFragmentProgram **fragmentProgram);
extern int32_t sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmVertexProgram *vertexProgram);
extern int32_t sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmFragmentProgram *fragmentProgram);
extern const SceGxmProgram *sceGxmShaderPatcherGetProgramFromId(SceGxmShaderPatcherId programId);

extern int32_t sceGxmProgramCheck(const SceGxmProgram *program);
extern uint32_t sceGxmProgramGetSize(const SceGxmProgram *program);
extern uint32_t sceGxmProgramGetParameterCount(const SceGxmProgram *program);
extern const SceGxmProgramParameter *sceGxmProgramGetParameter(const SceGxmProgram *program, uint32_t index);
extern const SceGxmProgramParameter *sceGxmProgramFindParameterByName(const SceGxmProgram *program, const char *name);
extern const char *sceGxmProgramParameterGetName(const SceGxmProgramParameter *parameter);
extern uint32_t sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *parameter);
extern uint32_t sceGxmProgramParameterGetCategory(const SceGxmProgramParameter *parameter);
extern uint32_t sceGxmProgramParameterGetComponentCount(const SceGxmProgramParameter *parameter);
extern uint32_t sceGxmProgramParameterGetArraySize(const SceGxmProgramParameter *parameter);

extern void sceGxmSetVertexProgram(SceGxmContext *context, const SceGxmVertexProgram *vertexProgram);
extern void sceGxmSetFragmentProgram(SceGxmContext *context, const SceGxmFragmentProgram *fragmentProgram);
extern int32_t sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext *context, void **uniformBuffer);
extern int32_t sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext *context, void **uniformBuffer);
extern int32_t sceGxmSetUniformDataF(void *uniformBuffer, const SceGxmProgramParameter *parameter,
	uint32_t componentOffset, uint32_t componentCount, const float *sourceData);
extern int32_t sceGxmSetVertexStream(SceGxmContext *context, uint32_t streamIndex, const void *streamData);
extern int32_t sceGxmSetFragmentTexture(SceGxmContext *context, uint32_t textureIndex, const WpGxmTexture *texture);
extern int32_t sceGxmDraw(SceGxmContext *context, uint32_t primType, uint32_t indexType,
	const void *indexData, uint32_t indexCount);
extern void sceGxmSetViewport(SceGxmContext *context, float xOffset, float xScale, float yOffset, float yScale,
	float zOffset, float zScale);
extern void sceGxmSetViewportEnable(SceGxmContext *context, uint32_t enable);
extern void sceGxmSetRegionClip(SceGxmContext *context, uint32_t mode, uint32_t xMin, uint32_t yMin, uint32_t xMax, uint32_t yMax);
extern void sceGxmSetCullMode(SceGxmContext *context, uint32_t mode);
extern void sceGxmSetFrontDepthFunc(SceGxmContext *context, uint32_t func);
extern void sceGxmSetBackDepthFunc(SceGxmContext *context, uint32_t func);
extern void sceGxmSetFrontDepthWriteEnable(SceGxmContext *context, uint32_t enable);
extern void sceGxmSetBackDepthWriteEnable(SceGxmContext *context, uint32_t enable);
extern void sceGxmSetFrontPolygonMode(SceGxmContext *context, uint32_t mode);
extern void sceGxmSetBackPolygonMode(SceGxmContext *context, uint32_t mode);
extern void sceGxmSetTwoSidedEnable(SceGxmContext *context, uint32_t enable);

extern int32_t sceGxmTextureInitLinear(WpGxmTexture *texture, const void *data, uint32_t texFormat,
	uint32_t width, uint32_t height, uint32_t mipCount);
extern int32_t sceGxmTextureInitSwizzled(WpGxmTexture *texture, const void *data, uint32_t texFormat,
	uint32_t width, uint32_t height, uint32_t mipCount);
extern int32_t sceGxmTextureInitSwizzledArbitrary(WpGxmTexture *texture, const void *data, uint32_t texFormat,
	uint32_t width, uint32_t height, uint32_t mipCount);
extern int32_t sceGxmTextureInitTiled(WpGxmTexture *texture, const void *data, uint32_t texFormat,
	uint32_t width, uint32_t height, uint32_t mipCount);
extern int32_t sceGxmTextureSetMinFilter(WpGxmTexture *texture, uint32_t minFilter);
extern int32_t sceGxmTextureSetMagFilter(WpGxmTexture *texture, uint32_t magFilter);
extern int32_t sceGxmTextureSetMipFilter(WpGxmTexture *texture, uint32_t mipFilter);
extern int32_t sceGxmTextureSetUAddrModeSafe(WpGxmTexture *texture, uint32_t addrMode);
extern int32_t sceGxmTextureSetVAddrModeSafe(WpGxmTexture *texture, uint32_t addrMode);
extern int32_t sceGxmTextureSetPalette(WpGxmTexture *texture, const void *paletteData);
extern int32_t sceGxmTextureSetData(WpGxmTexture *texture, const void *data);
extern void *sceGxmTextureGetData(const WpGxmTexture *texture);
extern uint32_t sceGxmTextureGetWidth(const WpGxmTexture *texture);
extern uint32_t sceGxmTextureGetHeight(const WpGxmTexture *texture);
extern uint32_t sceGxmTextureGetFormat(const WpGxmTexture *texture);
extern uint32_t sceGxmTextureGetType(const WpGxmTexture *texture);

/* =========================================================================
 * SceTouch / SceCtrl / SceMotion / SceCamera
 * ========================================================================= */
#define WP_TOUCH_PORT_FRONT 0
#define WP_TOUCH_PORT_BACK  1

typedef struct WpTouchPanelInfo {
	int16_t minAaX, minAaY, maxAaX, maxAaY;
	int16_t minDispX, minDispY, maxDispX, maxDispY;
	uint8_t minForce, maxForce;
	uint8_t reserved[30];
} WpTouchPanelInfo;

typedef struct WpTouchReport {
	uint8_t id;
	uint8_t force;
	int16_t x;
	int16_t y;
	uint8_t reserved[8];
	uint16_t info;
} WpTouchReport;

typedef struct WpTouchData {
	uint64_t timeStamp;
	uint32_t status;
	uint32_t reportNum;
	WpTouchReport report[8];
} WpTouchData;

extern int32_t sceTouchGetPanelInfo(uint32_t port, WpTouchPanelInfo *pPanelInfo);
extern int32_t sceTouchSetSamplingState(uint32_t port, uint32_t state);
extern int32_t sceTouchEnableTouchForce(uint32_t port);
extern int32_t sceTouchRead(uint32_t port, WpTouchData *pData, uint32_t nBufs);
extern int32_t sceTouchPeek(uint32_t port, WpTouchData *pData, uint32_t nBufs);

typedef struct WpCtrlData {
	uint64_t timeStamp;
	uint32_t buttons;
	uint8_t lx, ly, rx, ry;
	uint8_t reserved[16];
} WpCtrlData;

extern int32_t sceCtrlReadBufferPositive(int port, WpCtrlData *padData, int count);

typedef struct WpFVector3 {
	float x, y, z;
} WpFVector3;

typedef struct WpFQuaternion {
	float x, y, z, w;
} WpFQuaternion;

typedef struct WpFMatrix4 {
	float m[4][4];
} WpFMatrix4;

typedef struct WpMotionState {
	uint64_t timestamp;
	WpFVector3 acceleration;
	WpFVector3 angularVelocity;
	uint8_t reserved1[12];
	WpFQuaternion deviceQuat;
	WpFMatrix4 rotationMatrix;
	WpFMatrix4 nedMatrix;
	uint8_t reserved2[4];
	WpFVector3 basicOrientation;
	uint64_t hostTimestamp;
	uint8_t reserved3[36];
	uint8_t basicOrientationContext;
	uint8_t reserved4[3];
} WpMotionState;

extern int32_t sceMotionStartSampling(void);
extern int32_t sceMotionStopSampling(void);
extern int32_t sceMotionReset(void);
extern int32_t sceMotionSetDeadband(int enable);
extern int32_t sceMotionSetTiltCorrection(int enable);
extern int32_t sceMotionGetState(WpMotionState *motionState);

typedef struct WpCameraInfo {
	SceSize size;
	uint16_t priority;
	uint16_t format;
	uint16_t resolution;
	uint16_t framerate;
	uint16_t width;
	uint16_t height;
	uint16_t range;
	uint16_t reservedWord;
	SceSize sizeIBase;
	SceSize sizeUBase;
	SceSize sizeVBase;
	void *pIBase;
	void *pUBase;
	void *pVBase;
	uint16_t pitch;
	uint16_t buffer;
} WpCameraInfo;

typedef struct WpCameraRead {
	SceSize size;
	int32_t mode;
	int32_t reservedWord;
	int32_t status;
	uint64_t iFrame;
	uint64_t qwTimestamp;
	SceSize sizeIBase;
	SceSize sizeUBase;
	SceSize sizeVBase;
	void *pvIBase;
	void *pvUBase;
	void *pvVBase;
} WpCameraRead;

extern int32_t sceCameraOpen(int devnum, WpCameraInfo *pInfo);
extern int32_t sceCameraClose(int devnum);
extern int32_t sceCameraStart(int devnum);
extern int32_t sceCameraStop(int devnum);
extern int32_t sceCameraRead(int devnum, WpCameraRead *pRead);
extern int32_t sceCameraIsActive(int devnum);

/* =========================================================================
 * SceAudio / SceAudioIn / SceShutterSound / SceAppMgr / ScePower / SceRtc
 * ========================================================================= */
extern int32_t sceAudioOutOpenPort(int type, int len, int freq, int mode);
extern int32_t sceAudioOutReleasePort(int port);
extern int32_t sceAudioOutOutput(int port, const void *buf);
extern int32_t sceAudioOutSetVolume(int port, int chFlag, const int *vol);
extern int32_t sceAudioOutGetAdopt(int type);

extern int32_t sceAudioInOpenPort(int portType, int grain, int freq, int param);
extern int32_t sceAudioInReleasePort(int port);
extern int32_t sceAudioInInput(int port, void *destPtr);
extern int32_t sceAudioInGetAdopt(int portType);
extern int32_t sceAudioInGetStatus(int select);

extern int32_t sceShutterSoundPlay(uint32_t type);
extern int32_t sceAppMgrAcquireBgmPort(void);
extern int32_t sceAppMgrReleaseBgmPort(void);
extern int32_t scePowerSetConfigurationMode(int mode);
extern int32_t sceRtcGetCurrentClockLocalTime(WpSceDateTime *timeOut);
extern int32_t sceRtcGetCurrentTick(uint64_t *tickOut);

/* =========================================================================
 * SceSysmodule / SceAppUtil / SceCommonDialog / SceScreenShot
 * ========================================================================= */
extern int32_t sceSysmoduleLoadModule(uint16_t id);
extern int32_t sceSysmoduleUnloadModule(uint16_t id);

typedef struct WpAppUtilInitParam {
	SceSize workBufSize;
	uint8_t reserved[60];
} WpAppUtilInitParam;

typedef struct WpAppUtilBootParam {
	uint32_t attr;
	uint32_t appVersion;
	uint8_t reserved[32];
} WpAppUtilBootParam;

extern int32_t sceAppUtilInit(const WpAppUtilInitParam *initParam, WpAppUtilBootParam *bootParam);
extern int32_t sceAppUtilSystemParamGetInt(uint32_t paramId, int *value);
extern int32_t sceAppUtilSaveDataSlotGetParam(uint32_t slotId, void *param, void *extParam);
extern int32_t sceAppUtilSaveDataDataSave(const void *slot, const void *files, uint32_t fileNum,
	const void *mountPoint, SceSize *requiredSizeKiB);
extern int32_t sceAppUtilSaveDataDataRemove(const void *slot, const void *files, uint32_t fileNum,
	const void *mountPoint);

typedef struct WpCommonDialogConfigParam {
	uint32_t sdkVersion;
	int32_t language;
	int32_t enterButtonAssign;
	uint8_t reserved[32];
} WpCommonDialogConfigParam;

typedef struct WpCommonDialogUpdateParam {
	struct {
		WpGxmColorSurface colorSurfaceData;
		void *surfaceSyncObject;
	} renderTarget;
	void *displaySyncObject;
	uint8_t reserved[32];
} WpCommonDialogUpdateParam;

extern int32_t sceCommonDialogSetConfigParam(const WpCommonDialogConfigParam *configParam);
extern int32_t sceCommonDialogUpdate(const WpCommonDialogUpdateParam *updateParam);
extern int32_t sceMsgDialogInit(const void *param);
extern int32_t sceMsgDialogGetStatus(void);
extern int32_t sceMsgDialogTerm(void);
extern int32_t sceNpTrophySetupDialogInit(const void *param);
extern int32_t sceNpTrophySetupDialogGetStatus(void);
extern int32_t sceNpTrophySetupDialogGetResult(void *resultOut);
extern int32_t sceNpTrophySetupDialogTerm(void);

extern int32_t sceScreenShotEnable(void);
extern int32_t sceScreenShotDisable(void);
extern int32_t sceScreenShotSetParam(const void *param);

/* =========================================================================
 * SceNpManager / SceNpTrophy / SceNpActivity
 * ========================================================================= */
extern int32_t sceNpInit(const void *opt);
extern int32_t sceNpTerm(void);
extern int32_t sceNpTrophyInit(const void *opt);
extern int32_t sceNpTrophyTerm(void);
extern int32_t sceNpTrophyCreateContext(int32_t *context, const void *commId, const void *commSign, uint64_t options);
extern int32_t sceNpTrophyDestroyContext(int32_t context);
extern int32_t sceNpTrophyCreateHandle(int32_t *handle);
extern int32_t sceNpTrophyDestroyHandle(int32_t handle);
extern int32_t sceNpTrophyGetGameInfo(int32_t context, int32_t handle, void *details, void *data);
extern int32_t sceNpTrophyGetTrophyUnlockState(int32_t context, int32_t handle, void *flags, uint32_t *count);
extern int32_t sceNpTrophyUnlockTrophy(int32_t context, int32_t handle, int32_t trophyId, int32_t *platinumId);
extern int32_t sceNpActivityInit(const void *opt);
extern int32_t sceNpActivityTerm(void);
extern int32_t sceNpActivityPostStatus(const void *statusParam);

/* =========================================================================
 * SceJpeg / SceJpegEnc / ScePvf / SceCodecEngine / SceAudiodec / SceVideodec
 * ========================================================================= */
extern int32_t sceJpegInitMJpegWithParam(const void *param);
extern int32_t sceJpegFinishMJpeg(void);
extern int32_t sceJpegGetOutputInfo(const uint8_t *pJpeg, SceSize isize, int32_t format, int32_t mode, void *pOutputInfo);
extern int32_t sceJpegDecodeMJpeg(const uint8_t *pJpeg, SceSize isize, void *pRGBA, SceSize osize, int32_t decodeMode,
	void *pTempBuffer, SceSize tempBufferSize, void *pCoefBuffer, SceSize coefBufferSize);
extern int32_t sceJpegDecodeMJpegYCbCr(const uint8_t *pJpeg, SceSize isize, uint8_t *pYCbCr, SceSize osize,
	int32_t decodeMode, void *pCoefBuffer, SceSize coefBufferSize);
extern int32_t sceJpegCsc(void *pRGBA, const uint8_t *pYCbCr, int32_t xysize, int32_t iFrameWidth,
	int32_t colorOption, int32_t sampling);

extern int32_t sceJpegEncoderGetContextSize(void);
extern int32_t sceJpegEncoderInitWithParam(void *context, int32_t inWidth, int32_t inHeight, int32_t pixelFormat,
	void *outBuffer, SceSize outSize, int32_t option, const void *param);
extern int32_t sceJpegEncoderSetHeaderMode(void *context, int32_t mode);
extern int32_t sceJpegEncoderCsc(void *context, void *outBuffer, const void *inBuffer, int32_t inPitch, int32_t inPixelFormat);
extern int32_t sceJpegEncoderEncode(void *context, const void *inBuffer);
extern int32_t sceJpegEncoderEnd(void *context);

extern int32_t sceCodecEngineOpenUnmapMemBlock(void *pMemBlock, uint32_t memBlockSize);
extern int32_t sceCodecEngineCloseUnmapMemBlock(int32_t uid);
extern uintptr_t sceCodecEngineAllocMemoryFromUnmapMemBlock(int32_t uid, uint32_t size, uint32_t alignment);
extern int32_t sceCodecEngineFreeMemoryFromUnmapMemBlock(int32_t uid, uintptr_t p);

extern int32_t sceAudiodecInitLibrary(uint32_t codecType, void *pInitParam);
extern int32_t sceAudiodecTermLibrary(uint32_t codecType);
extern int32_t sceAudiodecGetContextSize(void *pCtrl, uint32_t codecType);
extern int32_t sceAudiodecCreateDecoder(void *pCtrl, uint32_t codecType);
extern int32_t sceAudiodecCreateDecoderExternal(void *pCtrl, uint32_t codecType, uintptr_t vaContext, uint32_t contextSize);
extern int32_t sceAudiodecDeleteDecoder(void *pCtrl);
extern int32_t sceAudiodecDeleteDecoderExternal(void *pCtrl, uintptr_t *pVaContext);
extern int32_t sceAudiodecDecode(void *pCtrl);
extern int32_t sceAudiodecClearContext(void *pCtrl);

extern int32_t sceVideodecQueryMemSize(uint32_t codecType, const void *pInitInfo, uint32_t *pMemSize);
extern int32_t sceVideodecInitLibraryWithUnmapMem(uint32_t codecType, const void *pInitInfo);
extern int32_t sceVideodecTermLibrary(uint32_t codecType);
extern int32_t sceAvcdecQueryDecoderMemSize(uint32_t codecType, const void *pInitInfo, void *pDecoderInfo);
extern int32_t sceAvcdecCreateDecoder(uint32_t codecType, void *pCtrl, const void *pInitInfo);
extern int32_t sceAvcdecDeleteDecoder(void *pCtrl);
extern int32_t sceAvcdecDecode(const void *pCtrl, const void *pAuInfo, void *pArrayPicture);

/* ScePvf */
typedef void *ScePvfLibId;
typedef void *ScePvfFontId;
typedef struct WpPvfInitRec {
	uint32_t maxNumFonts;
	void *userData;
	void *(*allocFunc)(void *userData, uint32_t size);
	void *(*reallocFunc)(void *userData, void *ptr, uint32_t size);
	void (*freeFunc)(void *userData, void *ptr);
} WpPvfInitRec;

extern ScePvfLibId scePvfNewLib(WpPvfInitRec *initParam, int32_t *errorCode);
extern int32_t scePvfDoneLib(ScePvfLibId libId);
extern int32_t scePvfGetNumFontList(ScePvfLibId libId, int32_t *errorCode);
extern int32_t scePvfFindOptimumFont(ScePvfLibId libId, const void *fontStyle, int32_t *errorCode);
extern ScePvfFontId scePvfOpen(ScePvfLibId libId, int32_t fontIndex, uint32_t mode, int32_t *errorCode);
extern ScePvfFontId scePvfOpenUserFile(ScePvfLibId libId, const char *filename, uint32_t mode, int32_t *errorCode);
extern ScePvfFontId scePvfOpenUserMemory(ScePvfLibId libId, void *addr, SceSize size, int32_t *errorCode);
extern int32_t scePvfClose(ScePvfFontId fontId);
extern int32_t scePvfFlush(ScePvfFontId fontId);
extern int32_t scePvfSetResolution(ScePvfLibId libId, float hRes, float vRes);
extern int32_t scePvfSetEM(ScePvfLibId libId, float emValue);
extern int32_t scePvfSetCharSize(ScePvfFontId fontId, float hSize, float vSize);
extern int32_t scePvfSetEmboldenRate(ScePvfFontId fontId, float rate);
extern int32_t scePvfSetSkewValue(ScePvfFontId fontId, float angleX, float angleY);
extern int32_t scePvfIsElement(ScePvfFontId fontId, uint16_t charCode);
extern int32_t scePvfGetFontInfo(ScePvfFontId fontId, void *fontInfo);
extern int32_t scePvfGetCharInfo(ScePvfFontId fontId, uint16_t charCode, void *charInfo);
extern int32_t scePvfGetCharGlyphImage(ScePvfFontId fontId, uint16_t charCode, void *glyphImage);

/* SceFios2 (0.996.070) */
extern int32_t sceFiosInitialize(const void *pParams);
extern void sceFiosTerminate(void);
extern int32_t sceFiosFHOpenSync(const void *pAttr, int32_t *pOutFH, const char *pPath, const void *pOpenParams);
extern int32_t sceFiosFHCloseSync(const void *pAttr, int32_t fh);
extern int64_t sceFiosFHReadSync(const void *pAttr, int32_t fh, void *pBuf, int64_t length);
extern int64_t sceFiosFHGetSize(int32_t fh);

#ifdef __cplusplus
}
#endif

#endif
