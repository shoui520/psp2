/*
 * NGP/kermit/src/application/factTest/compassTest.cpp
 *
 * 3D magnetometer / compass needle visual test (cmd 0x14) using SceMotion
 * magnetometer sampling and psp2cgc-compiled clear_2d_v, clear_black_f,
 * basic_wvp_v, basic_f shaders.
 */

#include "factTest.h"

namespace {

struct CompassVert {
	float x, y, z;
	SceUInt32 color;
};

struct ClearVert {
	float x, y;
};

struct CompassDispData {
	void *address;
};

void *compass_alloc(int type, SceSize size, SceUInt32 attribs, SceUID *uid)
{
	void *base = SCE_NULL;
	SceSize aligned = (size + 0xFFFu) & ~0xFFFu;
	SceUID id = sceKernelAllocMemBlock("compassTest", type, aligned, SCE_NULL);
	if (id < 0) {
		PD_LOG_ERR("compassTest.cpp", 42, "sceKernelAllocMemBlock(), ret=0x%08x\n", id);
		return SCE_NULL;
	}
	int ret = sceKernelGetMemBlockBase(id, &base);
	if (ret < 0) {
		PD_LOG_ERR("compassTest.cpp", 47, "sceKernelGetMemBlockBase(), ret=0x%08x\n", ret);
		sceKernelFreeMemBlock(id);
		return SCE_NULL;
	}
	if (attribs != 0 && sceGxmMapMemory(base, aligned, attribs) < 0) {
		sceKernelFreeMemBlock(id);
		return SCE_NULL;
	}
	*uid = id;
	return base;
}

void compass_free(SceUID uid, void *base, bool unmap)
{
	if (uid < 0)
		return;
	if (unmap && base != SCE_NULL)
		sceGxmUnmapMemory(base);
	sceKernelFreeMemBlock(uid);
}

void *patcher_alloc(void *, SceSize sz) { return malloc(sz); }
void  patcher_free(void *, void *p)     { free(p); }

void compass_disp_cb(const void *data)
{
	const CompassDispData *d = static_cast<const CompassDispData *>(data);
	SceDisplayFrameBuf fb;
	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = d->address;
	fb.pitch       = 960;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = 960;
	fb.height      = 544;
	if (sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0)
		PD_LOG_ERR("compassTest.cpp", 82, "sceDisplaySetFrameBuf(), ret=0x%08x\n", -1);
	if (sceDisplayWaitVblankStart() < 0)
		PD_LOG_ERR("compassTest.cpp", 84, "sceDisplayWaitVblankStart(), ret=0x%08x\n", -1);
}

void build_rot_z(float m[16], float angle)
{
	float c = cosf(angle);
	float s = sinf(angle);
	memset(m, 0, sizeof(float) * 16);
	m[0] =  c; m[1] = s;
	m[4] = -s; m[5] = c;
	m[10] = 1.0f;
	m[15] = 1.0f;
}

} // namespace

