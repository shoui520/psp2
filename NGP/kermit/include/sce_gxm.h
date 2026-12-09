#ifndef NGP_KERMIT_SCE_GXM_H
#define NGP_KERMIT_SCE_GXM_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Display constants */
#define SCE_DISPLAY_PIXELFORMAT_A8B8G8R8  0x00000000
#define SCE_DISPLAY_SETBUF_IMMEDIATE      0
#define SCE_DISPLAY_SETBUF_NEXTFRAME      1

typedef struct SceDisplayFrameBuf {
	SceSize   size;
	void     *base;
	SceUInt32 pitch;
	SceUInt32 pixelformat;
	SceUInt32 width;
	SceUInt32 height;
} SceDisplayFrameBuf;

int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *pParam, int sync);
int sceDisplaySetFrameBufInternal(int head, int index, const SceDisplayFrameBuf *pParam, int sync);
int sceDisplayGetFrameBuf(SceDisplayFrameBuf *pParam, int sync);
int sceDisplayWaitVblankStart(void);
int sceDisplayWaitVblankStartCB(void);
int sceDisplayWaitSetFrameBuf(void);

/* GXM constants */
#define SCE_GXM_MEMORY_ATTRIB_READ   1
#define SCE_GXM_MEMORY_ATTRIB_WRITE  2
#define SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE (16 * 1024 * 1024)
#define SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE  (128 * 1024)
#define SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE (2 * 1024 * 1024)
#define SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE (512 * 1024)
#define SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE (16 * 1024)
#define SCE_GXM_TILE_SIZEX 32
#define SCE_GXM_TILE_SIZEY 32

typedef enum SceGxmColorFormat {
	SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR = 0x00000000,
	SCE_GXM_COLOR_FORMAT_A8B8G8R8      = 0x00000000,
} SceGxmColorFormat;

typedef enum SceGxmColorSurfaceType {
	SCE_GXM_COLOR_SURFACE_LINEAR = 0x00000000,
	SCE_GXM_COLOR_SURFACE_TILED  = 0x04000000,
	SCE_GXM_COLOR_SURFACE_SWIZZLED = 0x08000000,
} SceGxmColorSurfaceType;

typedef enum SceGxmColorSurfaceScaleMode {
	SCE_GXM_COLOR_SURFACE_SCALE_NONE           = 0x00000000,
	SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE = 0x00000001,
} SceGxmColorSurfaceScaleMode;

typedef enum SceGxmOutputRegisterSize {
	SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT = 0x00000000,
	SCE_GXM_OUTPUT_REGISTER_SIZE_64BIT = 0x00000001,
} SceGxmOutputRegisterSize;

typedef enum SceGxmOutputRegisterFormat {
	SCE_GXM_OUTPUT_REGISTER_FORMAT_DECLARED = 0,
	SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4   = 1,
	SCE_GXM_OUTPUT_REGISTER_FORMAT_HALF4    = 2,
} SceGxmOutputRegisterFormat;

typedef enum SceGxmMultisampleMode {
	SCE_GXM_MULTISAMPLE_NONE = 0,
	SCE_GXM_MULTISAMPLE_2X   = 1,
	SCE_GXM_MULTISAMPLE_4X   = 2,
} SceGxmMultisampleMode;

typedef enum SceGxmDepthStencilFormat {
	SCE_GXM_DEPTH_STENCIL_FORMAT_DF32  = 0x00044000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_S8    = 0x00022000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_DF32_S8 = 0x00066000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24 = 0x01266000,
	SCE_GXM_DEPTH_STENCIL_FORMAT_D16   = 0x02444000,
} SceGxmDepthStencilFormat;

typedef enum SceGxmDepthStencilSurfaceType {
	SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR = 0x00000000,
	SCE_GXM_DEPTH_STENCIL_SURFACE_TILED  = 0x00011000,
} SceGxmDepthStencilSurfaceType;

