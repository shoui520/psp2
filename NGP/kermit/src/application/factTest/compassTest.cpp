/*
 * NGP/kermit/src/application/factTest/compassTest.cpp
 *
 * Interactive 3D Magnetometer Compass visualizer (GXM + SceMotion + DbgFont)
 * with quaternion SLERP interpolation toggle for SDK 4.00 factTest.
 */

#include "factTest.h"

namespace {

struct CompassVertex {
	float     x, y, z;
	SceUInt32 color;
};

struct ClearVertex {
	float x, y;
};

struct Mat4 {
	float m[4][4];
};

static void                 *s_hostMem = NULL;
static SceGxmContext        *s_context = NULL;
static SceGxmShaderPatcher  *s_shaderPatcher = NULL;
static SceGxmRenderTarget   *s_renderTarget = NULL;
static void                 *s_displayBufData[3] = { NULL, NULL, NULL };
static SceGxmSyncObject     *s_displaySync[3] = { NULL, NULL, NULL };
static SceGxmColorSurface    s_displaySurface[3];
static SceUInt32             s_frontBufIdx = 0;
static SceUInt32             s_backBufIdx = 0;
static SceGxmDepthStencilSurface s_depthSurface;
static void                 *s_depthBufData = NULL;

static SceGxmShaderPatcherId  s_clearVertId = NULL;
static SceGxmShaderPatcherId  s_clearFragId = NULL;
static SceGxmVertexProgram   *s_clearVertProg = NULL;
static SceGxmFragmentProgram *s_clearFragProg = NULL;
static ClearVertex           *s_clearVerts = NULL;
static SceUInt16             *s_clearIndices = NULL;

static CompassVertex         *s_arrowVerts = NULL;
static SceUInt16             *s_arrowIndices = NULL;
static SceGxmShaderPatcherId  s_arrowVertId = NULL;
static SceGxmShaderPatcherId  s_arrowFragId = NULL;
static SceGxmVertexProgram   *s_arrowVertProg = NULL;
static SceGxmFragmentProgram *s_arrowFragProg = NULL;
static const SceGxmProgramParameter *s_wvpParam = NULL;

static SceMotionState         s_motionState;
static SceFQuaternion         s_interpQuat = { 0.0f, 0.0f, 0.0f, 1.0f };
static float                  s_angleXY = 0.0f;
static float                  s_angleYZ = 0.0f;
static float                  s_angleZX = 0.0f;
static SceInt32               s_interpEnabled = 1;

static SceUID s_vdmRingUid = -1;
static SceUID s_vertexRingUid = -1;
static SceUID s_fragmentRingUid = -1;
static SceUID s_fragmentUsseUid = -1;
static SceUID s_arrowIdxUid = -1;
static SceUID s_arrowVertUid = -1;
static SceUID s_patcherBufUid = -1;
static SceUID s_patcherUsseUid = -1;
static SceUID s_displayUid[3] = { -1, -1, -1 };
static SceUID s_depthUid = -1;
static SceUID s_clearVertUid = -1;
static SceUID s_clearIdxUid = -1;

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
		pdDbgPrint("%s:%d: error: InvalidParameter(uid<0), ret=0x%08x\n", "compassTest.cpp", 1230, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "compassTest.cpp", 1236, ret);
		return ret;
	}
	ret = sceGxmUnmapMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapMemory(), ret=0x%08x\n", "compassTest.cpp", 1242, ret);
		return ret;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "compassTest.cpp", 1248, ret);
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
				pdDbgPrint("%s:%d: error: sceGxmMapFragmentUsseMemory(), ret=0x%08x\n", "compassTest.cpp", 1204, ret);
		} else {
			pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "compassTest.cpp", 1198, ret);
		}
	} else {
		ret = *outUid;
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "compassTest.cpp", 1192, ret);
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
		pdDbgPrint("%s:%d: error: InvalidParameter(uid<0), ret=0x%08x\n", "compassTest.cpp", 1034, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "compassTest.cpp", 1040, ret);
		return ret;
	}
	ret = sceGxmUnmapFragmentUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapFragmentUsseMemory(), ret=0x%08x\n", "compassTest.cpp", 1046, ret);
		return ret;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "compassTest.cpp", 1052, ret);
	return ret;
}