extern "C" int pdTestCompassRun(void)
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
	SceUID fbUid[2] = { -1, -1 };
	SceUID dsUid = -1, geomUid = -1;
	void *vdmMem = SCE_NULL, *vertMem = SCE_NULL, *fragMem = SCE_NULL, *fragUsseMem = SCE_NULL;
	void *patchBufMem = SCE_NULL, *patchVUsseMem = SCE_NULL, *patchFUsseMem = SCE_NULL;
	void *fbMem[2] = { SCE_NULL, SCE_NULL };
	void *dsMem = SCE_NULL, *geomMem = SCE_NULL, *hostMem = SCE_NULL;
	SceUInt32 fragUsseOff = 0, pvOff = 0, pfOff = 0;

	SceGxmColorSurface surfaces[2];
	SceGxmSyncObject *syncs[2] = { SCE_NULL, SCE_NULL };
	SceGxmDepthStencilSurface dsSurface;
	SceGxmShaderPatcherId clrVpId = SCE_NULL, clrFpId = SCE_NULL, cmpVpId = SCE_NULL, cmpFpId = SCE_NULL;
	SceGxmVertexProgram *clrVp = SCE_NULL, *cmpVp = SCE_NULL;
	SceGxmFragmentProgram *clrFp = SCE_NULL, *cmpFp = SCE_NULL;
	int back = 0;

	sceMotionMagnetometerOn();
	sceMotionStartSampling();
	sceMotionReset();

	memset(&initParams, 0, sizeof(initParams));
	initParams.displayQueueMaxPendingCount  = 2;
	initParams.displayQueueCallback         = compass_disp_cb;
	initParams.displayQueueCallbackDataSize = sizeof(CompassDispData);
	initParams.parameterBufferSize          = 4 * 1024 * 1024;
	if (sceGxmInitialize(&initParams) < 0) {
		sceMotionStopSampling();
		return -1;
	}

	hostMem     = malloc(0x10000);
	vdmMem      = compass_alloc(0x0C20D060, 0x20000, SCE_GXM_MEMORY_ATTRIB_READ, &vdmUid);
	vertMem     = compass_alloc(0x0C20D060, 0x40000, SCE_GXM_MEMORY_ATTRIB_READ, &vertUid);
	fragMem     = compass_alloc(0x0C20D060, 0x40000, SCE_GXM_MEMORY_ATTRIB_READ, &fragUid);
	fragUsseMem = compass_alloc(0x0C20D060, 0x10000, 0, &fragUsseUid);
	if (fragUsseMem != SCE_NULL)
		sceGxmMapFragmentUsseMemory(fragUsseMem, 0x10000, &fragUsseOff);

	memset(&ctxParams, 0, sizeof(ctxParams));
	ctxParams.hostMem                       = hostMem;
	ctxParams.hostMemSize                   = 0x10000;
	ctxParams.vdmRingBufferMem              = vdmMem;
	ctxParams.vdmRingBufferMemSize          = 0x20000;
	ctxParams.vertexRingBufferMem           = vertMem;
	ctxParams.vertexRingBufferMemSize       = 0x40000;
	ctxParams.fragmentRingBufferMem         = fragMem;
	ctxParams.fragmentRingBufferMemSize     = 0x40000;
	ctxParams.fragmentUsseRingBufferMem     = fragUsseMem;
	ctxParams.fragmentUsseRingBufferMemSize = 0x10000;
	ctxParams.fragmentUsseRingBufferOffset  = fragUsseOff;
	if (sceGxmCreateContext(&ctxParams, &ctx) < 0)
		goto done;

	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.width          = 960;
	rtParams.height         = 544;
	rtParams.scenesPerFrame = 1;
	rtParams.driverMemBlock = -1;
	if (sceGxmCreateRenderTarget(&rtParams, &rt) < 0)
		goto done;

	for (int i = 0; i < 2; i++) {
		fbMem[i] = compass_alloc(0x09408060, 960 * 544 * 4,
		                         SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &fbUid[i]);
		sceGxmColorSurfaceInit(&surfaces[i], SCE_GXM_COLOR_FORMAT_A8B8G8R8,
		                       SCE_GXM_COLOR_SURFACE_LINEAR, SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		                       SCE_GXM_OUTPUT_REGISTER_FORMAT_DECLARED, 960, 544, 960, fbMem[i]);
		sceGxmSyncObjectCreate(&syncs[i]);
	}

	dsMem = compass_alloc(0x0C20D060, 960 * 544 * 4,
	                      SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &dsUid);
	sceGxmDepthStencilSurfaceInit(&dsSurface, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
	                              SCE_GXM_DEPTH_STENCIL_SURFACE_TILED, 960, dsMem, SCE_NULL);

	patchBufMem   = compass_alloc(0x0C20D060, 0x20000,
	                              SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE, &patchBufUid);
	patchVUsseMem = compass_alloc(0x0C20D060, 0x10000, 0, &patchVUsseUid);
	patchFUsseMem = compass_alloc(0x0C20D060, 0x10000, 0, &patchFUsseUid);
	if (patchVUsseMem != SCE_NULL) sceGxmMapVertexUsseMemory(patchVUsseMem, 0x10000, &pvOff);
	if (patchFUsseMem != SCE_NULL) sceGxmMapFragmentUsseMemory(patchFUsseMem, 0x10000, &pfOff);

	memset(&patcherParams, 0, sizeof(patcherParams));
	patcherParams.hostAllocCallback   = patcher_alloc;
	patcherParams.hostFreeCallback    = patcher_free;
	patcherParams.bufferMem           = patchBufMem;
	patcherParams.bufferMemSize       = 0x20000;
	patcherParams.vertexUsseMem       = patchVUsseMem;
	patcherParams.vertexUsseMemSize   = 0x10000;
	patcherParams.vertexUsseOffset    = pvOff;
	patcherParams.fragmentUsseMem     = patchFUsseMem;
	patcherParams.fragmentUsseMemSize = 0x10000;
	patcherParams.fragmentUsseOffset  = pfOff;
	if (sceGxmShaderPatcherCreate(&patcherParams, &patcher) < 0)
		goto done;

	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_clear_2d_v_gxp_start,    &clrVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_clear_black_f_gxp_start, &clrFpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_basic_wvp_v_gxp_start,   &cmpVpId);
	sceGxmShaderPatcherRegisterProgram(patcher, &_binary_basic_f_gxp_start,       &cmpFpId);

	{
		const SceGxmProgramParameter *pPos =
			sceGxmProgramFindParameterByName(&_binary_clear_2d_v_gxp_start, "aPosition");
		SceGxmVertexAttribute ca = { 0, 0, SCE_GXM_ATTRIBUTE_FORMAT_F32, 2,
			static_cast<SceUInt16>(pPos ? sceGxmProgramParameterGetResourceIndex(pPos) : 0) };
		SceGxmVertexStream cs = { sizeof(ClearVert), SCE_GXM_INDEX_SOURCE_INDEX_16BIT };
		sceGxmShaderPatcherCreateVertexProgram(patcher, clrVpId, &ca, 1, &cs, 1, &clrVp);
		sceGxmShaderPatcherCreateFragmentProgram(patcher, clrFpId,
		                                         SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		                                         SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		                                         &_binary_clear_2d_v_gxp_start, &clrFp);

		const SceGxmProgramParameter *cp =
			sceGxmProgramFindParameterByName(&_binary_basic_wvp_v_gxp_start, "aPosition");
		const SceGxmProgramParameter *cc =
			sceGxmProgramFindParameterByName(&_binary_basic_wvp_v_gxp_start, "aColor");
		SceGxmVertexAttribute ma[2] = {
			{ 0, 0,  SCE_GXM_ATTRIBUTE_FORMAT_F32, 3, static_cast<SceUInt16>(cp ? sceGxmProgramParameterGetResourceIndex(cp) : 0) },
			{ 0, 12, SCE_GXM_ATTRIBUTE_FORMAT_U8N, 4, static_cast<SceUInt16>(cc ? sceGxmProgramParameterGetResourceIndex(cc) : 1) }
		};
		SceGxmVertexStream ms = { sizeof(CompassVert), SCE_GXM_INDEX_SOURCE_INDEX_16BIT };
		sceGxmShaderPatcherCreateVertexProgram(patcher, cmpVpId, ma, 2, &ms, 1, &cmpVp);
		sceGxmShaderPatcherCreateFragmentProgram(patcher, cmpFpId,
		                                         SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		                                         SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		                                         &_binary_basic_wvp_v_gxp_start, &cmpFp);
	}

	geomMem = compass_alloc(0x0C20D060, 0x2000, SCE_GXM_MEMORY_ATTRIB_READ, &geomUid);
	if (geomMem != SCE_NULL) {
		ClearVert *cv = static_cast<ClearVert *>(geomMem);
		SceUInt16 *cidx = reinterpret_cast<SceUInt16 *>(static_cast<SceUInt8 *>(geomMem) + 0x80);
		CompassVert *nv = reinterpret_cast<CompassVert *>(static_cast<SceUInt8 *>(geomMem) + 0x100);
		SceUInt16 *nidx = reinterpret_cast<SceUInt16 *>(static_cast<SceUInt8 *>(geomMem) + 0x400);
		const SceGxmProgramParameter *uWvp =
			sceGxmProgramFindParameterByName(&_binary_basic_wvp_v_gxp_start, "wvp");

		cv[0].x = -1.0f; cv[0].y = -1.0f;
		cv[1].x =  1.0f; cv[1].y = -1.0f;
		cv[2].x =  1.0f; cv[2].y =  1.0f;
		cv[3].x = -1.0f; cv[3].y =  1.0f;
		cidx[0] = 0; cidx[1] = 1; cidx[2] = 2; cidx[3] = 0; cidx[4] = 2; cidx[5] = 3;

		/* Red North tip + White South tail compass needle */
		nv[0].x =  0.0f; nv[0].y =  0.7f; nv[0].z = 0.0f; nv[0].color = 0xFF0000FFu;
		nv[1].x = -0.1f; nv[1].y =  0.0f; nv[1].z = 0.0f; nv[1].color = 0xFF0000FFu;
		nv[2].x =  0.1f; nv[2].y =  0.0f; nv[2].z = 0.0f; nv[2].color = 0xFF0000FFu;
		nv[3].x =  0.0f; nv[3].y = -0.7f; nv[3].z = 0.0f; nv[3].color = 0xFFFFFFFFu;
		nidx[0] = 0; nidx[1] = 1; nidx[2] = 2;
		nidx[3] = 2; nidx[4] = 1; nidx[5] = 3;

		for (int frame = 0; frame < 600; frame++) {
			SceMotionState ms;
			SceCtrlData pad;
			float wvp[16];
			void *vUniform = SCE_NULL;
			CompassDispData dd;

			memset(&ms, 0, sizeof(ms));
			sceMotionGetState(&ms);
			float heading = static_cast<float>(atan2(static_cast<double>(ms.nedMatrix.x.y),
			                                         static_cast<double>(ms.nedMatrix.x.x)));
			build_rot_z(wvp, heading);

			sceGxmBeginScene(ctx, 0, rt, SCE_NULL, SCE_NULL, syncs[back], &surfaces[back], &dsSurface);
			sceGxmSetVertexProgram(ctx, clrVp);
			sceGxmSetFragmentProgram(ctx, clrFp);
			sceGxmSetVertexStream(ctx, 0, cv);
			sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, cidx, 6);

			sceGxmSetVertexProgram(ctx, cmpVp);
			sceGxmSetFragmentProgram(ctx, cmpFp);
			if (uWvp != SCE_NULL &&
			    sceGxmReserveVertexDefaultUniformBuffer(ctx, &vUniform) == 0 && vUniform != SCE_NULL) {
				sceGxmSetUniformDataF(vUniform, uWvp, 0, 16, wvp);
			}
			sceGxmSetVertexStream(ctx, 0, nv);
			sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, nidx, 6);
			sceGxmEndScene(ctx, SCE_NULL, SCE_NULL);

			dd.address = fbMem[back];
			sceGxmDisplayQueueAddEntry(syncs[back ^ 1], syncs[back], &dd);
			back ^= 1;

			memset(&pad, 0, sizeof(pad));
			if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0 && (pad.buttons & SCE_CTRL_CROSS))
				break;
		}
		sceGxmFinish(ctx);
		sceGxmDisplayQueueFinish();
	}

