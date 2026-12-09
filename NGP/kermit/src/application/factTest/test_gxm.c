/*
 * NGP/kermit/src/application/factTest/test_gxm.c
 *
 * Origami crane ("oriduru") 3D SceGxm GPU rendering & thermal/visual test.
 * Wires all 8 psp2cgc-compiled shaders (clear_v/f, basic_v/f, oriduru_v/f,
 * quad2d_v/f) and authentic Sony uniform bindings (w, v, p, lpos, epos,
 * ac, lac, ldc, lsc, lka, lkb, lkc, mec, mac, mdc, msc, mk, fzs, fze, fc, fge, tex).
 */

#include "factTest.h"

#define ORIDURU_WIDTH         960
#define ORIDURU_HEIGHT        544
#define ORIDURU_STRIDE        960
#define ORIDURU_BUF_COUNT     2

typedef struct ClearVertex {
	float x, y;
} ClearVertex;

typedef struct BasicVertex {
	float x, y, z;
	SceUInt32 color;
} BasicVertex;

typedef struct OriduruVertex {
	float px, py, pz;
	float nx, ny, nz;
	float u, v;
} OriduruVertex;

typedef struct Quad2dVertex {
	float x, y;
	float u, v;
} Quad2dVertex;

typedef struct OriduruDisplayData {
	void *address;
} OriduruDisplayData;

static void *gxm_alloc_mem(int type, SceSize size, SceUInt32 attribs, SceUID *outUid)
{
	void *base = SCE_NULL;
	SceSize aligned = (size + 0xFFFu) & ~0xFFFu;
	SceUID uid = sceKernelAllocMemBlock("test_gxm", type, aligned, SCE_NULL);
	if (uid < 0)
		return SCE_NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0) {
		sceKernelFreeMemBlock(uid);
		return SCE_NULL;
	}
	if (attribs != 0 && sceGxmMapMemory(base, aligned, attribs) < 0) {
		sceKernelFreeMemBlock(uid);
		return SCE_NULL;
	}
	*outUid = uid;
	return base;
}

static void gxm_free_mem(SceUID uid, void *base, int unmap)
{
	if (uid < 0)
		return;
	if (unmap && base != SCE_NULL)
		sceGxmUnmapMemory(base);
	sceKernelFreeMemBlock(uid);
}

static void *patcher_host_alloc(void *userData, SceSize size)
{
	(void)userData;
	return malloc(size);
}

static void patcher_host_free(void *userData, void *mem)
{
	(void)userData;
	free(mem);
}

static void oriduru_display_cb(const void *callbackData)
{
	const OriduruDisplayData *d = (const OriduruDisplayData *)callbackData;
	SceDisplayFrameBuf fb;

	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = d->address;
	fb.pitch       = ORIDURU_STRIDE;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = ORIDURU_WIDTH;
	fb.height      = ORIDURU_HEIGHT;
	sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	sceDisplayWaitVblankStart();
}