static void *sharedUsseAlloc(SceSize size, SceUID *outUid, SceUInt32 *outVOff, SceUInt32 *outFOff)
{
	void *base = NULL;
	int ret = -1;

	size = (size + 4095u) & ~4095u;
	*outUid = sceKernelAllocMemBlock("libmotion_compass_main_thr", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, size, NULL);
	if (*outUid >= 0) {
		ret = sceKernelGetMemBlockBase(*outUid, &base);
		if (ret >= 0) {
			ret = sceGxmMapVertexUsseMemory(base, size, outVOff);
			if (ret >= 0) {
				ret = sceGxmMapFragmentUsseMemory(base, size, outFOff);
				if (ret < 0)
					pdDbgPrint("%s:%d: error: sceGxmMapFragmentUsseMemory(), ret=0x%08x\n", "compassTest.cpp", 347, ret);
			} else {
				pdDbgPrint("%s:%d: error: sceGxmMapVertexUsseMemory(), ret=0x%08x\n", "compassTest.cpp", 342, ret);
			}
		} else {
			pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "compassTest.cpp", 337, ret);
		}
	} else {
		ret = *outUid;
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "compassTest.cpp", 332, ret);
	}
	if (ret < 0) {
		if (*outUid >= 0)
			sceKernelFreeMemBlock(*outUid);
		return NULL;
	}
	return base;
}

static int sharedUsseFree(SceUID uid)
{
	void *base = NULL;
	int ret;

	if (uid < 0) {
		pdDbgPrint("%s:%d: error: InvalidParameter(uid<0), ret=0x%08x\n", "compassTest.cpp", 371, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "compassTest.cpp", 377, ret);
		return ret;
	}
	ret = sceGxmUnmapFragmentUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapFragmentUsseMemory(), ret=0x%08x\n", "compassTest.cpp", 383, ret);
		return ret;
	}
	ret = sceGxmUnmapVertexUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapVertexUsseMemory(), ret=0x%08x\n", "compassTest.cpp", 388, ret);
		return ret;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "compassTest.cpp", 393, ret);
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

static SceUInt32 getAttrRegIndex(SceGxmShaderPatcherId progId, const char *name)
{
	const SceGxmProgram *prog = sceGxmShaderPatcherGetProgramFromId(progId);
	if (prog == NULL)
		return (SceUInt32)-1;
	const SceGxmProgramParameter *param = sceGxmProgramFindParameterByName(prog, name);
	if (param == NULL)
		return (SceUInt32)-1;
	if (sceGxmProgramParameterGetCategory(param) != SCE_GXM_PARAMETER_CATEGORY_ATTRIBUTE)
		return (SceUInt32)-1;
	return sceGxmProgramParameterGetResourceIndex(param);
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
	char buf[64];

	memset(&dbgFb, 0, sizeof(dbgFb));
	memset(buf, 0, sizeof(buf));
	snprintf(buf, sizeof(buf), "Angle > xy:%-9.3f yz:%-9.3f zx:%-9.3f", s_angleXY, s_angleYZ, s_angleZX);
	sceDbgFontPrint(20, 20, 0xFF00FF00u, buf);
	snprintf(buf, sizeof(buf), s_interpEnabled ? "Interpolation: On" : "Interpolation: Off");
	sceDbgFontPrint(20, 40, 0xFF00FF00u, buf);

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
		pdDbgPrint("%s:%d: error: sceDisplaySetFrameBuf(), ret=0x%08x\n", "compassTest.cpp", 175, ret);
	ret = sceDisplayWaitVblankStart();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceDisplayWaitVblankStart(), ret=0x%08x\n", "compassTest.cpp", 179, ret);
}

