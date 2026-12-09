/*
 * NGP/kermit/src/application/factTest/objectTest.cpp
 *
 * Interactive 3D ObjectMovement orientation visualizer (GXM + SceMotion + DbgFont)
 * for SDK 4.00 factTest.
 */

#include "factTest.h"

namespace {

struct BasicVertex {
	float     x, y, z;
	SceUInt32 color;
};

struct ClearVertex {
	float x, y;
};

struct Mat4 {
	float m[4][4];
};

static SceGxmContext       *s_context = NULL;
static SceGxmContextParams  s_contextParams;
static SceGxmRenderTarget  *s_renderTarget = NULL;
static SceGxmRenderTargetParams s_rtParams;
static void                *s_displayBufData[3] = { NULL, NULL, NULL };
static SceGxmColorSurface   s_displaySurface[3];
static SceGxmSyncObject    *s_displaySync[3] = { NULL, NULL, NULL };
static SceGxmDepthStencilSurface s_depthSurface;
static SceGxmShaderPatcher *s_shaderPatcher = NULL;

static SceGxmShaderPatcherId  s_clearVertId = NULL;
static SceGxmShaderPatcherId  s_clearFragId = NULL;
static ClearVertex           *s_clearVerts = NULL;
static SceUInt16             *s_clearIndices = NULL;
static SceGxmVertexProgram   *s_clearVertProg = NULL;
static SceGxmFragmentProgram *s_clearFragProg = NULL;

static SceGxmShaderPatcherId  s_basicVertId = NULL;
static SceGxmShaderPatcherId  s_basicFragId = NULL;
static SceGxmVertexProgram   *s_basicVertProg = NULL;
static SceGxmFragmentProgram *s_basicFragProg = NULL;
static const SceGxmProgramParameter *s_wvpParam = NULL;
static BasicVertex           *s_objVerts = NULL;
static SceUInt16             *s_objIndices = NULL;
static Mat4                   s_projMatrix;

static SceUInt32              s_backBufIdx = 0;
static SceUInt32              s_frontBufIdx = 0;
static SceMotionState         s_motionState;

static SceUID s_vdmRingUid = -1;
static SceUID s_vertexRingUid = -1;
static SceUID s_fragmentRingUid = -1;
static SceUID s_fragmentUsseUid = -1;
static SceUID s_displayUid[3] = { -1, -1, -1 };
static SceUID s_depthUid = -1;
static SceUID s_patcherBufUid = -1;
static SceUID s_patcherVUsseUid = -1;
static SceUID s_patcherFUsseUid = -1;
static SceUID s_clearVertUid = -1;
static SceUID s_clearIdxUid = -1;
static SceUID s_objVertUid = -1;
static SceUID s_objIdxUid = -1;

static void *graphicsAlloc(int memType, SceSize size, SceUInt32 align, SceUInt32 attr, SceUID *outUid)
{
	SceUInt32 pageSize = (memType == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW) ? 0x40000u : 0x1000u;
	void *base = NULL;
	int ret = -1;

	if (align > pageSize) {
		printf("InvalidParameter(alignment), ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return NULL;
	}
	size = (size + pageSize - 1u) & ~(pageSize - 1u);
	*outUid = sceKernelAllocMemBlock("basic", memType, size, NULL);
	if (*outUid >= 0) {
		ret = sceKernelGetMemBlockBase(*outUid, &base);
		if (ret >= 0) {
			ret = sceGxmMapMemory(base, size, attr);
			if (ret < 0)
				printf("sceGxmMapMemory(), ret=0x%08x\n", ret);
		} else {
			printf("sceKernelGetMemBlockBase(), ret=0x%08x\n", ret);
		}
	} else {
		ret = *outUid;
		printf("sceKernelAllocMemBlock(), ret=0x%08x\n", ret);
	}
	if (ret < 0) {
		if (*outUid >= 0)
			sceKernelFreeMemBlock(*outUid);
		return NULL;
	}
	return base;
}

static int graphicsFree(SceUID uid)
{
	void *base = NULL;
	int ret;

	if (uid < 0) {
		pdDbgPrint("%s:%d: error: InvalidParameter(uid<0), ret=0x%08x\n", "objectTest.cpp", 1163, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "objectTest.cpp", 1169, ret);
		return ret;
	}
	ret = sceGxmUnmapMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapMemory(), ret=0x%08x\n", "objectTest.cpp", 1175, ret);
		return ret;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "objectTest.cpp", 1181, ret);
	return ret;
}

static void *vertexUsseAlloc(SceSize size, SceUID *outUid, SceUInt32 *outOffset)
{
	void *base = NULL;
	int ret = -1;

	size = (size + 4095u) & ~4095u;
	*outUid = sceKernelAllocMemBlock("basic", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, size, NULL);
	if (*outUid >= 0) {
		ret = sceKernelGetMemBlockBase(*outUid, &base);
		if (ret >= 0) {
			ret = sceGxmMapVertexUsseMemory(base, size, outOffset);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: sceGxmMapVertexUsseMemory(), ret=0x%08x\n", "objectTest.cpp", 1214, ret);
		} else {
			pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "objectTest.cpp", 1209, ret);
		}
	} else {
		ret = *outUid;
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlcok(), ret=0x%08x\n", "objectTest.cpp", 1204, ret);
	}
	if (ret < 0) {
		if (*outUid >= 0)
			sceKernelFreeMemBlock(*outUid);
		return NULL;
	}
	return base;
}