typedef enum SceGxmAttributeFormat {
	SCE_GXM_ATTRIBUTE_FORMAT_U8  = 0,
	SCE_GXM_ATTRIBUTE_FORMAT_S8  = 1,
	SCE_GXM_ATTRIBUTE_FORMAT_U16 = 2,
	SCE_GXM_ATTRIBUTE_FORMAT_S16 = 3,
	SCE_GXM_ATTRIBUTE_FORMAT_U8N = 4,
	SCE_GXM_ATTRIBUTE_FORMAT_S8N = 5,
	SCE_GXM_ATTRIBUTE_FORMAT_U16N = 6,
	SCE_GXM_ATTRIBUTE_FORMAT_S16N = 7,
	SCE_GXM_ATTRIBUTE_FORMAT_F16 = 8,
	SCE_GXM_ATTRIBUTE_FORMAT_F32 = 9,
} SceGxmAttributeFormat;

typedef enum SceGxmIndexSource {
	SCE_GXM_INDEX_SOURCE_INDEX_16BIT    = 0x00000000,
	SCE_GXM_INDEX_SOURCE_INDEX_32BIT    = 0x00000001,
	SCE_GXM_INDEX_SOURCE_INSTANCE_16BIT = 0x00000002,
	SCE_GXM_INDEX_SOURCE_INSTANCE_32BIT = 0x00000003,
} SceGxmIndexSource;

typedef enum SceGxmPrimitiveType {
	SCE_GXM_PRIMITIVE_TRIANGLES      = 0x00000000,
	SCE_GXM_PRIMITIVE_LINES          = 0x04000000,
	SCE_GXM_PRIMITIVE_POINTS         = 0x08000000,
	SCE_GXM_PRIMITIVE_TRIANGLE_STRIP = 0x0C000000,
	SCE_GXM_PRIMITIVE_TRIANGLE_FAN   = 0x10000000,
	SCE_GXM_PRIMITIVE_TRIANGLE_EDGES = 0x14000000,
} SceGxmPrimitiveType;

typedef enum SceGxmIndexFormat {
	SCE_GXM_INDEX_FORMAT_U16 = 0x00000000,
	SCE_GXM_INDEX_FORMAT_U32 = 0x01000000,
} SceGxmIndexFormat;

typedef enum SceGxmDepthFunc {
	SCE_GXM_DEPTH_FUNC_NEVER         = 0x00000000,
	SCE_GXM_DEPTH_FUNC_LESS          = 0x00400000,
	SCE_GXM_DEPTH_FUNC_EQUAL         = 0x00800000,
	SCE_GXM_DEPTH_FUNC_LESS_EQUAL    = 0x00C00000,
	SCE_GXM_DEPTH_FUNC_GREATER       = 0x01000000,
	SCE_GXM_DEPTH_FUNC_NOT_EQUAL     = 0x01400000,
	SCE_GXM_DEPTH_FUNC_GREATER_EQUAL = 0x01800000,
	SCE_GXM_DEPTH_FUNC_ALWAYS        = 0x01C00000,
} SceGxmDepthFunc;

typedef enum SceGxmDepthWriteMode {
	SCE_GXM_DEPTH_WRITE_DISABLED = 0x00100000,
	SCE_GXM_DEPTH_WRITE_ENABLED  = 0x00000000,
} SceGxmDepthWriteMode;

typedef enum SceGxmPolygonMode {
	SCE_GXM_POLYGON_MODE_TRIANGLE_FILL  = 0x00000000,
	SCE_GXM_POLYGON_MODE_TRIANGLE_LINE  = 0x00008000,
	SCE_GXM_POLYGON_MODE_TRIANGLE_POINT = 0x00010000,
} SceGxmPolygonMode;