static int createMotionVertexData(void)
{
	SceGxmVertexAttribute attrs[2];
	SceGxmVertexStream stream;
	const SceGxmProgram *prog;
	const SceGxmProgramParameter *posParam, *colParam;
	int ret;

	memset(attrs, 0, sizeof(attrs));
	memset(&stream, 0, sizeof(stream));

	ret = sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_basic_wvp_v_gxp_start, &s_arrowVertId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherRegisterProgram(), ret=0x%08x\n", "compassTest.cpp", 200, ret);
		return ret;
	}
	ret = sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_basic_f_gxp_start, &s_arrowFragId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherRegisterProgram(), ret=0x%08x\n", "compassTest.cpp", 205, ret);
		return ret;
	}
	prog = sceGxmShaderPatcherGetProgramFromId(s_arrowVertId);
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
	stream.stride = sizeof(CompassVertex);
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	ret = sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_arrowVertId, attrs, 2, &stream, 1, &s_arrowVertProg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateVertexProgram(), ret=0x%08x\n", "compassTest.cpp", 235, ret);
		return ret;
	}
	ret = sceGxmShaderPatcherCreateFragmentProgram(s_shaderPatcher, s_arrowFragId,
	                                               SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
	                                               SCE_GXM_MULTISAMPLE_NONE, NULL, prog, &s_arrowFragProg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateFragmentProgram(), ret=0x%08x\n", "compassTest.cpp", 248, ret);
		return ret;
	}

	s_wvpParam = sceGxmProgramFindParameterByName(prog, "wvp");
	s_arrowVerts = (CompassVertex *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 48, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_arrowVertUid);
	s_arrowIndices = (SceUInt16 *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 6, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_arrowIdxUid);
	s_arrowIndices[0] = 0;
	s_arrowIndices[1] = 1;
	s_arrowIndices[2] = 2;
	s_arrowVerts[0].x = 0.0f; s_arrowVerts[0].y =  5.0f; s_arrowVerts[0].z = 0.0f; s_arrowVerts[0].color = 0xFFFF0000u;
	s_arrowVerts[1].x = 5.0f; s_arrowVerts[1].y =  0.0f; s_arrowVerts[1].z = 0.0f; s_arrowVerts[1].color = 0xFF0000FFu;
	s_arrowVerts[2].x = 0.0f; s_arrowVerts[2].y = -5.0f; s_arrowVerts[2].z = 0.0f; s_arrowVerts[2].color = 0xFF00FF00u;
	return ret;
}

static float calcPlanarAngle(float a, float b)
{
	float len = sqrtf(a * a + b * b);
	if (len <= 1e-6f)
		return 0.0f;
	float c = b / len;
	if (c > 1.0f) c = 1.0f;
	if (c < -1.0f) c = -1.0f;
	float deg = acosf(c) * 180.0f / 3.14f;
	if (a > 0.0f)
		deg = 360.0f - deg;
	return deg;
}

static int renderGraphics(const SceMotionState *state)
{
	void *uniformBuf = NULL;
	Mat4 wvp;
	int ret;

	/* Compute XY, YZ, ZX compass heading angles from nedMatrix */
	s_angleXY = calcPlanarAngle(state->nedMatrix.x.x, state->nedMatrix.x.y);
	s_angleYZ = calcPlanarAngle(state->nedMatrix.y.y, state->nedMatrix.y.z);
	s_angleZX = calcPlanarAngle(state->nedMatrix.z.z, state->nedMatrix.z.x);

	ret = sceGxmBeginScene(s_context, 0, s_renderTarget, NULL, NULL,
	                       s_displaySync[s_backBufIdx],
	                       &s_displaySurface[s_backBufIdx],
	                       &s_depthSurface);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmBeginScene(), ret=0x%08x\n", "compassTest.cpp", 529, ret);
		return ret;
	}

	sceGxmSetVertexProgram(s_context, s_clearVertProg);
	sceGxmSetFragmentProgram(s_context, s_clearFragProg);
	sceGxmSetVertexStream(s_context, 0, s_clearVerts);
	sceGxmDraw(s_context, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, s_clearIndices, 3);

	sceGxmSetVertexProgram(s_context, s_arrowVertProg);
	sceGxmSetFragmentProgram(s_context, s_arrowFragProg);

	/* Update smoothed quaternion & build WVP */
	const SceFQuaternion *q = &state->deviceQuat;
	if (s_interpEnabled) {
		float t = 0.25f;
		s_interpQuat.x += (q->x - s_interpQuat.x) * t;
		s_interpQuat.y += (q->y - s_interpQuat.y) * t;
		s_interpQuat.z += (q->z - s_interpQuat.z) * t;
		s_interpQuat.w += (q->w - s_interpQuat.w) * t;
		float n = sqrtf(s_interpQuat.x * s_interpQuat.x + s_interpQuat.y * s_interpQuat.y +
		                s_interpQuat.z * s_interpQuat.z + s_interpQuat.w * s_interpQuat.w);
		if (n > 1e-6f) {
			s_interpQuat.x /= n;
			s_interpQuat.y /= n;
			s_interpQuat.z /= n;
			s_interpQuat.w /= n;
		}
	} else {
		s_interpQuat = *q;
	}

	const float *nm = &state->nedMatrix.x.x;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
			wvp.m[i][j] = nm[i * 4 + j];
	wvp.m[0][0] *= (544.0f / 960.0f) * 0.1f;
	wvp.m[1][1] *= 0.1f;

	sceGxmReserveVertexDefaultUniformBuffer(s_context, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf, s_wvpParam, 0, 16, &wvp.m[0][0]);
	sceGxmSetVertexStream(s_context, 0, s_arrowVerts);
	sceGxmDraw(s_context, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, s_arrowIndices, 3);

	ret = sceGxmEndScene(s_context, NULL, NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmEndScene(), ret=0x%08x\n", "compassTest.cpp", 589, ret);
		return ret;
	}
	void *cbData = s_displayBufData[s_backBufIdx];
	ret = sceGxmDisplayQueueAddEntry(s_displaySync[s_frontBufIdx], s_displaySync[s_backBufIdx], &cbData);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmDisplayQueueAddEntry(), ret=0x%08x\n", "compassTest.cpp", 596, ret);
		return ret;
	}
	s_frontBufIdx = s_backBufIdx;
	s_backBufIdx = (s_backBufIdx + 1u) % 3u;
	return ret;
}