static int vertexUsseFree(SceUID uid)
{
	void *base = NULL;
	int ret;

	if (uid < 0) {
		pdDbgPrint("%s:%d: error: InvalidParameter(uid<0), ret=0x%08x\n", "objectTest.cpp", 1239, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "objectTest.cpp", 1244, ret);
		return ret;
	}
	ret = sceGxmUnmapVertexUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapVertexUsseMemory(), ret=0x%08x\n", "objectTest.cpp", 1249, ret);
		return ret;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "objectTest.cpp", 1254, ret);
	return ret;
}

static void *fragmentUsseAlloc(SceSize size, SceUID *outUid, SceUInt32 *outOffset)
{
	void *base = NULL;
	int ret = -1;

	size = (size + 4095u) & ~4095u;
	*outUid = sceKernelAllocMemBlock("basic", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, size, NULL);
	if (*outUid >= 0) {
		ret = sceKernelGetMemBlockBase(*outUid, &base);
		if (ret >= 0) {
			ret = sceGxmMapFragmentUsseMemory(base, size, outOffset);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: sceGxmMapFragmentUsseMemory(), ret=0x%08x\n", "objectTest.cpp", 1290, ret);
		} else {
			pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "objectTest.cpp", 1284, ret);
		}
	} else {
		ret = *outUid;
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "objectTest.cpp", 1278, ret);
	}
	if (ret < 0) {
		if (*outUid >= 0)
			sceKernelFreeMemBlock(*outUid);
		return NULL;
	}
	return base;
}

static int fragmentUsseFree(SceUID uid)
{
	void *base = NULL;
	int ret;

	if (uid < 0) {
		pdDbgPrint("%s:%d: error: InvalidParameter(uid<0), ret=0x%08x\n", "objectTest.cpp", 1316, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "objectTest.cpp", 1321, ret);
		return ret;
	}
	ret = sceGxmUnmapFragmentUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapFragmentUsseMemory(), ret=0x%08x\n", "objectTest.cpp", 1326, ret);
		return ret;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "objectTest.cpp", 1331, ret);
	return ret;
}

static void *patcherHostAlloc(void *userData, SceUInt32 size)
{
	(void)userData;
	return malloc(size);
}

static void patcherHostFree(void *userData, void *mem)
{
	(void)userData;
	free(mem);
}

static void mat4Identity(Mat4 *dst)
{
	memset(dst, 0, sizeof(*dst));
	dst->m[0][0] = 1.0f;
	dst->m[1][1] = 1.0f;
	dst->m[2][2] = 1.0f;
	dst->m[3][3] = 1.0f;
}