typedef enum SceGxmTextureFormat {
	SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR = 0x0C001000,
	SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ARGB = 0x0C000000,
	SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_RGBA = 0x0C005000,
	SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB    = 0x05000000,
	SCE_GXM_TEXTURE_FORMAT_P8_ABGR       = 0x95001000,
	SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC0 = 0x90000000,
	SCE_GXM_TEXTURE_FORMAT_YUV420P2_CSC0 = 0x91000000,
	SCE_GXM_TEXTURE_FORMAT_YVU420P3_CSC0 = 0x92000000,
	SCE_GXM_TEXTURE_FORMAT_YUV420P3_CSC0 = 0x93000000,
	SCE_GXM_TEXTURE_FORMAT_U8U8U8_BGR    = 0x98001000,
	SCE_GXM_TEXTURE_FORMAT_U8U8U8_RGB    = 0x98000000,
} SceGxmTextureFormat;

typedef enum SceGxmTextureFilter {
	SCE_GXM_TEXTURE_FILTER_POINT  = 0,
	SCE_GXM_TEXTURE_FILTER_LINEAR = 1,
} SceGxmTextureFilter;

typedef enum SceGxmTextureMipFilter {
	SCE_GXM_TEXTURE_MIP_FILTER_DISABLED = 0,
	SCE_GXM_TEXTURE_MIP_FILTER_ENABLED  = 1,
} SceGxmTextureMipFilter;

typedef enum SceGxmTextureAddrMode {
	SCE_GXM_TEXTURE_ADDR_REPEAT                 = 0,
	SCE_GXM_TEXTURE_ADDR_MIRROR                 = 1,
	SCE_GXM_TEXTURE_ADDR_CLAMP                  = 2,
	SCE_GXM_TEXTURE_ADDR_MIRROR_CLAMP           = 3,
	SCE_GXM_TEXTURE_ADDR_REPEAT_IGNORE_BORDER   = 4,
	SCE_GXM_TEXTURE_ADDR_CLAMP_FULL_BORDER      = 5,
	SCE_GXM_TEXTURE_ADDR_CLAMP_IGNORE_BORDER    = 6,
	SCE_GXM_TEXTURE_ADDR_CLAMP_HALF_BORDER      = 7,
} SceGxmTextureAddrMode;

typedef enum SceGxmParameterCategory {
	SCE_GXM_PARAMETER_CATEGORY_ATTRIBUTE = 0,
	SCE_GXM_PARAMETER_CATEGORY_UNIFORM   = 1,
	SCE_GXM_PARAMETER_CATEGORY_SAMPLER   = 2,
	SCE_GXM_PARAMETER_CATEGORY_AUXILIARY_SURFACE = 3,
	SCE_GXM_PARAMETER_CATEGORY_UNIFORM_BUFFER    = 4,
} SceGxmParameterCategory;

/* Opaque GXM handles */
typedef struct SceGxmContext          SceGxmContext;
typedef struct SceGxmRenderTarget     SceGxmRenderTarget;
typedef struct SceGxmSyncObject       SceGxmSyncObject;
typedef struct SceGxmShaderPatcher    SceGxmShaderPatcher;
typedef struct SceGxmRegisteredProgram *SceGxmShaderPatcherId;
typedef struct SceGxmProgram          SceGxmProgram;
typedef struct SceGxmProgramParameter SceGxmProgramParameter;
typedef struct SceGxmVertexProgram    SceGxmVertexProgram;
typedef struct SceGxmFragmentProgram  SceGxmFragmentProgram;

typedef void (*SceGxmDisplayQueueCallback)(const void *callbackData);
typedef void *(*SceGxmShaderPatcherHostAllocCallback)(void *userData, SceUInt32 size);
typedef void  (*SceGxmShaderPatcherHostFreeCallback)(void *userData, void *mem);
typedef void *(*SceGxmShaderPatcherBufferAllocCallback)(void *userData, SceUInt32 size);
typedef void  (*SceGxmShaderPatcherBufferFreeCallback)(void *userData, void *mem);
typedef void *(*SceGxmShaderPatcherUsseAllocCallback)(void *userData, SceUInt32 size, SceUInt32 *usseOffset);
typedef void  (*SceGxmShaderPatcherUsseFreeCallback)(void *userData, void *mem);

typedef struct SceGxmInitializeParams {
	SceUInt32 flags;
	SceUInt32 displayQueueMaxPendingCount;
	SceGxmDisplayQueueCallback displayQueueCallback;
	SceUInt32 displayQueueCallbackDataSize;
	SceSize   parameterBufferSize;
} SceGxmInitializeParams;