static int initGraphics(void)
{
	SceGxmInitializeParams initParams;
	SceGxmContextParams ctxParams;
	SceGxmRenderTargetParams rtParams;
	SceGxmShaderPatcherParams spParams;
	SceGxmVertexAttribute attr;
	SceGxmVertexStream stream;
	SceUInt32 fRingOff = 0, vUsseOff = 0, fUsseOff = 0, rtMemSize = 0;
	int ret;

	memset(&ctxParams, 0, sizeof(ctxParams));
	memset(&rtParams, 0, sizeof(rtParams));
	memset(&spParams, 0, sizeof(spParams));
	memset(&attr, 0, sizeof(attr));
	memset(&stream, 0, sizeof(stream));

	initParams.flags = 0;
	initParams.displayQueueMaxPendingCount = 2;
	initParams.displayQueueCallback = displayCallback;
	initParams.displayQueueCallbackDataSize = sizeof(void *);
	initParams.parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
	ret = sceGxmInitialize(&initParams);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmInitialize(), ret=0x%08x\n", "compassTest.cpp", 651, ret);
		return ret;
	}

	s_hostMem = malloc(0x800);
	if (s_hostMem == NULL) {
		pdDbgPrint("%s:%d: error: ContextBuffer Malloc Failed! ret=0x%08x\n", "compassTest.cpp", 658, (int)0x8001000C);
		return (int)0x8001000C;
	}

	ctxParams.hostMem = s_hostMem;
	ctxParams.hostMemSize = 0x800;
	ctxParams.vdmRingBufferMem = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x20000, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_vdmRingUid);
	ctxParams.vdmRingBufferMemSize = 0x20000;
	ctxParams.vertexRingBufferMem = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x200000, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_vertexRingUid);
	ctxParams.vertexRingBufferMemSize = 0x200000;
	ctxParams.fragmentRingBufferMem = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x80000, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_fragmentRingUid);
	ctxParams.fragmentRingBufferMemSize = 0x80000;
	ctxParams.fragmentUsseRingBufferMem = fragmentUsseAlloc(0x4000, &s_fragmentUsseUid, &fRingOff);
	ctxParams.fragmentUsseRingBufferMemSize = 0x4000;
	ctxParams.fragmentUsseRingBufferOffset = fRingOff;

	ret = sceGxmCreateContext(&ctxParams, &s_context);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmCreateContext(), ret=0x%08x\n", "compassTest.cpp", 693, ret);
		return ret;
	}

	rtParams.width = 960;
	rtParams.height = 544;
	rtParams.scenesPerFrame = 1;
	rtParams.driverMemBlock = -1;
	ret = sceGxmGetRenderTargetMemSize(&rtParams, &rtMemSize);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmGetRenderTargetMemSize(), ret=0x%08x\n", "compassTest.cpp", 707, ret);
		return ret;
	}
	rtParams.driverMemBlock = sceKernelAllocMemBlock("libmotion_compass_main_thr_RT",
	                                                 SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, rtMemSize, NULL);
	ret = sceGxmCreateRenderTarget(&rtParams, &s_renderTarget);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmCreateRenderTarget(), ret=0x%08x\n", "compassTest.cpp", 720, ret);
		return ret;
	}

	for (int i = 0; i < 3; i++) {
		s_displayBufData[i] = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 3145728, 4,
		                                    SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &s_displayUid[i]);
		sceGxmColorSurfaceInit(&s_displaySurface[i],
		                       SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
		                       SCE_GXM_COLOR_SURFACE_LINEAR,
		                       SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		                       SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
		                       960, 544, 1024, s_displayBufData[i]);
		sceGxmSyncObjectCreate(&s_displaySync[i]);
	}
	s_frontBufIdx = 0;
	s_backBufIdx = 0;

	s_depthBufData = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 2088960, 16,
	                               SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &s_depthUid);
	sceGxmDepthStencilSurfaceInit(&s_depthSurface,
	                              SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
	                              SCE_GXM_DEPTH_STENCIL_SURFACE_TILED,
	                              960, s_depthBufData, NULL);

	void *spBuf = graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x10000, 4,
	                            SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &s_patcherBufUid);
	void *spUsse = sharedUsseAlloc(0x10000, &s_patcherUsseUid, &vUsseOff, &fUsseOff);
	spParams.hostAllocCallback = patcherHostAlloc;
	spParams.hostFreeCallback = patcherHostFree;
	spParams.bufferMem = spBuf;
	spParams.bufferMemSize = 0x10000;
	spParams.vertexUsseMem = spUsse;
	spParams.vertexUsseMemSize = 0x10000;
	spParams.vertexUsseOffset = vUsseOff;
	spParams.fragmentUsseMem = spUsse;
	spParams.fragmentUsseMemSize = 0x10000;
	spParams.fragmentUsseOffset = fUsseOff;
	sceGxmShaderPatcherCreate(&spParams, &s_shaderPatcher);

	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_clear_2d_v_gxp_start, &s_clearVertId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_clear_black_f_gxp_start, &s_clearFragId);
	attr.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attr.componentCount = 2;
	attr.regIndex = (SceUInt16)getAttrRegIndex(s_clearVertId, "aPosition");
	stream.stride = sizeof(ClearVertex);
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
	sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_clearVertId, &attr, 1, &stream, 1, &s_clearVertProg);
	sceGxmShaderPatcherCreateFragmentProgram(s_shaderPatcher, s_clearFragId,
	                                         SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
	                                         SCE_GXM_MULTISAMPLE_NONE, NULL,
	                                         sceGxmShaderPatcherGetProgramFromId(s_clearVertId), &s_clearFragProg);

	s_clearVerts = (ClearVertex *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 24, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_clearVertUid);
	s_clearIndices = (SceUInt16 *)graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 6, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_clearIdxUid);
	s_clearVerts[0].x = -1.0f; s_clearVerts[0].y = -1.0f;
	s_clearVerts[1].x =  3.0f; s_clearVerts[1].y = -1.0f;
	s_clearVerts[2].x = -1.0f; s_clearVerts[2].y =  3.0f;
	s_clearIndices[0] = 0;
	s_clearIndices[1] = 1;
	s_clearIndices[2] = 2;

	ret = createMotionVertexData();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: __createMotionVertexData(), ret=0x%08x\n", "compassTest.cpp", 836, ret);
	return ret;
}