static void mat4Mul(Mat4 *dst, const Mat4 *a, const Mat4 *b)
{
	Mat4 r;
	int i, j, k;
	for (i = 0; i < 4; i++) {
		for (j = 0; j < 4; j++) {
			float s = 0.0f;
			for (k = 0; k < 4; k++)
				s += a->m[i][k] * b->m[k][j];
			r.m[i][j] = s;
		}
	}
	*dst = r;
}

static void drawDebugOverlay(void *fbAddr)
{
	struct {
		void     *fb;
		SceUInt32 pitch;
		SceUInt32 format;
		SceUInt32 width;
		SceUInt32 height;
	} dbgFb;
	char buf[256];
	const SceFMatrix4 *rm = &s_motionState.rotationMatrix;

	memset(buf, 0, sizeof(buf));
	strcpy(buf, sceMotionGetTiltCorrection() ? "Tilt Correction ON\n" : "Tilt Correction OFF\n");
	sceDbgFontPrint(20, 20, 0xFF00FF00u, buf);

	strcpy(buf, sceMotionGetDeadband() ? "Deadband ON\n" : "Deadband OFF\n");
	sceDbgFontPrint(20, 40, 0xFF00FF00u, buf);

	sceDbgFontPrint(20, 60, 0xFF00FF00u,
	                sceMotionGetGyroBiasCorrection() ? "GyroBias Correction ON " : "GyroBias Correction OFF");

	snprintf(buf, sizeof(buf), "[RotationMatrix]\n%f %f %f\n%f %f %f\n%f %f %f",
	         rm->x.x, rm->y.x, rm->z.x,
	         rm->x.y, rm->y.y, rm->z.y,
	         rm->x.z, rm->y.z, rm->z.z);
	sceDbgFontPrint(20, 90, 0xFF00FF00u, buf);

	float qw = s_motionState.deviceQuat.w;
	if (qw > 1.0f) qw = 1.0f;
	if (qw < -1.0f) qw = -1.0f;
	float angle = (acosf(qw) * 2.0f * 180.0f) / 3.14f;
	snprintf(buf, sizeof(buf), "Angle: %f\n", angle);
	sceDbgFontPrint(20, 424, 0xFF0000FFu, buf);

	snprintf(buf, sizeof(buf), "Accl: x:%+5.3f , y:%+5.3f , z:%+5.3f",
	         s_motionState.acceleration.x,
	         s_motionState.acceleration.y,
	         s_motionState.acceleration.z);
	sceDbgFontPrint(40, 450, 0xFF00FF00u, buf);

	dbgFb.fb = fbAddr;
	dbgFb.pitch = 1024;
	dbgFb.format = 0;
	dbgFb.width = 960;
	dbgFb.height = 544;
	sceDbgFontFlush(&dbgFb);
}

static void displayCallback(const void *callbackData)
{
	SceDisplayFrameBuf fb;
	void *const *addrPtr = (void *const *)callbackData;
	int ret;

	drawDebugOverlay(*addrPtr);
	memset(&fb, 0, sizeof(fb));
	fb.size = sizeof(fb);
	fb.base = *addrPtr;
	fb.pitch = 1024;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width = 960;
	fb.height = 544;
	ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceDisplaySetFrameBuf(), ret=0x%08x\n", "objectTest.cpp", 836, ret);
	ret = sceDisplayWaitVblankStart();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceDisplayWaitVblankStart(), ret=0x%08x\n", "objectTest.cpp", 840, ret);
}