done:
	if (patcher != SCE_NULL) {
		if (clrVp != SCE_NULL) sceGxmShaderPatcherReleaseVertexProgram(patcher, clrVp);
		if (clrFp != SCE_NULL) sceGxmShaderPatcherReleaseFragmentProgram(patcher, clrFp);
		if (cmpVp != SCE_NULL) sceGxmShaderPatcherReleaseVertexProgram(patcher, cmpVp);
		if (cmpFp != SCE_NULL) sceGxmShaderPatcherReleaseFragmentProgram(patcher, cmpFp);
		if (clrVpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, clrVpId);
		if (clrFpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, clrFpId);
		if (cmpVpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, cmpVpId);
		if (cmpFpId != SCE_NULL) sceGxmShaderPatcherUnregisterProgram(patcher, cmpFpId);
		sceGxmShaderPatcherDestroy(patcher);
	}
	for (int i = 0; i < 2; i++) {
		if (syncs[i] != SCE_NULL) sceGxmSyncObjectDestroy(syncs[i]);
		compass_free(fbUid[i], fbMem[i], true);
	}
	compass_free(geomUid, geomMem, true);
	compass_free(dsUid, dsMem, true);
	if (patchVUsseMem != SCE_NULL) sceGxmUnmapVertexUsseMemory(patchVUsseMem);
	if (patchFUsseMem != SCE_NULL) sceGxmUnmapFragmentUsseMemory(patchFUsseMem);
	compass_free(patchBufUid, patchBufMem, true);
	compass_free(patchVUsseUid, patchVUsseMem, false);
	compass_free(patchFUsseUid, patchFUsseMem, false);
	if (rt != SCE_NULL) sceGxmDestroyRenderTarget(rt);
	if (ctx != SCE_NULL) sceGxmDestroyContext(ctx);
	if (fragUsseMem != SCE_NULL) sceGxmUnmapFragmentUsseMemory(fragUsseMem);
	compass_free(fragUsseUid, fragUsseMem, false);
	compass_free(fragUid, fragMem, true);
	compass_free(vertUid, vertMem, true);
	compass_free(vdmUid, vdmMem, true);
	if (hostMem != SCE_NULL) free(hostMem);
	sceGxmTerminate();
	sceMotionStopSampling();
	return 0;
}