typedef struct SceGxmContextParams {
	void     *hostMem;
	SceSize   hostMemSize;
	void     *vdmRingBufferMem;
	SceSize   vdmRingBufferMemSize;
	void     *vertexRingBufferMem;
	SceSize   vertexRingBufferMemSize;
	void     *fragmentRingBufferMem;
	SceSize   fragmentRingBufferMemSize;
	void     *fragmentUsseRingBufferMem;
	SceSize   fragmentUsseRingBufferMemSize;
	SceUInt32 fragmentUsseRingBufferOffset;
} SceGxmContextParams;

typedef struct SceGxmRenderTargetParams {
	SceUInt32 flags;
	SceUInt16 width;
	SceUInt16 height;
	SceUInt16 scenesPerFrame;
	SceUInt16 multisampleMode;
	SceUInt32 multisampleLocations;
	SceUID    driverMemBlock;
} SceGxmRenderTargetParams;

typedef struct SceGxmColorSurface {
	SceUInt32 pbeEmitWords[6];
	SceUInt32 outputRegisterSize;
	SceUInt32 backgroundTex[4];
} SceGxmColorSurface;

typedef struct SceGxmDepthStencilSurface {
	SceUInt32 zlsControl;
	void     *depthData;
	void     *stencilData;
	float     backgroundDepth;
	SceUInt32 backgroundControl;
} SceGxmDepthStencilSurface;

typedef struct SceGxmNotification {
	volatile SceUInt32 *address;
	SceUInt32           value;
} SceGxmNotification;

typedef struct SceGxmTexture {
	SceUInt32 controlWords[4];
} SceGxmTexture;

typedef struct SceGxmVertexAttribute {
	SceUInt16 streamIndex;
	SceUInt16 offset;
	SceUInt8  format;
	SceUInt8  componentCount;
	SceUInt16 regIndex;
} SceGxmVertexAttribute;

typedef struct SceGxmVertexStream {
	SceUInt16 stride;
	SceUInt16 indexSource;
} SceGxmVertexStream;

typedef struct SceGxmBlendInfo {
	SceUInt8 colorMask;
	SceUInt8 colorFunc : 4;
	SceUInt8 alphaFunc : 4;
	SceUInt8 colorSrc  : 4;
	SceUInt8 colorDst  : 4;
	SceUInt8 alphaSrc  : 4;
	SceUInt8 alphaDst  : 4;
} SceGxmBlendInfo;

typedef struct SceGxmShaderPatcherParams {
	void *userData;
	SceGxmShaderPatcherHostAllocCallback   hostAllocCallback;
	SceGxmShaderPatcherHostFreeCallback    hostFreeCallback;
	SceGxmShaderPatcherBufferAllocCallback bufferAllocCallback;
	SceGxmShaderPatcherBufferFreeCallback  bufferFreeCallback;
	void *bufferMem;
	SceSize bufferMemSize;
	SceGxmShaderPatcherUsseAllocCallback   vertexUsseAllocCallback;
	SceGxmShaderPatcherUsseFreeCallback    vertexUsseFreeCallback;
	void *vertexUsseMem;
	SceSize vertexUsseMemSize;
	SceUInt32 vertexUsseOffset;
	SceGxmShaderPatcherUsseAllocCallback   fragmentUsseAllocCallback;
	SceGxmShaderPatcherUsseFreeCallback    fragmentUsseFreeCallback;
	void *fragmentUsseMem;
	SceSize fragmentUsseMemSize;
	SceUInt32 fragmentUsseOffset;
} SceGxmShaderPatcherParams;