static int termGraphics(void)
{
	SceUID rtMem = -1;

	sceGxmFinish(s_context);
	graphicsFree(s_clearIdxUid);
	graphicsFree(s_clearVertUid);
	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_clearFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_clearVertProg);
	graphicsFree(s_depthUid);
	sceGxmDisplayQueueFinish();
	for (int i = 0; i < 3; i++) {
		sceGxmSyncObjectDestroy(s_displaySync[i]);
		graphicsFree(s_displayUid[i]);
	}
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_clearFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_clearVertId);
	sceGxmShaderPatcherDestroy(s_shaderPatcher);
	sharedUsseFree(s_patcherUsseUid);
	graphicsFree(s_patcherBufUid);
	sceGxmRenderTargetGetDriverMemBlock(s_renderTarget, &rtMem);
	sceGxmDestroyRenderTarget(s_renderTarget);
	sceGxmDestroyContext(s_context);
	fragmentUsseFree(s_fragmentUsseUid);
	graphicsFree(s_fragmentRingUid);
	graphicsFree(s_vertexRingUid);
	graphicsFree(s_vdmRingUid);
	free(s_hostMem);
	s_hostMem = NULL;
	sceGxmTerminate();
	return 0;
}

static int setInterpolationMode(int mode)
{
	if (mode == 0) s_interpEnabled = 1;
	else if (mode == 1) s_interpEnabled = 0;
	else if (mode == 2) s_interpEnabled = !s_interpEnabled;
	return 0;
}