static int createShaderPatcher(void)
{
	SceGxmShaderPatcherParams params;
	SceUInt32 vOff = 0, fOff = 0;
	int ret;

	void *bufMem = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x10000, 4,
	                             SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &s_patcherBufUid);
	void *vMem = vertexUsseAlloc(0x10000, &s_patcherVUsseUid, &vOff);
	void *fMem = fragmentUsseAlloc(0x10000, &s_patcherFUsseUid, &fOff);

	memset(&params, 0, sizeof(params));
	params.hostAllocCallback = patcherHostAlloc;
	params.hostFreeCallback = patcherHostFree;
	params.bufferMem = bufMem;
	params.bufferMemSize = 0x10000;
	params.vertexUsseMem = vMem;
	params.vertexUsseMemSize = 0x10000;
	params.vertexUsseOffset = vOff;
	params.fragmentUsseMem = fMem;
	params.fragmentUsseMemSize = 0x10000;
	params.fragmentUsseOffset = fOff;

	ret = sceGxmShaderPatcherCreate(&params, &s_shaderPatcher);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreate(), ret=0x%08x\n", "objectTest.cpp", 187, ret);
	return ret;
}

static int allocateDepthBuffer(void)
{
	void *depthData = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 2088960, 16,
	                                SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &s_depthUid);
	int ret = sceGxmDepthStencilSurfaceInit(&s_depthSurface,
	                                        SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
	                                        SCE_GXM_DEPTH_STENCIL_SURFACE_TILED,
	                                        960, depthData, NULL);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceGxmDepthStencilSurfaceInit(), ret=0x%08x\n", "objectTest.cpp", 228, ret);
	return ret;
}

static int createDisplaySyncObject(void)
{
	int ret = -1;
	for (SceUInt32 i = 0; i < 3; i++) {
		s_displayBufData[i] = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 3145728, 4,
		                                    SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE,
		                                    &s_displayUid[i]);
		if (s_displayBufData[i] != NULL) {
			for (SceUInt32 y = 0; y < 544; y++) {
				SceUInt32 *row = (SceUInt32 *)((SceUInt8 *)s_displayBufData[i] + y * 4096);
				for (SceUInt32 x = 0; x < 960; x++)
					row[x] = 0xFFFF00FFu;
			}
		}
		ret = sceGxmColorSurfaceInit(&s_displaySurface[i],
		                             SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
		                             SCE_GXM_COLOR_SURFACE_LINEAR,
		                             SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		                             SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
		                             960, 544, 1024, s_displayBufData[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmColorSurfaceInit(), ret=0x%08x\n", "objectTest.cpp", 270, ret);
			return ret;
		}
		ret = sceGxmSyncObjectCreate(&s_displaySync[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmSyncObjectCreate(), ret=0x%08x\n", "objectTest.cpp", 275, ret);
			return ret;
		}
	}
	return ret;
}

static int createRenderTarget(void)
{
	SceUInt32 driverMemSize = 0;
	int ret;

	memset(&s_rtParams, 0, sizeof(s_rtParams));
	s_rtParams.width = 960;
	s_rtParams.height = 544;
	s_rtParams.scenesPerFrame = 1;
	s_rtParams.driverMemBlock = -1;

	ret = sceGxmGetRenderTargetMemSize(&s_rtParams, &driverMemSize);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmGetRenderTargetMemSize(), ret=0x%08x\n", "objectTest.cpp", 304, ret);
		return ret;
	}
	s_rtParams.driverMemBlock = sceKernelAllocMemBlock("OBJECTMOVEMENT_TEST_RT",
	                                                   SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
	                                                   driverMemSize, NULL);
	if (s_rtParams.driverMemBlock < 0) {
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "objectTest.cpp", 314, ret);
		return s_rtParams.driverMemBlock;
	}
	s_renderTarget = NULL;
	ret = sceGxmCreateRenderTarget(&s_rtParams, &s_renderTarget);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceGxmCreateRenderTarget(), ret=0x%08x\n", "objectTest.cpp", 321, ret);
	return ret;
}