/* SceGxm API */
int sceGxmInitialize(const SceGxmInitializeParams *params);
int sceGxmTerminate(void);
int sceGxmMapMemory(void *base, SceSize size, SceUInt32 attr);
int sceGxmUnmapMemory(void *base);
int sceGxmMapVertexUsseMemory(void *base, SceSize size, SceUInt32 *offset);
int sceGxmUnmapVertexUsseMemory(void *base);
int sceGxmMapFragmentUsseMemory(void *base, SceSize size, SceUInt32 *offset);
int sceGxmUnmapFragmentUsseMemory(void *base);
int sceGxmCreateContext(const SceGxmContextParams *params, SceGxmContext **context);
int sceGxmDestroyContext(SceGxmContext *context);
int sceGxmGetRenderTargetMemSize(const SceGxmRenderTargetParams *params, SceUInt32 *driverMemSize);
int sceGxmCreateRenderTarget(const SceGxmRenderTargetParams *params, SceGxmRenderTarget **renderTarget);
int sceGxmDestroyRenderTarget(SceGxmRenderTarget *renderTarget);
int sceGxmRenderTargetGetDriverMemBlock(const SceGxmRenderTarget *renderTarget, SceUID *driverMemBlock);
int sceGxmColorSurfaceInit(SceGxmColorSurface *surface, SceGxmColorFormat colorFormat,
                           SceGxmColorSurfaceType surfaceType, SceGxmColorSurfaceScaleMode scaleMode,
                           SceGxmOutputRegisterSize outputRegisterSize, SceUInt32 width, SceUInt32 height,
                           SceUInt32 strideInPixels, void *data);
int sceGxmDepthStencilSurfaceInit(SceGxmDepthStencilSurface *surface, SceGxmDepthStencilFormat depthStencilFormat,
                                  SceGxmDepthStencilSurfaceType surfaceType, SceUInt32 strideInSamples,
                                  void *depthData, void *stencilData);
int sceGxmSyncObjectCreate(SceGxmSyncObject **syncObject);
int sceGxmSyncObjectDestroy(SceGxmSyncObject *syncObject);
int sceGxmDisplayQueueAddEntry(SceGxmSyncObject *oldBuffer, SceGxmSyncObject *newBuffer, const void *callbackData);
int sceGxmDisplayQueueFinish(void);
int sceGxmBeginScene(SceGxmContext *context, SceUInt32 flags, const SceGxmRenderTarget *renderTarget,
                     const void *validRegion, SceGxmSyncObject *vertexSyncObject,
                     SceGxmSyncObject *fragmentSyncObject, const SceGxmColorSurface *colorSurface,
                     const SceGxmDepthStencilSurface *depthStencilSurface);
int sceGxmEndScene(SceGxmContext *context, const SceGxmNotification *vertexNotification,
                   const SceGxmNotification *fragmentNotification);
void sceGxmFinish(SceGxmContext *context);
int  sceGxmPadHeartbeat(const SceGxmColorSurface *displaySurface, SceGxmSyncObject *displaySyncObject);
void sceGxmSetVertexProgram(SceGxmContext *context, const SceGxmVertexProgram *vertexProgram);
void sceGxmSetFragmentProgram(SceGxmContext *context, const SceGxmFragmentProgram *fragmentProgram);
int  sceGxmSetVertexStream(SceGxmContext *context, SceUInt32 streamIndex, const void *streamData);
int  sceGxmSetFragmentTexture(SceGxmContext *context, SceUInt32 textureIndex, const SceGxmTexture *texture);
int  sceGxmSetVertexTexture(SceGxmContext *context, SceUInt32 textureIndex, const SceGxmTexture *texture);
int  sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext *context, void **uniformBuffer);
int  sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext *context, void **uniformBuffer);
int  sceGxmSetUniformDataF(void *uniformBuffer, const SceGxmProgramParameter *parameter,
                           SceUInt32 componentOffset, SceUInt32 componentCount, const float *sourceData);
int  sceGxmDraw(SceGxmContext *context, SceGxmPrimitiveType primType, SceGxmIndexFormat indexType,
                const void *indexData, SceUInt32 indexCount);
void sceGxmSetFrontDepthFunc(SceGxmContext *context, SceGxmDepthFunc depthFunc);
void sceGxmSetFrontDepthWriteEnable(SceGxmContext *context, SceGxmDepthWriteMode enable);
void sceGxmSetFrontPolygonMode(SceGxmContext *context, SceGxmPolygonMode mode);