static int gfxMotionCompassInit(void)
{
	int opt = 1;
	int ret = sceDbgFontInit(&opt);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceDbgFontInit(), ret=0x%08x\n", "compassTest.cpp", 935, ret);
		return ret;
	}
	ret = sceMotionMagnetometerOn();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionMagnetometerOn(), ret=0x%08x\n", "compassTest.cpp", 940, ret);
		return ret;
	}
	ret = sceMotionStartSampling();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionStartSampling(), ret=0x%08x\n", "compassTest.cpp", 945, ret);
		return ret;
	}
	ret = initGraphics();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: initGraphics(), ret=0x%08x\n", "compassTest.cpp", 950, ret);
	return ret;
}

static int gfxMotionCompassUpdate(void)
{
	int ret = sceMotionGetState(&s_motionState);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionGetState(), ret=0x%08x\n", "compassTest.cpp", 968, ret);
		return ret;
	}
	ret = renderGraphics(&s_motionState);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: renderGraphics(), ret=0x%08x\n", "compassTest.cpp", 973, ret);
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

extern "C" int pdTestCompassRun(void)
{
	SceCtrlData pad;
	SceUInt32 prevBtn = 0;
	int ret;

	pdTestWaitKeyRelease();
	ret = pdTestStopSetFramebufThread();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdTestStopSetFramebufThread(), ret=0x%08x\n", "compassTest.cpp", 1076, ret);
		return ret;
	}
	ret = gfxMotionCompassInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: gfxMotionCompassInit(), ret=0x%08x\n", "compassTest.cpp", 1082, ret);
		return ret;
	}

	for (;;) {
		ret = gfxMotionCompassUpdate();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: gfxMotionCompassUpdate(), ret=0x%08x\n", "compassTest.cpp", 1089, ret);
			break;
		}
		ret = pdLibCtrlDevReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdCtrlDevGetBufer(), ret=0x%08x\n", "compassTest.cpp", 1095, ret);
			break;
		}
		SceUInt32 edge = pad.buttons & ~prevBtn;
		pdDbgPrint("%s:%d: debug: button = 0x%08x , padData.buttons = 0x%08x , prev_button = 0x%08x\n ",
		           "compassTest.cpp", 1100, edge, pad.buttons, prevBtn);
		if ((edge & SCE_CTRL_TRIANGLE) != 0)
			setInterpolationMode(2);
		if ((edge & SCE_CTRL_CIRCLE) != 0)
			break;
		prevBtn = pad.buttons;
	}

	int tret = gfxMotionCompassTerm();
	if (ret >= 0) {
		ret = tret;
		if (ret < 0)
			pdDbgPrint("%s:%d: error: gfxMotionCompassTerm(), ret=0x%08x\n", "compassTest.cpp", 1117, ret);
	}
	pdTestClearMainFb();
	pdTestStartSetFramebufThread();
	pdTestWaitKeyRelease();
	pdTestDisplayResultWait("Compass", ret);
	return ret;
}