static int createGxmContext(void)
{
	SceUInt32 fOff = 0;
	void *vdm = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x20000, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_vdmRingUid);
	void *vtx = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x200000, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_vertexRingUid);
	void *frg = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x80000, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_fragmentRingUid);
	void *fus = fragmentUsseAlloc(0x4000, &s_fragmentUsseUid, &fOff);

	memset(&s_contextParams, 0, sizeof(s_contextParams));
	s_contextParams.hostMem = malloc(0x800);
	s_contextParams.hostMemSize = 0x800;
	s_contextParams.vdmRingBufferMem = vdm;
	s_contextParams.vdmRingBufferMemSize = 0x20000;
	s_contextParams.vertexRingBufferMem = vtx;
	s_contextParams.vertexRingBufferMemSize = 0x200000;
	s_contextParams.fragmentRingBufferMem = frg;
	s_contextParams.fragmentRingBufferMemSize = 0x80000;
	s_contextParams.fragmentUsseRingBufferMem = fus;
	s_contextParams.fragmentUsseRingBufferMemSize = 0x4000;
	s_contextParams.fragmentUsseRingBufferOffset = fOff;

	int ret = sceGxmCreateContext(&s_contextParams, &s_context);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceGxmCreateContext(), ret=0x%08x\n", "objectTest.cpp", 372, ret);
	return ret;
}

static int _initGxm(void)
{
	SceGxmInitializeParams initParams;
	int ret;

	memset(&initParams, 0, sizeof(initParams));
	initParams.displayQueueMaxPendingCount = 2;
	initParams.displayQueueCallback = displayCallback;
	initParams.displayQueueCallbackDataSize = sizeof(void *);
	initParams.parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;

	ret = sceGxmInitialize(&initParams);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmInitialize(), ret=0x%08x\n", "objectTest.cpp", 430, ret);
		return ret;
	}
	ret = createGxmContext();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: createGxmContext(), ret=0x%08x\n", "objectTest.cpp", 436, ret);
		return ret;
	}
	ret = createRenderTarget();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: createRenderTarget(), ret=0x%08x\n", "objectTest.cpp", 442, ret);
		return ret;
	}
	ret = createDisplaySyncObject();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: createDisplaySyncObject(), ret=0x%08x\n", "objectTest.cpp", 448, ret);
		return ret;
	}
	ret = allocateDepthBuffer();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: allocateDepthBuffer(), ret=0x%08x\n", "objectTest.cpp", 454, ret);
		return ret;
	}
	ret = createShaderPatcher();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: createShaderPatcher(), ret=0x%08x\n", "objectTest.cpp", 460, ret);
	return ret;
}

static int _createClearData(void)
{
	SceGxmVertexAttribute attr;
	SceGxmVertexStream stream;
	const SceGxmProgram *prog;
	const SceGxmProgramParameter *param;
	int ret;

	ret = sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_clear_2d_v_gxp_start, &s_clearVertId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherRegisterProgram(), ret=0x%08x\n", "objectTest.cpp", 604, ret);
		return ret;
	}
	ret = sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_clear_black_f_gxp_start, &s_clearFragId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherRegisterProgram(), ret=0x%08x\n", "objectTest.cpp", 611, ret);
		return ret;
	}
	prog = sceGxmShaderPatcherGetProgramFromId(s_clearVertId);
	param = sceGxmProgramFindParameterByName(prog, "aPosition");
	attr.streamIndex = 0;
	attr.offset = 0;
	attr.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attr.componentCount = 2;
	attr.regIndex = (SceUInt16)sceGxmProgramParameterGetResourceIndex(param);
	stream.stride = sizeof(ClearVertex);
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	ret = sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_clearVertId, &attr, 1, &stream, 1, &s_clearVertProg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateVertexProgram(), ret=0x%08x\n", "objectTest.cpp", 635, ret);
		return ret;
	}
	ret = sceGxmShaderPatcherCreateFragmentProgram(s_shaderPatcher, s_clearFragId,
	                                               SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
	                                               SCE_GXM_MULTISAMPLE_NONE, NULL, prog, &s_clearFragProg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCrateFragmentProgram(), ret=0x%08x\n", "objectTest.cpp", 646, ret);
		return ret;
	}

	s_clearVerts = (ClearVertex *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 24, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_clearVertUid);
	s_clearIndices = (SceUInt16 *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 6, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_clearIdxUid);
	s_clearVerts[0].x = -35.0f; s_clearVerts[0].y = -35.0f;
	s_clearVerts[1].x =  35.0f; s_clearVerts[1].y = -35.0f;
	s_clearVerts[2].x = -35.0f; s_clearVerts[2].y =  35.0f;
	s_clearIndices[0] = 0;
	s_clearIndices[1] = 1;
	s_clearIndices[2] = 2;
	return ret;
}