int sceGxmShaderPatcherCreate(const SceGxmShaderPatcherParams *params, SceGxmShaderPatcher **shaderPatcher);
int sceGxmShaderPatcherDestroy(SceGxmShaderPatcher *shaderPatcher);
int sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *shaderPatcher, const SceGxmProgram *programHeader,
                                       SceGxmShaderPatcherId *programId);
int sceGxmShaderPatcherUnregisterProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmShaderPatcherId programId);
const SceGxmProgram *sceGxmShaderPatcherGetProgramFromId(SceGxmShaderPatcherId programId);
int sceGxmShaderPatcherCreateVertexProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmShaderPatcherId programId,
                                           const SceGxmVertexAttribute *attributes, SceUInt32 attributeCount,
                                           const SceGxmVertexStream *streams, SceUInt32 streamCount,
                                           SceGxmVertexProgram **vertexProgram);
int sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmVertexProgram *vertexProgram);
int sceGxmShaderPatcherCreateFragmentProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmShaderPatcherId programId,
                                             SceGxmOutputRegisterFormat outputFormat, SceGxmMultisampleMode multisampleMode,
                                             const SceGxmBlendInfo *blendInfo, const SceGxmProgram *vertexProgram,
                                             SceGxmFragmentProgram **fragmentProgram);
int sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *shaderPatcher, SceGxmFragmentProgram *fragmentProgram);
const SceGxmProgram *sceGxmVertexProgramGetProgram(const SceGxmVertexProgram *vertexProgram);
const SceGxmProgramParameter *sceGxmProgramFindParameterByName(const SceGxmProgram *program, const char *name);
SceUInt32 sceGxmProgramGetParameterCount(const SceGxmProgram *program);
const SceGxmProgramParameter *sceGxmProgramGetParameter(const SceGxmProgram *program, SceUInt32 index);
SceGxmParameterCategory sceGxmProgramParameterGetCategory(const SceGxmProgramParameter *parameter);
SceUInt32 sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *parameter);

int sceGxmTextureInitLinear(SceGxmTexture *texture, const void *data, SceGxmTextureFormat texFormat,
                            SceUInt32 width, SceUInt32 height, SceUInt32 mipCount);
int sceGxmTextureInitSwizzled(SceGxmTexture *texture, const void *data, SceGxmTextureFormat texFormat,
                              SceUInt32 width, SceUInt32 height, SceUInt32 mipCount);
int sceGxmTextureInitSwizzledArbitrary(SceGxmTexture *texture, const void *data, SceGxmTextureFormat texFormat,
                                       SceUInt32 width, SceUInt32 height, SceUInt32 mipCount);
int sceGxmTextureInitCube(SceGxmTexture *texture, const void *data, SceGxmTextureFormat texFormat,
                          SceUInt32 width, SceUInt32 height, SceUInt32 mipCount);
int sceGxmTextureInitCubeArbitrary(SceGxmTexture *texture, const void *data, SceGxmTextureFormat texFormat,
                                   SceUInt32 width, SceUInt32 height, SceUInt32 mipCount);
int sceGxmTextureSetMinFilter(SceGxmTexture *texture, SceGxmTextureFilter minFilter);
int sceGxmTextureSetMagFilter(SceGxmTexture *texture, SceGxmTextureFilter magFilter);
int sceGxmTextureSetMipFilter(SceGxmTexture *texture, SceGxmTextureMipFilter mipFilter);
int sceGxmTextureSetUAddrMode(SceGxmTexture *texture, SceGxmTextureAddrMode addrMode);
int sceGxmTextureSetVAddrMode(SceGxmTexture *texture, SceGxmTextureAddrMode addrMode);
int sceGxmTextureSetPalette(SceGxmTexture *texture, const void *paletteData);
SceGxmTextureFormat sceGxmTextureGetFormat(const SceGxmTexture *texture);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_GXM_H */
