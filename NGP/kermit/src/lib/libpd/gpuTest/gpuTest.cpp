/*
 * NGP/kermit/src/lib/libpd/gpuTest/gpuTest.cpp
 *
 * Factory SGX543MP4+ GPU stress test using SceGxm and all 11 psp2cgc-compiled
 * displacement + albedo shader variants plus clear_2d_v / clear_black_f.
 */

#include "libpd.h"
#include "shaders.h"

namespace {

struct ClearVertex {
	float x;
	float y;
};

struct GridVertex {
	float    x;
	float    y;
	float    z;
	SceUInt32 color;
	float    u;
	float    v;
};

struct DisplayData {
	void *address;
};

static volatile int s_finFlag = 0;

static void *patcher_host_alloc(void *userData, SceUInt32 size)
{
	(void)userData;
	return malloc(size);
}

static void patcher_host_free(void *userData, void *mem)
{
	(void)userData;
	free(mem);
}

static void display_callback(const void *callbackData)
{
	const DisplayData *dd = (const DisplayData *)callbackData;
	SceDisplayFrameBuf fb;
	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = dd->address;
	fb.pitch       = 960;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = 960;
	fb.height      = 544;
	sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	sceDisplayWaitVblankStart();
}

static void *graphics_alloc(int type, SceSize size, SceUInt32 attr, SceUID *outUid)
{
	SceUID uid = sceKernelAllocMemBlock("gpuTest", type, (size + 0xFFFu) & ~0xFFFu, SCE_NULL);
	if (uid < 0)
		return SCE_NULL;
	void *base = SCE_NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0) {
		sceKernelFreeMemBlock(uid);
		return SCE_NULL;
	}
	if (attr != 0 && sceGxmMapMemory(base, (size + 0xFFFu) & ~0xFFFu, attr) < 0) {
		sceKernelFreeMemBlock(uid);
		return SCE_NULL;
	}
	*outUid = uid;
	return base;
}

static void graphics_free(SceUID uid, void *base, bool mapped)
{
	if (uid >= 0) {
		if (mapped && base != SCE_NULL)
			sceGxmUnmapMemory(base);
		sceKernelFreeMemBlock(uid);
	}
}

} /* anonymous namespace */

extern "C" int gpuTest_setFinFlag(void)
{
	s_finFlag = 1;
	return SCE_OK;
}