static int _createMotionVertexData(void)
{
	SceGxmVertexAttribute attrs[2];
	SceGxmVertexStream stream;
	const SceGxmProgram *prog;
	const SceGxmProgramParameter *posParam, *colParam;
	int ret;

	mat4Identity(&s_projMatrix);
	ret = sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_basic_wvp_v_gxp_start, &s_basicVertId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherRegisterProgram(), ret=0x%08x\n", "objectTest.cpp", 687, ret);
		return ret;
	}
	ret = sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_basic_f_gxp_start, &s_basicFragId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherRegisterProgram(), ret=0x%08x\n", "objectTest.cpp", 694, ret);
		return ret;
	}
	prog = sceGxmShaderPatcherGetProgramFromId(s_basicVertId);
	posParam = sceGxmProgramFindParameterByName(prog, "aPosition");
	colParam = sceGxmProgramFindParameterByName(prog, "aColor");
	attrs[0].streamIndex = 0;
	attrs[0].offset = 0;
	attrs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 3;
	attrs[0].regIndex = (SceUInt16)sceGxmProgramParameterGetResourceIndex(posParam);
	attrs[1].streamIndex = 0;
	attrs[1].offset = 12;
	attrs[1].format = SCE_GXM_ATTRIBUTE_FORMAT_U8N;
	attrs[1].componentCount = 4;
	attrs[1].regIndex = (SceUInt16)sceGxmProgramParameterGetResourceIndex(colParam);
	stream.stride = sizeof(BasicVertex);
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	ret = sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_basicVertId, attrs, 2, &stream, 1, &s_basicVertProg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateVertexProgram(), ret=0x%08x\n", "objectTest.cpp", 725, ret);
		return ret;
	}
	ret = sceGxmShaderPatcherCreateFragmentProgram(s_shaderPatcher, s_basicFragId,
	                                               SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
	                                               SCE_GXM_MULTISAMPLE_NONE, NULL, prog, &s_basicFragProg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateFragmentProgram(), ret=0x%08x\n", "objectTest.cpp", 737, ret);
		return ret;
	}

	s_wvpParam = sceGxmProgramFindParameterByName(prog, "wvp");
	s_objVerts = (BasicVertex *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 192, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_objVertUid);
	s_objIndices = (SceUInt16 *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 24, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_objIdxUid);

	/* 4-face tetrahedron vertices (exact Sony coordinates: +/-0.5f) */
	static const float kVerts[12][3] = {
		{ -0.5f,  0.5f, 0.0f }, {  0.5f,  0.5f, 0.0f }, {  0.0f, -0.5f, 0.0f },
		{ -0.5f,  0.5f, 0.0f }, {  0.0f,  0.5f, 0.5f }, {  0.0f, -0.5f, 0.0f },
		{  0.5f,  0.5f, 0.0f }, {  0.0f, -0.5f, 0.0f }, {  0.0f,  0.5f, 0.5f },
		{ -0.5f,  0.5f, 0.0f }, {  0.5f,  0.5f, 0.0f }, {  0.0f,  0.5f, 0.5f },
	};
	for (int i = 0; i < 12; i++) {
		s_objVerts[i].x = kVerts[i][0];
		s_objVerts[i].y = kVerts[i][1];
		s_objVerts[i].z = kVerts[i][2];
		s_objIndices[i] = (SceUInt16)i;
		if (i <= 2)       s_objVerts[i].color = 0xFFFF0000u;
		else if (i <= 5)  s_objVerts[i].color = 0xFF0000FFu;
		else if (i <= 8)  s_objVerts[i].color = 0xFF00FF00u;
		else              s_objVerts[i].color = 0xFFFFFF00u;
	}
	s_objVerts[1].color = 0xFF0000FFu;
	return ret;
}