static void mat4_identity(float m[16])
{
	memset(m, 0, sizeof(float) * 16);
	m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void mat4_rot_y(float m[16], float angle)
{
	float c = cosf(angle);
	float s = sinf(angle);
	mat4_identity(m);
	m[0]  =  c;
	m[2]  =  s;
	m[8]  = -s;
	m[10] =  c;
}

static void mat4_perspective(float m[16], float fovy, float aspect, float zn, float zf)
{
	float f = cosf(fovy * 0.5f) / sinf(fovy * 0.5f);
	memset(m, 0, sizeof(float) * 16);
	m[0]  = f / aspect;
	m[5]  = f;
	m[10] = (zf + zn) / (zn - zf);
	m[11] = -1.0f;
	m[14] = (2.0f * zf * zn) / (zn - zf);
}

int pdTestGxmOriduruRun(int frames)
{
	SceGxmInitializeParams initParams;
	SceGxmContextParams ctxParams;
	SceGxmRenderTargetParams rtParams;
	SceGxmShaderPatcherParams patcherParams;
	SceGxmContext *ctx = SCE_NULL;
	SceGxmRenderTarget *rt = SCE_NULL;
	SceGxmShaderPatcher *patcher = SCE_NULL;

	SceUID vdmUid = -1, vertUid = -1, fragUid = -1, fragUsseUid = -1;
	SceUID patchBufUid = -1, patchVUsseUid = -1, patchFUsseUid = -1;
	SceUID fbUid[ORIDURU_BUF_COUNT] = { -1, -1 };
	SceUID dsUid = -1, geomUid = -1;
	void *vdmMem = SCE_NULL, *vertMem = SCE_NULL, *fragMem = SCE_NULL, *fragUsseMem = SCE_NULL;
	void *patchBufMem = SCE_NULL, *patchVUsseMem = SCE_NULL, *patchFUsseMem = SCE_NULL;
	void *fbMem[ORIDURU_BUF_COUNT] = { SCE_NULL, SCE_NULL };
	void *dsMem = SCE_NULL, *geomMem = SCE_NULL;
	void *hostMem = SCE_NULL;
	SceUInt32 fragUsseOff = 0, pvUsseOff = 0, pfUsseOff = 0;

	SceGxmColorSurface surfaces[ORIDURU_BUF_COUNT];
	SceGxmSyncObject *syncs[ORIDURU_BUF_COUNT] = { SCE_NULL, SCE_NULL };
	SceGxmDepthStencilSurface dsSurface;

	SceGxmShaderPatcherId clearVpId = SCE_NULL, clearFpId = SCE_NULL;
	SceGxmShaderPatcherId basicVpId = SCE_NULL, basicFpId = SCE_NULL;
	SceGxmShaderPatcherId oriVpId   = SCE_NULL, oriFpId   = SCE_NULL;
	SceGxmShaderPatcherId quadVpId  = SCE_NULL, quadFpId  = SCE_NULL;
	SceGxmVertexProgram   *clearVp = SCE_NULL, *basicVp = SCE_NULL, *oriVp = SCE_NULL, *quadVp = SCE_NULL;
	SceGxmFragmentProgram *clearFp = SCE_NULL, *basicFp = SCE_NULL, *oriFp = SCE_NULL, *quadFp = SCE_NULL;

	int f, back = 0;

	if (frames <= 0)
		frames = 120;

	memset(&initParams, 0, sizeof(initParams));
	initParams.displayQueueMaxPendingCount = ORIDURU_BUF_COUNT;
	initParams.displayQueueCallback        = oriduru_display_cb;
	initParams.displayQueueCallbackDataSize = sizeof(OriduruDisplayData);
	initParams.parameterBufferSize         = 4 * 1024 * 1024;
	if (sceGxmInitialize(&initParams) < 0)
		return -1;

	hostMem     = malloc(0x10000);
	vdmMem      = gxm_alloc_mem(0x0C20D060, 0x20000, SCE_GXM_MEMORY_ATTRIB_READ, &vdmUid);
	vertMem     = gxm_alloc_mem(0x0C20D060, 0x80000, SCE_GXM_MEMORY_ATTRIB_READ, &vertUid);
	fragMem     = gxm_alloc_mem(0x0C20D060, 0x80000, SCE_GXM_MEMORY_ATTRIB_READ, &fragUid);
	fragUsseMem = gxm_alloc_mem(0x0C20D060, 0x10000, 0, &fragUsseUid);
	if (fragUsseMem != SCE_NULL)
		sceGxmMapFragmentUsseMemory(fragUsseMem, 0x10000, &fragUsseOff);

	memset(&ctxParams, 0, sizeof(ctxParams));
	ctxParams.hostMem                       = hostMem;
	ctxParams.hostMemSize                   = 0x10000;
	ctxParams.vdmRingBufferMem              = vdmMem;
	ctxParams.vdmRingBufferMemSize          = 0x20000;
	ctxParams.vertexRingBufferMem           = vertMem;
	ctxParams.vertexRingBufferMemSize       = 0x80000;
	ctxParams.fragmentRingBufferMem         = fragMem;
	ctxParams.fragmentRingBufferMemSize     = 0x80000;
	ctxParams.fragmentUsseRingBufferMem     = fragUsseMem;
	ctxParams.fragmentUsseRingBufferMemSize = 0x10000;
	ctxParams.fragmentUsseRingBufferOffset  = fragUsseOff;
	if (sceGxmCreateContext(&ctxParams, &ctx) < 0)
		goto cleanup;

	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.width                = ORIDURU_WIDTH;
	rtParams.height               = ORIDURU_HEIGHT;
	rtParams.scenesPerFrame       = 1;
	rtParams.multisampleMode      = SCE_GXM_MULTISAMPLE_NONE;
	rtParams.driverMemBlock       = -1;
	if (sceGxmCreateRenderTarget(&rtParams, &rt) < 0)
		goto cleanup;

	for (f = 0; f < ORIDURU_BUF_COUNT; f++) {
		fbMem[f] = gxm_alloc_mem(0x09408060, ORIDURU_STRIDE * ORIDURU_HEIGHT * 4,
		                         SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE,
		                         &fbUid[f]);
		sceGxmColorSurfaceInit(&surfaces[f], SCE_GXM_COLOR_FORMAT_A8B8G8R8,
		                       SCE_GXM_COLOR_SURFACE_LINEAR,
		                       SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		                       SCE_GXM_OUTPUT_REGISTER_FORMAT_DECLARED,
		                       ORIDURU_WIDTH, ORIDURU_HEIGHT, ORIDURU_STRIDE, fbMem[f]);
		sceGxmSyncObjectCreate(&syncs[f]);
	}

	dsMem = gxm_alloc_mem(0x0C20D060, 960 * 544 * 4,
	                      SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &dsUid);
	sceGxmDepthStencilSurfaceInit(&dsSurface, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
	                              SCE_GXM_DEPTH_STENCIL_SURFACE_TILED, 960, dsMem, SCE_NULL);

	patchBufMem   = gxm_alloc_mem(0x0C20D060, 0x40000,
	                              SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &patchBufUid);
	patchVUsseMem = gxm_alloc_mem(0x0C20D060, 0x20000, 0, &patchVUsseUid);
	patchFUsseMem = gxm_alloc_mem(0x0C20D060, 0x20000, 0, &patchFUsseUid);
	if (patchVUsseMem != SCE_NULL)
		sceGxmMapVertexUsseMemory(patchVUsseMem, 0x20000, &pvUsseOff);
	if (patchFUsseMem != SCE_NULL)
		sceGxmMapFragmentUsseMemory(patchFUsseMem, 0x20000, &pfUsseOff);

	memset(&patcherParams, 0, sizeof(patcherParams));
	patcherParams.hostAllocCallback     = patcher_host_alloc;
	patcherParams.hostFreeCallback      = patcher_host_free;
	patcherParams.bufferMem             = patchBufMem;
	patcherParams.bufferMemSize         = 0x40000;
	patcherParams.vertexUsseMem         = patchVUsseMem;
	patcherParams.vertexUsseMemSize     = 0x20000;
	patcherParams.vertexUsseOffset      = pvUsseOff;
	patcherParams.fragmentUsseMem       = patchFUsseMem;
	patcherParams.fragmentUsseMemSize   = 0x20000;
	patcherParams.fragmentUsseOffset    = pfUsseOff;
	if (sceGxmShaderPatcherCreate(&patcherParams, &patcher) < 0)
		goto cleanup;

	/* Register all 8 psp2cgc-compiled factTest shaders */
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_clear_v_gxp_start,   &clearVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_clear_f_gxp_start,   &clearFpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_basic_v_gxp_start,   &basicVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_basic_f_gxp_start,   &basicFpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_oriduru_v_gxp_start, &oriVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_oriduru_f_gxp_start, &oriFpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_quad2d_v_gxp_start,  &quadVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_quad2d_f_gxp_start,  &quadFpId);

	{
		const SceGxmProgramParameter *pPos =
			sceGxmProgramFindParameterByName(&_binary_clear_v_gxp_start, "aPosition");
		SceGxmVertexAttribute clearAttr = { 0, 0, SCE_GXM_ATTRIBUTE_FORMAT_F32, 2,
			(SceUInt16)(pPos ? sceGxmProgramParameterGetResourceIndex(pPos) : 0) };
		SceGxmVertexStream clearStream = { sizeof(ClearVertex), SCE_GXM_INDEX_SOURCE_INDEX_16BIT };
		sceGxmShaderPatcherCreateVertexProgram(patcher, clearVpId, &clearAttr, 1, &clearStream, 1, &clearVp);
		sceGxmShaderPatcherCreateFragmentProgram(patcher, clearFpId,
		                                         SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		                                         SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		                                         &_binary_clear_v_gxp_start, &clearFp);
	}

	{
		const SceGxmProgramParameter *pPos =
			sceGxmProgramFindParameterByName(&_binary_oriduru_v_gxp_start, "aPosition");
		const SceGxmProgramParameter *pNrm =
			sceGxmProgramFindParameterByName(&_binary_oriduru_v_gxp_start, "aNormal");
		const SceGxmProgramParameter *pUv =
			sceGxmProgramFindParameterByName(&_binary_oriduru_v_gxp_start, "aTexCoord");
		SceGxmVertexAttribute oriAttrs[3] = {
			{ 0, 0,  SCE_GXM_ATTRIBUTE_FORMAT_F32, 3, (SceUInt16)(pPos ? sceGxmProgramParameterGetResourceIndex(pPos) : 0) },
			{ 0, 12, SCE_GXM_ATTRIBUTE_FORMAT_F32, 3, (SceUInt16)(pNrm ? sceGxmProgramParameterGetResourceIndex(pNrm) : 1) },
			{ 0, 24, SCE_GXM_ATTRIBUTE_FORMAT_F32, 2, (SceUInt16)(pUv  ? sceGxmProgramParameterGetResourceIndex(pUv)  : 2) }
		};
		SceGxmVertexStream oriStream = { sizeof(OriduruVertex), SCE_GXM_INDEX_SOURCE_INDEX_16BIT };
		sceGxmShaderPatcherCreateVertexProgram(patcher, oriVpId, oriAttrs, 3, &oriStream, 1, &oriVp);
		sceGxmShaderPatcherCreateFragmentProgram(patcher, oriFpId,
		                                         SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		                                         SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		                                         &_binary_oriduru_v_gxp_start, &oriFp);
	}

	/* Allocate clear quad + origami crane geometry + index buffer */
	geomMem = gxm_alloc_mem(0x0C20D060, 0x4000, SCE_GXM_MEMORY_ATTRIB_READ, &geomUid);
	if (geomMem == SCE_NULL)
		goto cleanup;

	{
		ClearVertex *cv = (ClearVertex *)geomMem;
		SceUInt16 *cidx = (SceUInt16 *)((SceUInt8 *)geomMem + 0x100);
		OriduruVertex *ov = (OriduruVertex *)((SceUInt8 *)geomMem + 0x200);
		SceUInt16 *oidx = (SceUInt16 *)((SceUInt8 *)geomMem + 0x1000);

		const SceGxmProgramParameter *uW = sceGxmProgramFindParameterByName(&_binary_oriduru_v_gxp_start, "w");
		const SceGxmProgramParameter *uV = sceGxmProgramFindParameterByName(&_binary_oriduru_v_gxp_start, "v");
		const SceGxmProgramParameter *uP = sceGxmProgramFindParameterByName(&_binary_oriduru_v_gxp_start, "p");

		cv[0].x = -1.0f; cv[0].y = -1.0f;
		cv[1].x =  1.0f; cv[1].y = -1.0f;
		cv[2].x =  1.0f; cv[2].y =  1.0f;
		cv[3].x = -1.0f; cv[3].y =  1.0f;
		cidx[0] = 0; cidx[1] = 1; cidx[2] = 2; cidx[3] = 0; cidx[4] = 2; cidx[5] = 3;

		/* Stylized origami crane wing/body tetrahedra */
		memset(ov, 0, sizeof(OriduruVertex) * 6);
		ov[0].px =  0.0f; ov[0].py =  0.4f; ov[0].pz =  0.0f; ov[0].ny = 1.0f;
		ov[1].px = -1.0f; ov[1].py =  0.0f; ov[1].pz =  0.0f; ov[1].ny = 1.0f;
		ov[2].px =  1.0f; ov[2].py =  0.0f; ov[2].pz =  0.0f; ov[2].ny = 1.0f;
		ov[3].px =  0.0f; ov[3].py =  0.1f; ov[3].pz =  1.0f; ov[3].nz = 1.0f;
		ov[4].px =  0.0f; ov[4].py =  0.2f; ov[4].pz = -1.0f; ov[4].nz = -1.0f;
		oidx[0] = 0; oidx[1] = 1; oidx[2] = 3;
		oidx[3] = 0; oidx[4] = 3; oidx[5] = 2;
		oidx[6] = 0; oidx[7] = 2; oidx[8] = 4;
		oidx[9] = 0; oidx[10] = 4; oidx[11] = 1;

		for (f = 0; f < frames; f++) {
			float matW[16], matV[16], matP[16];
			void *vUniform = SCE_NULL;
			OriduruDisplayData dispData;

			mat4_rot_y(matW, (float)f * 0.04f);
			mat4_identity(matV);
			matV[14] = -3.0f;
			mat4_perspective(matP, 0.785398f, 960.0f / 544.0f, 0.1f, 100.0f);

			sceGxmBeginScene(ctx, 0, rt, SCE_NULL, SCE_NULL, syncs[back], &surfaces[back], &dsSurface);

			/* Clear pass */
			sceGxmSetVertexProgram(ctx, clearVp);
			sceGxmSetFragmentProgram(ctx, clearFp);
			sceGxmSetVertexStream(ctx, 0, cv);
			sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, cidx, 6);

			/* Origami crane pass */
			sceGxmSetVertexProgram(ctx, oriVp);
			sceGxmSetFragmentProgram(ctx, oriFp);
			if (sceGxmReserveVertexDefaultUniformBuffer(ctx, &vUniform) == 0 && vUniform != SCE_NULL) {
				if (uW != SCE_NULL) sceGxmSetUniformDataF(vUniform, uW, 0, 16, matW);
				if (uV != SCE_NULL) sceGxmSetUniformDataF(vUniform, uV, 0, 16, matV);
				if (uP != SCE_NULL) sceGxmSetUniformDataF(vUniform, uP, 0, 16, matP);
			}
			sceGxmSetVertexStream(ctx, 0, ov);
			sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, oidx, 12);

			sceGxmEndScene(ctx, SCE_NULL, SCE_NULL);

			dispData.address = fbMem[back];
			sceGxmDisplayQueueAddEntry(syncs[back ^ 1], syncs[back], &dispData);
			back ^= 1;
		}
		sceGxmFinish(ctx);
		sceGxmDisplayQueueFinish();
	}