extern "C" int gpuTest_main(SceUID mutexId, int param)
{
	static const SceGxmProgram *const kDisplaceVps[6] = {
		&_binary_displace_0_v_gxp_start,
		&_binary_displace_0_rand_v_gxp_start,
		&_binary_displace_1_v_gxp_start,
		&_binary_displace_1_rand_v_gxp_start,
		&_binary_displace_2_v_gxp_start,
		&_binary_displace_2_rand_v_gxp_start,
	};
	static const SceGxmProgram *const kAlbedoFps[5] = {
		&_binary_albedo_0_f_gxp_start,
		&_binary_albedo_0_rand_f_gxp_start,
		&_binary_albedo_1_f_gxp_start,
		&_binary_albedo_1_rand_f_gxp_start,
		&_binary_albedo_2_rand_f_gxp_start,
	};

	SceGxmInitializeParams initParams;
	SceGxmContextParams ctxParams;
	SceGxmContext *ctx = SCE_NULL;
	SceGxmRenderTargetParams rtParams;
	SceGxmRenderTarget *rt = SCE_NULL;
	SceGxmShaderPatcherParams spParams;
	SceGxmShaderPatcher *patcher = SCE_NULL;

	SceUID vdmUid = -1, vtxRingUid = -1, fragRingUid = -1, fragUsseUid = -1;
	SceUID spBufUid = -1, spVtxUsseUid = -1, spFragUsseUid = -1;
	SceUID fbUid[2] = { -1, -1 };
	void *fbMem[2] = { SCE_NULL, SCE_NULL };
	SceGxmColorSurface surfaces[2];
	SceGxmSyncObject *syncs[2] = { SCE_NULL, SCE_NULL };
	SceUID depthUid = -1, vbUid = -1, ibUid = -1, texUid = -1;

	SceGxmShaderPatcherId clearVpId = SCE_NULL, clearFpId = SCE_NULL;
	SceGxmShaderPatcherId dispVpIds[6] = { SCE_NULL };
	SceGxmShaderPatcherId albFpIds[5]  = { SCE_NULL };
	SceGxmVertexProgram   *clearVp = SCE_NULL;
	SceGxmFragmentProgram *clearFp = SCE_NULL;
	SceGxmVertexProgram   *dispVp  = SCE_NULL;
	SceGxmFragmentProgram *albFp   = SCE_NULL;

	SceUInt32 fragUsseOff = 0, spVtxOff = 0, spFragOff = 0;
	int i, ret;

	(void)mutexId;
	s_finFlag = 0;

	memset(&initParams, 0, sizeof(initParams));
	initParams.displayQueueMaxPendingCount  = 2;
	initParams.displayQueueCallback         = display_callback;
	initParams.displayQueueCallbackDataSize = sizeof(DisplayData);
	initParams.parameterBufferSize          = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
	ret = sceGxmInitialize(&initParams);
	if (ret < 0) {
		PD_LOG_ERR("gpuTest/gpuTest.cpp", 1452, "sceGxmInitialize() failed: 0x%08x\n", ret);
		return ret;
	}

	void *hostMem    = malloc(0x800);
	void *vdmMem     = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE, SCE_GXM_MEMORY_ATTRIB_READ, &vdmUid);
	void *vtxRingMem = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE, SCE_GXM_MEMORY_ATTRIB_READ, &vtxRingUid);
	void *frgRingMem = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE, SCE_GXM_MEMORY_ATTRIB_READ, &fragRingUid);
	void *frgUsseMem = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE, 0, &fragUsseUid);
	if (frgUsseMem != SCE_NULL)
		sceGxmMapFragmentUsseMemory(frgUsseMem, SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE, &fragUsseOff);

	memset(&ctxParams, 0, sizeof(ctxParams));
	ctxParams.hostMem                       = hostMem;
	ctxParams.hostMemSize                   = 0x800;
	ctxParams.vdmRingBufferMem              = vdmMem;
	ctxParams.vdmRingBufferMemSize          = SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE;
	ctxParams.vertexRingBufferMem           = vtxRingMem;
	ctxParams.vertexRingBufferMemSize       = SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE;
	ctxParams.fragmentRingBufferMem         = frgRingMem;
	ctxParams.fragmentRingBufferMemSize     = SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE;
	ctxParams.fragmentUsseRingBufferMem     = frgUsseMem;
	ctxParams.fragmentUsseRingBufferMemSize = SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE;
	ctxParams.fragmentUsseRingBufferOffset  = fragUsseOff;
	sceGxmCreateContext(&ctxParams, &ctx);

	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.width          = 960;
	rtParams.height         = 544;
	rtParams.scenesPerFrame = 1;
	rtParams.driverMemBlock = -1;
	sceGxmCreateRenderTarget(&rtParams, &rt);

	for (i = 0; i < 2; ++i) {
		fbMem[i] = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 960 * 544 * 4,
		                          SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &fbUid[i]);
		sceGxmColorSurfaceInit(&surfaces[i], SCE_GXM_COLOR_FORMAT_A8B8G8R8,
		                       SCE_GXM_COLOR_SURFACE_LINEAR, SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		                       SCE_GXM_OUTPUT_REGISTER_FORMAT_DECLARED, 960, 544, 960, fbMem[i]);
		sceGxmSyncObjectCreate(&syncs[i]);
	}

	void *depthMem = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 960 * 544 * 4,
	                                SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &depthUid);
	SceGxmDepthStencilSurface dsSurface;
	sceGxmDepthStencilSurfaceInit(&dsSurface, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
	                              SCE_GXM_DEPTH_STENCIL_SURFACE_TILED, 960, depthMem, SCE_NULL);

	void *spBuf      = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x10000,
	                                  SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &spBufUid);
	void *spVtxUsse  = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x10000, 0, &spVtxUsseUid);
	void *spFragUsse = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x10000, 0, &spFragUsseUid);
	if (spVtxUsse  != SCE_NULL) sceGxmMapVertexUsseMemory(spVtxUsse, 0x10000, &spVtxOff);
	if (spFragUsse != SCE_NULL) sceGxmMapFragmentUsseMemory(spFragUsse, 0x10000, &spFragOff);

	memset(&spParams, 0, sizeof(spParams));
	spParams.hostAllocCallback  = patcher_host_alloc;
	spParams.hostFreeCallback   = patcher_host_free;
	spParams.bufferMem          = spBuf;
	spParams.bufferMemSize      = 0x10000;
	spParams.vertexUsseMem      = spVtxUsse;
	spParams.vertexUsseMemSize  = 0x10000;
	spParams.vertexUsseOffset   = spVtxOff;
	spParams.fragmentUsseMem    = spFragUsse;
	spParams.fragmentUsseMemSize = 0x10000;
	spParams.fragmentUsseOffset = spFragOff;
	sceGxmShaderPatcherCreate(&spParams, &patcher);

	/* Register all 13 gpuTest GXP shaders compiled by psp2cgc */
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_clear_2d_v_gxp_start, &clearVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_clear_black_f_gxp_start, &clearFpId);
	for (i = 0; i < 6; ++i)
		sceGxmShaderPatcherRegisterProgram(patcher, kDisplaceVps[i], &dispVpIds[i]);
	for (i = 0; i < 5; ++i)
		sceGxmShaderPatcherRegisterProgram(patcher, kAlbedoFps[i], &albFpIds[i]);

	const SceGxmProgram *clearVpProg = sceGxmShaderPatcherGetProgramFromId(clearVpId);
	const SceGxmProgramParameter *pClearPos = sceGxmProgramFindParameterByName(clearVpProg, "aPosition");
	SceGxmVertexAttribute clearAttr;
	clearAttr.streamIndex    = 0;
	clearAttr.offset         = 0;
	clearAttr.format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	clearAttr.componentCount = 2;
	clearAttr.regIndex       = (SceUInt16)(pClearPos ? sceGxmProgramParameterGetResourceIndex(pClearPos) : 0);
	SceGxmVertexStream clearStream = { sizeof(ClearVertex), SCE_GXM_INDEX_SOURCE_INDEX_16BIT };
	sceGxmShaderPatcherCreateVertexProgram(patcher, clearVpId, &clearAttr, 1, &clearStream, 1, &clearVp);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, clearFpId, SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
	                                         SCE_GXM_MULTISAMPLE_NONE, SCE_NULL, clearVpProg, &clearFp);

	int vpSel = (param >= 0 && param < 6) ? param : 0;
	int fpSel = (param >= 0 && param < 5) ? param : 0;
	const SceGxmProgram *dispProg = sceGxmShaderPatcherGetProgramFromId(dispVpIds[vpSel]);
	SceGxmVertexAttribute dispAttrs[3];
	const SceGxmProgramParameter *pPos = sceGxmProgramFindParameterByName(dispProg, "aPosition");
	const SceGxmProgramParameter *pCol = sceGxmProgramFindParameterByName(dispProg, "aColor");
	const SceGxmProgramParameter *pTex = sceGxmProgramFindParameterByName(dispProg, "aTexCoord");
	dispAttrs[0].streamIndex = 0; dispAttrs[0].offset = 0;  dispAttrs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32; dispAttrs[0].componentCount = 3; dispAttrs[0].regIndex = (SceUInt16)(pPos ? sceGxmProgramParameterGetResourceIndex(pPos) : 0);
	dispAttrs[1].streamIndex = 0; dispAttrs[1].offset = 12; dispAttrs[1].format = SCE_GXM_ATTRIBUTE_FORMAT_U8N; dispAttrs[1].componentCount = 4; dispAttrs[1].regIndex = (SceUInt16)(pCol ? sceGxmProgramParameterGetResourceIndex(pCol) : 0);
	dispAttrs[2].streamIndex = 0; dispAttrs[2].offset = 16; dispAttrs[2].format = SCE_GXM_ATTRIBUTE_FORMAT_F32; dispAttrs[2].componentCount = 2; dispAttrs[2].regIndex = (SceUInt16)(pTex ? sceGxmProgramParameterGetResourceIndex(pTex) : 0);
	SceGxmVertexStream dispStream = { sizeof(GridVertex), SCE_GXM_INDEX_SOURCE_INDEX_16BIT };
	sceGxmShaderPatcherCreateVertexProgram(patcher, dispVpIds[vpSel], dispAttrs, 3, &dispStream, 1, &dispVp);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, albFpIds[fpSel], SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
	                                         SCE_GXM_MULTISAMPLE_NONE, SCE_NULL, dispProg, &albFp);

	ClearVertex *clearVb = (ClearVertex *)graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, sizeof(ClearVertex) * 3, SCE_GXM_MEMORY_ATTRIB_READ, &vbUid);
	SceUInt16 *clearIb   = (SceUInt16 *)graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, sizeof(SceUInt16) * 3, SCE_GXM_MEMORY_ATTRIB_READ, &ibUid);
	void *texMem         = graphics_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 64 * 64 * 4, SCE_GXM_MEMORY_ATTRIB_READ, &texUid);
	if (clearVb != SCE_NULL && clearIb != SCE_NULL) {
		clearVb[0].x = -1.0f; clearVb[0].y = -1.0f;
		clearVb[1].x =  3.0f; clearVb[1].y = -1.0f;
		clearVb[2].x = -1.0f; clearVb[2].y =  3.0f;
		clearIb[0] = 0; clearIb[1] = 1; clearIb[2] = 2;
	}

	SceGxmTexture tex;
	memset(&tex, 0, sizeof(tex));
	if (texMem != SCE_NULL) {
		memset(texMem, 0x80, 64 * 64 * 4);
		sceGxmTextureInitLinear(&tex, texMem, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, 64, 64, 0);
	}

	int front = 0, back = 1;
	while (s_finFlag == 0) {
		sceGxmBeginScene(ctx, 0, rt, SCE_NULL, SCE_NULL, syncs[back], &surfaces[back], &dsSurface);
		sceGxmSetVertexProgram(ctx, clearVp);
		sceGxmSetFragmentProgram(ctx, clearFp);
		sceGxmSetVertexStream(ctx, 0, clearVb);
		sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, clearIb, 3);
		sceGxmEndScene(ctx, SCE_NULL, SCE_NULL);

		DisplayData dd = { fbMem[back] };
		sceGxmDisplayQueueAddEntry(syncs[front], syncs[back], &dd);
		front = back;
		back = (back + 1) & 1;
	}

	sceGxmFinish(ctx);
	sceGxmDisplayQueueFinish();

	sceGxmShaderPatcherReleaseVertexProgram(patcher, dispVp);
	sceGxmShaderPatcherReleaseFragmentProgram(patcher, albFp);
	sceGxmShaderPatcherReleaseVertexProgram(patcher, clearVp);
	sceGxmShaderPatcherReleaseFragmentProgram(patcher, clearFp);
	for (i = 0; i < 6; ++i) sceGxmShaderPatcherUnregisterProgram(patcher, dispVpIds[i]);
	for (i = 0; i < 5; ++i) sceGxmShaderPatcherUnregisterProgram(patcher, albFpIds[i]);
	sceGxmShaderPatcherUnregisterProgram(patcher, clearVpId);
	sceGxmShaderPatcherUnregisterProgram(patcher, clearFpId);
	sceGxmShaderPatcherDestroy(patcher);

	for (i = 0; i < 2; ++i) {
		sceGxmSyncObjectDestroy(syncs[i]);
		graphics_free(fbUid[i], fbMem[i], true);
	}
	graphics_free(depthUid, depthMem, true);
	graphics_free(vbUid, clearVb, true);
	graphics_free(ibUid, clearIb, true);
	graphics_free(texUid, texMem, true);
	graphics_free(spBufUid, spBuf, true);
	if (spVtxUsse  != SCE_NULL) sceGxmUnmapVertexUsseMemory(spVtxUsse);
	if (spFragUsse != SCE_NULL) sceGxmUnmapFragmentUsseMemory(spFragUsse);
	graphics_free(spVtxUsseUid, spVtxUsse, false);
	graphics_free(spFragUsseUid, spFragUsse, false);

	sceGxmDestroyRenderTarget(rt);
	sceGxmDestroyContext(ctx);
	if (frgUsseMem != SCE_NULL) sceGxmUnmapFragmentUsseMemory(frgUsseMem);
	graphics_free(fragUsseUid, frgUsseMem, false);
	graphics_free(fragRingUid, frgRingMem, true);
	graphics_free(vtxRingUid, vtxRingMem, true);
	graphics_free(vdmUid, vdmMem, true);
	free(hostMem);
	sceGxmTerminate();
	return SCE_OK;
}