static int initGraphics(void)
{
	int ret = _initGxm();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _initGxm(), ret=0x%08x\n", "objectTest.cpp", 390, ret);
		return ret;
	}
	ret = _createClearData();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _createClearData(), ret=0x%08x\n", "objectTest.cpp", 396, ret);
		return ret;
	}
	ret = _createMotionVertexData();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: _createMotionVertexDada(), ret=0x%08x\n", "objectTest.cpp", 402, ret);
	return ret;
}

static int renderGraphics(void)
{
	void *uniformBuf = NULL;
	Mat4 viewProj, rotMat, wvp;
	int ret;

	ret = sceGxmBeginScene(s_context, 0, s_renderTarget, NULL, NULL,
	                       s_displaySync[s_backBufIdx],
	                       &s_displaySurface[s_backBufIdx],
	                       &s_depthSurface);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmBeginScene(), ret=0x%08x\n", "objectTest.cpp", 489, ret);
		return ret;
	}

	sceGxmSetVertexProgram(s_context, s_clearVertProg);
	sceGxmSetFragmentProgram(s_context, s_clearFragProg);
	sceGxmSetVertexStream(s_context, 0, s_clearVerts);
	sceGxmSetFrontPolygonMode(s_context, SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
	sceGxmDraw(s_context, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, s_clearIndices, 3);

	sceGxmSetVertexProgram(s_context, s_basicVertProg);
	sceGxmSetFragmentProgram(s_context, s_basicFragProg);

	mat4Identity(&viewProj);
	const float *rm = &s_motionState.rotationMatrix.x.x;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
			rotMat.m[i][j] = rm[i * 4 + j];
	mat4Mul(&wvp, &viewProj, &rotMat);
	wvp.m[0][0] *= (544.0f / 960.0f);

	sceGxmReserveVertexDefaultUniformBuffer(s_context, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf, s_wvpParam, 0, 16, &wvp.m[0][0]);
	sceGxmSetVertexStream(s_context, 0, s_objVerts);
	sceGxmDraw(s_context, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, s_objIndices, 12);

	ret = sceGxmEndScene(s_context, NULL, NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmEndScene(), ret=0x%08x\n", "objectTest.cpp", 524, ret);
		return ret;
	}

	void *cbData = s_displayBufData[s_backBufIdx];
	ret = sceGxmDisplayQueueAddEntry(s_displaySync[s_frontBufIdx], s_displaySync[s_backBufIdx], &cbData);
	s_frontBufIdx = s_backBufIdx;
	s_backBufIdx = (s_backBufIdx + 1u) % 3u;
	return ret;
}

static int termGraphics(void)
{
	SceUID rtMem = -1;

	sceGxmFinish(s_context);
	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_basicFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_basicVertProg);
	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_clearFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_clearVertProg);

	graphicsFree(s_clearVertUid);
	graphicsFree(s_clearIdxUid);
	graphicsFree(s_objVertUid);
	graphicsFree(s_objIdxUid);
	sceGxmDisplayQueueFinish();
	graphicsFree(s_depthUid);
	for (int i = 0; i < 3; i++) {
		if (s_displayBufData[i] != NULL)
			memset(s_displayBufData[i], 0, 0x220000u);
		graphicsFree(s_displayUid[i]);
		sceGxmSyncObjectDestroy(s_displaySync[i]);
	}

	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_basicFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_basicVertId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_clearFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_clearVertId);
	sceGxmShaderPatcherDestroy(s_shaderPatcher);
	fragmentUsseFree(s_patcherFUsseUid);
	vertexUsseFree(s_patcherVUsseUid);
	graphicsFree(s_patcherBufUid);

	sceGxmRenderTargetGetDriverMemBlock(s_renderTarget, &rtMem);
	sceGxmDestroyRenderTarget(s_renderTarget);
	if (rtMem >= 0)
		sceKernelFreeMemBlock(rtMem);
	sceGxmDestroyContext(s_context);
	fragmentUsseFree(s_fragmentUsseUid);
	graphicsFree(s_fragmentRingUid);
	graphicsFree(s_vertexRingUid);
	graphicsFree(s_vdmRingUid);
	sceGxmTerminate();
	return 0;
}