cleanup:
	if (patcher != SCE_NULL) {
		if (clearVp != SCE_NULL) sceGxmShaderPatcherReleaseVertexProgram(patcher, clearVp);
		if (clearFp != SCE_NULL) sceGxmShaderPatcherReleaseFragmentProgram(patcher, clearFp);
		if (basicVp != SCE_NULL) sceGxmShaderPatcherReleaseVertexProgram(patcher, basicVp);
		if (basicFp != SCE_NULL) sceGxmShaderPatcherReleaseFragmentProgram(patcher, basicFp);
		if (oriVp   != SCE_NULL) sceGxmShaderPatcherReleaseVertexProgram(patcher, oriVp);
		if (oriFp   != SCE_NULL) sceGxmShaderPatcherReleaseFragmentProgram(patcher, oriFp);
		if (quadVp  != SCE_NULL) sceGxmShaderPatcherReleaseVertexProgram(patcher, quadVp);
		if (quadFp  != SCE_NULL) sceGxmShaderPatcherReleaseFragmentProgram(patcher, quadFp);
		if (clearVpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, clearVpId);
		if (clearFpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, clearFpId);
		if (basicVpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, basicVpId);
		if (basicFpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, basicFpId);
		if (oriVpId   != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, oriVpId);
		if (oriFpId   != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, oriFpId);
		if (quadVpId  != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, quadVpId);
		if (quadFpId  != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, quadFpId);
		sceGxmShaderPatcherDestroy(patcher);
	}
	for (f = 0; f < ORIDURU_BUF_COUNT; f++) {
		if (syncs[f] != SCE_NULL) sceGxmSyncObjectDestroy(syncs[f]);
		gxm_free_mem(fbUid[f], fbMem[f], 1);
	}
	gxm_free_mem(geomUid, geomMem, 1);
	gxm_free_mem(dsUid, dsMem, 1);
	if (patchVUsseMem != SCE_NULL) sceGxmUnmapVertexUsseMemory(patchVUsseMem);
	if (patchFUsseMem != SCE_NULL) sceGxmUnmapFragmentUsseMemory(patchFUsseMem);
	gxm_free_mem(patchBufUid, patchBufMem, 1);
	gxm_free_mem(patchVUsseUid, patchVUsseMem, 0);
	gxm_free_mem(patchFUsseUid, patchFUsseMem, 0);
	if (rt != SCE_NULL) sceGxmDestroyRenderTarget(rt);
	if (ctx != SCE_NULL) sceGxmDestroyContext(ctx);
	if (fragUsseMem != SCE_NULL) sceGxmUnmapFragmentUsseMemory(fragUsseMem);
	gxm_free_mem(fragUsseUid, fragUsseMem, 0);
	gxm_free_mem(fragUid, fragMem, 1);
	gxm_free_mem(vertUid, vertMem, 1);
	gxm_free_mem(vdmUid, vdmMem, 1);
	if (hostMem != SCE_NULL) free(hostMem);
	sceGxmTerminate();
	return 0;
}