static int gfxMotionCompassInit(void)
{
	int opt = 1;
	int ret = sceDbgFontInit(&opt);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceDbgFontInit(), ret=0x%08x\n", "objectTest.cpp", 951, ret);
		return ret;
	}
	ret = sceMotionMagnetometerOn();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionMagnetometerOn(), ret=0x%08x\n", "objectTest.cpp", 956, ret);
		return ret;
	}
	ret = sceMotionStartSampling();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionStartSampling(), ret=0x%08x\n", "objectTest.cpp", 961, ret);
		return ret;
	}
	ret = initGraphics();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: initGraphics(), ret=0x%08x\n", "objectTest.cpp", 966, ret);
	return ret;
}

static int gfxMotionCompassUpdate(void)
{
	int ret = sceMotionGetState(&s_motionState);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionGetState(), ret=0x%08x\n", "objectTest.cpp", 985, ret);
		return ret;
	}
	ret = renderGraphics();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: renderGraphics(), ret=0x%08x\n", "objectTest.cpp", 991, ret);
	return ret;
}

static int gfxMotionCompassTerm(void)
{
	int r1 = termGraphics();
	int r2 = sceMotionStopSampling();
	int r3 = sceDbgFontTerm();
	if (r1 < 0) return r1;
	if (r2 < 0) return r2;
	return r3;
}

} /* anonymous namespace */

extern "C" int pdTestObjectMovementRun(void)
{
	SceCtrlData pad;
	SceUInt32 prevBtn = 0;
	int ret;

	pdTestWaitKeyRelease();
	ret = pdTestStopSetFramebufThread();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdTestStopSetFramebufThread(), ret=0x%08x\n", "objectTest.cpp", 1029, ret);
		return ret;
	}
	ret = gfxMotionCompassInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: gfxMotionCompassInit(), ret=0x%08x\n", "objectTest.cpp", 1035, ret);
		return ret;
	}

	for (;;) {
		ret = gfxMotionCompassUpdate();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: gfxMotionCompassUpdate(), ret=0x%08x\n", "objectTest.cpp", 1042, ret);
			break;
		}
		ret = pdLibCtrlDevReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdCtrlDevGetBufer(), ret=0x%08x\n", "objectTest.cpp", 1048, ret);
			break;
		}
		SceUInt32 edge = pad.buttons & ~prevBtn;
		pdDbgPrint("%s:%d: debug: button = 0x%08x , padData.buttons = 0x%08x , prev_button = 0x%08x\n ",
		           "objectTest.cpp", 1053, edge, pad.buttons, prevBtn);
		if ((edge & SCE_CTRL_TRIANGLE) != 0) {
			if (sceMotionGetTiltCorrection() != 0) {
				sceMotionReset();
				sceMotionSetTiltCorrection(0);
			} else {
				sceMotionSetTiltCorrection(1);
			}
		}
		if ((edge & SCE_CTRL_CROSS) != 0)
			sceMotionSetDeadband(sceMotionGetDeadband() ? 0 : 1);
		if ((edge & SCE_CTRL_SQUARE) != 0)
			sceMotionReset();
		if ((edge & SCE_CTRL_RTRIGGER) != 0)
			sceMotionSetGyroBiasCorrection(sceMotionGetGyroBiasCorrection() ? 0 : 1);
		if ((edge & SCE_CTRL_CIRCLE) != 0)
			break;
		prevBtn = pad.buttons;
	}

	int tret = gfxMotionCompassTerm();
	if (ret >= 0) {
		ret = tret;
		if (ret < 0)
			pdDbgPrint("%s:%d: error: gfxMotionCompassTerm(), ret=0x%08x\n", "objectTest.cpp", 1093, ret);
	}
	pdTestClearMainFb();
	pdTestStartSetFramebufThread();
	pdTestWaitKeyRelease();
	pdTestDisplayResultWait("ObjectMovement", ret);
	return ret;
}
