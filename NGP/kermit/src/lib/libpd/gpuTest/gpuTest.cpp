/*
 * NGP/kermit/src/lib/libpd/gpuTest/gpuTest.cpp
 *
 * Full SGX543MP4+ GPU stress benchmark: 4x MSAA downscale, 6 displacement
 * vertex shaders x 12 albedo fragment programs (6 opaque + 6 blended),
 * 9 subdivided grid meshes, 16 procedural GXT textures + 3 P4_ABGR palette
 * textures, and 33 randomized draws per frame using Sony's Mersenne-prime LCG.
 */

#include "libpd.h"
#include "shaders.h"

#define GPU_DISPLAY_WIDTH       960u
#define GPU_DISPLAY_HEIGHT      544u
#define GPU_DISPLAY_STRIDE      1024u
#define GPU_SWAPCHAIN_COUNT     3
#define GPU_GRID_COUNT          9
#define GPU_SHADER_VARIANTS     6
#define GPU_GXT_TEX_COUNT       16
#define GPU_PAL_TEX_COUNT       3
#define GPU_TOTAL_TEX_COUNT     (GPU_GXT_TEX_COUNT + GPU_PAL_TEX_COUNT)
#define GPU_DRAWS_PER_FRAME     33

#ifndef SCE_GXM_MEMORY_ATTRIB_RW
#define SCE_GXM_MEMORY_ATTRIB_RW (SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE)
#endif

#ifndef SCE_GXM_TEXTURE_FORMAT_P4_ABGR
#define SCE_GXM_TEXTURE_FORMAT_P4_ABGR ((SceGxmTextureFormat)0x94001000u)
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

struct Clear2DVertex {
	float x;
	float y;
};

struct GridVertex {
	float     x;
	float     y;
	SceUInt16 u;
	SceUInt16 v;
};

struct GxtHeader {
	SceUInt32 magic;
	SceUInt32 version;
	SceUInt32 numTextures;
	SceUInt32 dataOffset;
	SceUInt32 dataSize;
	SceUInt32 numP4Palettes;
	SceUInt32 numP8Palettes;
	SceUInt32 padding;
	/* Texture info[0] */
	SceUInt32 texOffset;
	SceUInt32 texSize;
	SceInt32  paletteIndex;
	SceUInt32 flags;
	SceUInt32 type;
	SceUInt32 format;
	SceUInt16 width;
	SceUInt16 height;
	SceUInt8  mipCount;
	SceUInt8  pad[3];
};

struct DisplayCbData {
	void *addr;
};

static const SceUInt32 s_gridDivisions[GPU_GRID_COUNT] = {
	45, 47, 63, 64, 65, 67, 77, 78, 79
};

static SceUID   s_gpuMutex = -1;
static SceUID   s_depthMemUid = -1;
static SceUInt8 s_gpuRunning = 0;
static SceUInt32 s_frameCount = 0;
static int      s_displayEnable = 0;

static void              *s_swapBufData[GPU_SWAPCHAIN_COUNT];
static SceUID             s_swapBufUid[GPU_SWAPCHAIN_COUNT];
static SceGxmSyncObject  *s_swapSync[GPU_SWAPCHAIN_COUNT];
static SceUInt32          s_backBufIdx = 0;
static SceUInt32          s_frontBufIdx = 0;
static SceGxmDepthStencilSurface s_depthSurface;

static SceUInt16 floatToHalf(float f)
{
	union { float f; SceUInt32 u; } v;
	SceUInt32 sign, exp, mant;

	v.f = f;
	sign = (v.u >> 16) & 0x8000u;
	exp  = (v.u >> 23) & 0xFFu;
	mant = v.u & 0x7FFFFFu;

	if (exp == 0u)
		return (SceUInt16)sign;
	if (exp == 0xFFu)
		return (SceUInt16)(sign | 0x7C00u | (mant ? 1u : 0u));
	if (exp <= 112u)
		return (SceUInt16)sign;
	if (exp >= 143u)
		return (SceUInt16)(sign | 0x7C00u);
	return (SceUInt16)(sign | ((exp - 112u) << 10) | (mant >> 13));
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

static void displayQueueCallback(const void *callbackData)
{
	const DisplayCbData *cb = static_cast<const DisplayCbData *>(callbackData);
	SceDisplayFrameBuf fb;
	int ret;

	fb.size        = sizeof(fb);
	fb.base        = cb->addr;
	fb.pitch       = GPU_DISPLAY_STRIDE;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = GPU_DISPLAY_WIDTH;
	fb.height      = GPU_DISPLAY_HEIGHT;

	if (s_displayEnable != 1) {
		sceKernelDelayThread(16000);
		return;
	}
	ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceDisplaySetFrameBuf(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1223, ret);
	ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_IMMEDIATE);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceDisplaySetFrameBuf(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1227, ret);
	ret = sceDisplayWaitSetFrameBuf();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceDisplayWaitSetFrameBuf(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1231, ret);
}

static void *graphicsAlloc(SceSize size, SceUInt32 align, SceUInt32 attribs, SceUID *outUid)
{
	void *base = SCE_NULL;
	SceSize aligned;
	SceUID uid;
	int ret;

	if (align > 0x1000u) {
		pdDbgPrint("%s:%d: error: AlignmeentError! Should be (>0x%08x)\n", "gpuTest/gpuTest.cpp", 1718, 4096);
		*outUid = -1;
		return SCE_NULL;
	}
	aligned = (size + 0xFFFu) & ~0xFFFu;
	uid = sceKernelAllocMemBlock("_graphicAlloc", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, aligned, SCE_NULL);
	*outUid = uid;
	if (uid < 0)
		return SCE_NULL;

	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		*outUid = ret;
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1737, ret);
		return SCE_NULL;
	}
	ret = sceGxmMapMemory(base, aligned, attribs);
	if (ret < 0) {
		*outUid = ret;
		pdDbgPrint("%s:%d: error: sceGxmMapMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1743, ret);
		return SCE_NULL;
	}
	return base;
}

static void *cdramAlloc(SceSize size, SceUInt32 attribs, SceUID *outUid)
{
	void *base = SCE_NULL;
	SceSize aligned = (size + 0x3FFFFu) & ~0x3FFFFu;
	SceUID uid = sceKernelAllocMemBlock("_graphicAlloc", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, aligned, SCE_NULL);
	int ret;

	*outUid = uid;
	if (uid < 0)
		return SCE_NULL;
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		*outUid = ret;
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1737, ret);
		return SCE_NULL;
	}
	ret = sceGxmMapMemory(base, aligned, attribs);
	if (ret < 0) {
		*outUid = ret;
		pdDbgPrint("%s:%d: error: sceGxmMapMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1743, ret);
		return SCE_NULL;
	}
	return base;
}

static void graphicsFree(SceUID uid)
{
	void *base = SCE_NULL;
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: InvalidUid (SCE_UID_INVALID_UID)!\n", "gpuTest/gpuTest.cpp", 1759);
		return;
	}
	sceKernelGetMemBlockBase(uid, &base);
	sceGxmUnmapMemory(base);
	sceKernelFreeMemBlock(uid);
}

static void *vertexUsseAlloc(SceSize size, SceUID *outUid, SceUInt32 *outOffset)
{
	void *base = SCE_NULL;
	SceUID uid = sceKernelAllocMemBlock("_vertex_usse_alloc", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, size, SCE_NULL);
	int ret;

	*outUid = uid;
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1658, uid);
		*outUid = -1;
		return SCE_NULL;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1665, ret);
		return SCE_NULL;
	}
	ret = sceGxmMapVertexUsseMemory(base, size, outOffset);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmMapVertexUsseMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1670, ret);
		return SCE_NULL;
	}
	return base;
}

static void vertexUsseFree(SceUID uid)
{
	void *base = SCE_NULL;
	int ret;

	if (uid == -1) {
		pdDbgPrint("%s:%d: error: Invalid UID Value.\n", "gpuTest/gpuTest.cpp", 1684);
		return;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1690, ret);
		return;
	}
	ret = sceGxmUnmapVertexUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapVertexUsseMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1695, ret);
		return;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1701, ret);
}

static void *fragmentUsseAlloc(SceKernelMemBlockType memType, SceSize size, SceUID *outUid, SceUInt32 *outOffset)
{
	void *base = SCE_NULL;
	SceUID uid = sceKernelAllocMemBlock("_fragment_usse_alloc", memType, size, SCE_NULL);
	int ret;

	*outUid = uid;
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1595, uid);
		*outUid = -1;
		return SCE_NULL;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1603, ret);
		return SCE_NULL;
	}
	ret = sceGxmMapFragmentUsseMemory(base, size, outOffset);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmMapFragmentUsseMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1608, ret);
		return SCE_NULL;
	}
	return base;
}

static void fragmentUsseFree(SceUID uid)
{
	void *base = SCE_NULL;
	int ret;

	if (uid == -1) {
		pdDbgPrint("%s:%d: error: Invalid UID Value.\n", "gpuTest/gpuTest.cpp", 1622);
		return;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1628, ret);
		return;
	}
	ret = sceGxmUnmapFragmentUsseMemory(base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmUnmapFragmentUsseMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1633, ret);
		return;
	}
	ret = sceKernelFreeMemBlock(uid);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1639, ret);
}

static int initProceduralGxtTexture(SceGxmTexture *tex, SceUInt32 seed, SceUID *outUid)
{
	const SceUInt32 dim = 64u;
	const SceSize dataSize = dim * dim * 4u;
	SceSize aligned = (dataSize + 0x3FFFFu) & ~0x3FFFFu;
	void *base = SCE_NULL;
	SceUID uid;
	int ret;

	uid = sceKernelAllocMemBlock("gxtdatalloc", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, aligned, SCE_NULL);
	if (uid < 0) {
		pdDbgPrint("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1168, uid);
		return uid;
	}
	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1174, ret);
		return ret;
	}
	memset(base, 0, aligned);
	ret = sceGxmMapMemory(base, aligned, SCE_GXM_MEMORY_ATTRIB_READ);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmMapMemory(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1181, ret);
		return ret;
	}

	/* Generate deterministic checkerboard/gradient stress texture */
	{
		SceUInt32 *px = static_cast<SceUInt32 *>(base);
		for (SceUInt32 y = 0; y < dim; ++y) {
			for (SceUInt32 x = 0; x < dim; ++x) {
				SceUInt32 r = ((x * 4u + seed * 17u) & 0xFFu);
				SceUInt32 g = ((y * 4u + seed * 31u) & 0xFFu);
				SceUInt32 b = (((x ^ y) * 4u + seed * 53u) & 0xFFu);
				px[y * dim + x] = 0xFF000000u | (b << 16) | (g << 8) | r;
			}
		}
	}

	ret = sceGxmTextureInitLinear(tex, base, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, dim, dim, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmInitTexture(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1194, ret);
		return ret;
	}
	*outUid = uid;
	return 0;
}

static int getParameterCountInCategory(const SceGxmProgram *prog, SceGxmParameterCategory cat)
{
	SceUInt32 count = sceGxmProgramGetParameterCount(prog);
	int matched = 0;
	for (SceUInt32 i = 0; i < count; ++i) {
		const SceGxmProgramParameter *p = sceGxmProgramGetParameter(prog, i);
		if (p != SCE_NULL && sceGxmProgramParameterGetCategory(p) == cat)
			matched++;
	}
	return matched;
}

static SceUInt16 getAttributeRegIndex(const SceGxmProgram *prog, const char *name)
{
	const SceGxmProgramParameter *p = sceGxmProgramFindParameterByName(prog, name);
	if (p == SCE_NULL || sceGxmProgramParameterGetCategory(p) != SCE_GXM_PARAMETER_CATEGORY_ATTRIBUTE)
		return 0;
	return (SceUInt16)sceGxmProgramParameterGetResourceIndex(p);
}

static const SceGxmProgramParameter *getUniformParameter(const SceGxmProgram *prog, const char *name)
{
	const SceGxmProgramParameter *p = sceGxmProgramFindParameterByName(prog, name);
	if (p == SCE_NULL || sceGxmProgramParameterGetCategory(p) != SCE_GXM_PARAMETER_CATEGORY_UNIFORM)
		return SCE_NULL;
	return p;
}

static void mat4Mul(float *dst, const float *a, const float *b)
{
	float r[16];
	for (int c = 0; c < 4; ++c) {
		for (int row = 0; row < 4; ++row) {
			r[c * 4 + row] =
				a[0 * 4 + row] * b[c * 4 + 0] +
				a[1 * 4 + row] * b[c * 4 + 1] +
				a[2 * 4 + row] * b[c * 4 + 2] +
				a[3 * 4 + row] * b[c * 4 + 3];
		}
	}
	memcpy(dst, r, sizeof(r));
}

static int sceGxmMain(SceGxmContext *context, SceGxmShaderPatcher *shaderPatcher)
{
	SceGxmRenderTarget *renderTarget = SCE_NULL;
	SceGxmRenderTargetParams rtParams;
	SceUInt32 rtDriverMemSize = 0;

	SceGxmShaderPatcherId clearVertId = SCE_NULL, clearFragId = SCE_NULL;
	SceGxmShaderPatcherId vertIds[GPU_SHADER_VARIANTS];
	SceGxmShaderPatcherId fragIds[GPU_SHADER_VARIANTS];
	SceGxmVertexProgram   *clearVertProg = SCE_NULL;
	SceGxmFragmentProgram *clearFragProg = SCE_NULL;
	SceGxmVertexProgram   *vertProgs[GPU_SHADER_VARIANTS];
	SceGxmFragmentProgram *fragProgs[GPU_SHADER_VARIANTS * 2];

	SceGxmTexture textures[GPU_TOTAL_TEX_COUNT];
	SceUID texUids[GPU_GXT_TEX_COUNT];
	SceUID palUids[GPU_PAL_TEX_COUNT];
	SceUID palDataUids[GPU_PAL_TEX_COUNT];
	SceUInt32 *palPtrs[GPU_PAL_TEX_COUNT];
	SceUInt32 *palDataPtrs[GPU_PAL_TEX_COUNT];

	SceUID clearVertUid = -1, clearIdxUid = -1;
	Clear2DVertex *clearVertData = SCE_NULL;
	SceUInt16     *clearIdxData = SCE_NULL;

	SceUID gridVertUids[GPU_GRID_COUNT];
	SceUID gridIdxUids[GPU_GRID_COUNT];
	GridVertex *gridVerts[GPU_GRID_COUNT];
	SceUInt16  *gridIdxs[GPU_GRID_COUNT];

	const SceGxmProgramParameter *wvpParam = SCE_NULL;
	int ret = 0;

	memset(vertIds, 0, sizeof(vertIds));
	memset(fragIds, 0, sizeof(fragIds));
	memset(vertProgs, 0, sizeof(vertProgs));
	memset(fragProgs, 0, sizeof(fragProgs));
	memset(textures, 0, sizeof(textures));
	memset(palPtrs, 0, sizeof(palPtrs));
	memset(palDataPtrs, 0, sizeof(palDataPtrs));
	memset(gridVerts, 0, sizeof(gridVerts));
	memset(gridIdxs, 0, sizeof(gridIdxs));

	for (int i = 0; i < GPU_GXT_TEX_COUNT; ++i) texUids[i] = -1;
	for (int i = 0; i < GPU_PAL_TEX_COUNT; ++i) { palUids[i] = -1; palDataUids[i] = -1; }
	for (int i = 0; i < GPU_GRID_COUNT; ++i) { gridVertUids[i] = -1; gridIdxUids[i] = -1; }

	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.width                = GPU_DISPLAY_WIDTH;
	rtParams.height               = GPU_DISPLAY_HEIGHT;
	rtParams.scenesPerFrame       = 1;
	rtParams.multisampleMode      = SCE_GXM_MULTISAMPLE_4X;
	rtParams.multisampleLocations = 0;
	rtParams.driverMemBlock       = -1;
	sceGxmGetRenderTargetMemSize(&rtParams, &rtDriverMemSize);
	rtParams.driverMemBlock = sceKernelAllocMemBlock(
		"SampleRT", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, rtDriverMemSize, SCE_NULL);
	sceGxmCreateRenderTarget(&rtParams, &renderTarget);

	/* Register clear + 6 displace vertex + 6 albedo fragment shaders */
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_clear_2d_v_gxp_start,        &clearVertId);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_clear_black_f_gxp_start,     &clearFragId);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_displace_0_v_gxp_start,      &vertIds[0]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_displace_0_rand_v_gxp_start, &vertIds[1]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_displace_1_v_gxp_start,      &vertIds[2]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_displace_1_rand_v_gxp_start, &vertIds[3]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_displace_2_v_gxp_start,      &vertIds[4]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_displace_2_rand_v_gxp_start, &vertIds[5]);

	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_albedo_0_f_gxp_start,        &fragIds[0]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_albedo_0_rand_f_gxp_start,   &fragIds[1]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_albedo_1_f_gxp_start,        &fragIds[2]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_albedo_1_rand_f_gxp_start,   &fragIds[3]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_albedo_2_rand_f_gxp_start,   &fragIds[4]);
	sceGxmShaderPatcherRegisterProgram(shaderPatcher, &_binary_albedo_2_rand_f_gxp_start,   &fragIds[5]);

	/* Initialize 16 GXT textures */
	for (int i = 0; i < GPU_GXT_TEX_COUNT; ++i)
		initProceduralGxtTexture(&textures[i], (SceUInt32)i, &texUids[i]);

	/* Initialize 3 P4_ABGR 8x8 palette textures (exact Sony palette + pattern words) */
	for (int i = 0; i < GPU_PAL_TEX_COUNT; ++i) {
		palPtrs[i] = static_cast<SceUInt32 *>(graphicsAlloc(64, 64, SCE_GXM_MEMORY_ATTRIB_READ, &palUids[i]));
		if (palPtrs[i] == SCE_NULL) {
			ret = palUids[i];
			pdDbgPrint("%s:%d: error: _graphicAlloc(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 649, ret);
			goto cleanup;
		}
		memset(palPtrs[i], 0, 64);
		palDataPtrs[i] = static_cast<SceUInt32 *>(
			graphicsAlloc((i == 1) ? 64u : 32u, 16, SCE_GXM_MEMORY_ATTRIB_READ, &palDataUids[i]));
		if (palDataPtrs[i] == SCE_NULL) {
			ret = palDataUids[i];
			pdDbgPrint("%s:%d: error: _graphicAlloc(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 666, ret);
			goto cleanup;
		}
	}

	palPtrs[0][0] = 0x00000000u; palPtrs[0][1] = 0x000000FFu; palPtrs[0][2] = 0x0000FF00u;
	palPtrs[0][3] = 0x00FF0000u; palPtrs[0][4] = 0xFFFFFFFFu; palPtrs[0][5] = 0x0000007Fu;
	palPtrs[0][6] = 0x00007F00u; palPtrs[0][7] = 0x007F0000u; palPtrs[0][8] = 0x7F7F7F7Fu;

	palPtrs[1][0] = 0x00000F00u; palPtrs[1][1] = 0x00000FFFu; palPtrs[1][2] = 0x0000FF00u;
	palPtrs[1][3] = 0x00FF0F00u; palPtrs[1][4] = 0xFFFFFFFFu; palPtrs[1][5] = 0x00000F7Fu;
	palPtrs[1][6] = 0x00007F00u; palPtrs[1][7] = 0x007F0F00u; palPtrs[1][8] = 0x7F7F7F7Fu;

	palPtrs[2][0] = 0x000F0000u; palPtrs[2][1] = 0x000F00FFu; palPtrs[2][2] = 0x000FFF00u;
	palPtrs[2][3] = 0x00FF0000u; palPtrs[2][4] = 0xFFFFFFFFu; palPtrs[2][5] = 0x000F007Fu;
	palPtrs[2][6] = 0x000F7F00u; palPtrs[2][7] = 0x007F0000u; palPtrs[2][8] = 0x7F7F7F7Fu;

	palDataPtrs[0][0] = 0x87654321u; palDataPtrs[0][1] = 0x76543218u;
	palDataPtrs[0][2] = 0x65432187u; palDataPtrs[0][3] = 0x54321876u;
	palDataPtrs[0][4] = 0x43218765u; palDataPtrs[0][5] = 0x32187654u;
	palDataPtrs[0][6] = 0x21876543u; palDataPtrs[0][7] = 0x18765432u;

	palDataPtrs[1][0] = 0x43218765u; palDataPtrs[1][1] = 0x32187654u;
	palDataPtrs[1][2] = 0x21876543u; palDataPtrs[1][3] = 0x18765432u;
	palDataPtrs[1][4] = 0x87654321u; palDataPtrs[1][5] = 0x76543218u;
	palDataPtrs[1][6] = 0x65432187u; palDataPtrs[1][7] = 0x54321876u;

	palDataPtrs[2][0] = 0x18765432u; palDataPtrs[2][1] = 0x21876543u;
	palDataPtrs[2][2] = 0x32187654u; palDataPtrs[2][3] = 0x43218765u;
	palDataPtrs[2][4] = 0x54321876u; palDataPtrs[2][5] = 0x65432187u;
	palDataPtrs[2][6] = 0x76543218u; palDataPtrs[2][7] = 0x87654321u;

	for (int i = 0; i < GPU_PAL_TEX_COUNT; ++i) {
		ret = sceGxmTextureInitLinear(&textures[GPU_GXT_TEX_COUNT + i], palDataPtrs[i],
		                              SCE_GXM_TEXTURE_FORMAT_P4_ABGR, 8, 8, 0);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmTextureInitLinear(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 727, ret);
			goto cleanup;
		}
		ret = sceGxmTextureSetPalette(&textures[GPU_GXT_TEX_COUNT + i], palPtrs[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmTextureSetPalette(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 732, ret);
			goto cleanup;
		}
	}

	/* Create Clear 2D vertex & fragment programs */
	{
		SceGxmVertexAttribute attr;
		SceGxmVertexStream stream;
		attr.streamIndex    = 0;
		attr.offset         = 0;
		attr.format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
		attr.componentCount = 2;
		attr.regIndex       = getAttributeRegIndex(sceGxmShaderPatcherGetProgramFromId(clearVertId), "aPosition");
		stream.stride       = sizeof(Clear2DVertex);
		stream.indexSource  = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
		ret = sceGxmShaderPatcherCreateVertexProgram(shaderPatcher, clearVertId, &attr, 1, &stream, 1, &clearVertProg);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateVertexProgram(), ret=0x%08x\n",
			           "gpuTest/gpuTest.cpp", 756, ret);
			goto cleanup;
		}
		ret = sceGxmShaderPatcherCreateFragmentProgram(
			shaderPatcher, clearFragId,
			SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_4X, SCE_NULL,
			sceGxmShaderPatcherGetProgramFromId(clearVertId), &clearFragProg);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateFragmentProgram(), ret=0x%08x\n",
			           "gpuTest/gpuTest.cpp", 769, ret);
			goto cleanup;
		}
	}

	clearVertData = static_cast<Clear2DVertex *>(graphicsAlloc(24, 4, SCE_GXM_MEMORY_ATTRIB_READ, &clearVertUid));
	clearIdxData  = static_cast<SceUInt16 *>(graphicsAlloc(6, 2, SCE_GXM_MEMORY_ATTRIB_READ, &clearIdxUid));
	clearVertData[0].x = -1.0f; clearVertData[0].y = -1.0f;
	clearVertData[1].x =  3.0f; clearVertData[1].y = -1.0f;
	clearVertData[2].x = -1.0f; clearVertData[2].y =  3.0f;
	clearIdxData[0] = 0; clearIdxData[1] = 1; clearIdxData[2] = 2;

	/* Create 6 displace vertex programs + 12 albedo fragment programs (6 opaque + 6 alpha blended) */
	{
		SceGxmVertexAttribute attrs[2];
		SceGxmVertexStream stream;
		const SceGxmProgram *v0Prog = sceGxmShaderPatcherGetProgramFromId(vertIds[0]);
		attrs[0].streamIndex    = 0;
		attrs[0].offset         = 0;
		attrs[0].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
		attrs[0].componentCount = 2;
		attrs[0].regIndex       = getAttributeRegIndex(v0Prog, "aPosition");
		attrs[1].streamIndex    = 0;
		attrs[1].offset         = 8;
		attrs[1].format         = SCE_GXM_ATTRIBUTE_FORMAT_F16;
		attrs[1].componentCount = 2;
		attrs[1].regIndex       = getAttributeRegIndex(v0Prog, "aTexCoord");
		stream.stride           = sizeof(GridVertex);
		stream.indexSource      = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

		for (int i = 0; i < GPU_SHADER_VARIANTS; ++i) {
			ret = sceGxmShaderPatcherCreateVertexProgram(shaderPatcher, vertIds[i], attrs, 2, &stream, 1, &vertProgs[i]);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateVertexProgram(), ret=0x%08x\n",
				           "gpuTest/gpuTest.cpp", 835, ret);
				goto cleanup;
			}
		}

		for (int i = 0; i < GPU_SHADER_VARIANTS; ++i) {
			ret = sceGxmShaderPatcherCreateFragmentProgram(
				shaderPatcher, fragIds[i],
				SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_4X, SCE_NULL,
				sceGxmShaderPatcherGetProgramFromId(vertIds[i]), &fragProgs[i]);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreateFragmentProgram(), ret=0x%08x\n",
				           "gpuTest/gpuTest.cpp", 851, ret);
				goto cleanup;
			}
		}

		SceGxmBlendInfo blend;
		union { SceGxmBlendInfo b; SceUInt32 u; } blendCast;
		blendCast.u = 0x5454110Fu; /* RGBA mask, ADD, SRC_ALPHA, ONE_MINUS_SRC_ALPHA */
		blend = blendCast.b;
		for (int i = 0; i < GPU_SHADER_VARIANTS; ++i) {
			sceGxmShaderPatcherCreateFragmentProgram(
				shaderPatcher, fragIds[i],
				SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_4X, &blend,
				sceGxmShaderPatcherGetProgramFromId(vertIds[i]), &fragProgs[GPU_SHADER_VARIANTS + i]);
		}
	}

	{
		const SceGxmProgram *p = sceGxmVertexProgramGetProgram(vertProgs[0]);
		(void)getParameterCountInCategory(p, SCE_GXM_PARAMETER_CATEGORY_UNIFORM);
		wvpParam = getUniformParameter(p, "wvp");
	}

	/* Build 9 subdivided quad grid meshes */
	for (int m = 0; m < GPU_GRID_COUNT; ++m) {
		SceUInt32 div = s_gridDivisions[m];
		SceUInt32 vStride = div + 1u;
		float fDiv = (float)div;
		gridVerts[m] = static_cast<GridVertex *>(
			graphicsAlloc(sizeof(GridVertex) * vStride * vStride, 4, SCE_GXM_MEMORY_ATTRIB_READ, &gridVertUids[m]));
		gridIdxs[m] = static_cast<SceUInt16 *>(
			graphicsAlloc(sizeof(SceUInt16) * 6u * div * div, 2, SCE_GXM_MEMORY_ATTRIB_READ, &gridIdxUids[m]));

		GridVertex *v = gridVerts[m];
		for (SceUInt32 y = 0; y <= div; ++y) {
			float fy = (float)y / fDiv;
			SceUInt16 hv = floatToHalf(fy);
			for (SceUInt32 x = 0; x <= div; ++x) {
				float fx = (float)x / fDiv;
				v->x = fx * 2.0f - 1.0f;
				v->y = fy * 2.0f - 1.0f;
				v->u = floatToHalf(fx);
				v->v = hv;
				v++;
			}
		}

		SceUInt16 *idx = gridIdxs[m];
		for (SceUInt32 y = 0; y < div; ++y) {
			SceUInt16 row0 = (SceUInt16)(y * vStride);
			SceUInt16 row1 = (SceUInt16)((y + 1u) * vStride);
			for (SceUInt32 x = 0; x < div; ++x) {
				SceUInt16 i0 = (SceUInt16)(row0 + x);
				SceUInt16 i1 = (SceUInt16)(row0 + x + 1u);
				SceUInt16 i2 = (SceUInt16)(row1 + x);
				SceUInt16 i3 = (SceUInt16)(row1 + x + 1u);
				idx[0] = i0; idx[1] = i1; idx[2] = i3;
				idx[3] = i3; idx[4] = i2; idx[5] = i0;
				idx += 6;
			}
		}
	}

	sceKernelLockMutex(s_gpuMutex, 1, SCE_NULL);
	s_frameCount = 0;
	s_gpuRunning = 1;
	sceKernelUnlockMutex(s_gpuMutex, 1);

	/* Main GPU stress loop */
	{
		SceUInt32 frameSeed = 1119u;
		const float projMat[16] = {
			1.3680544f, 0.0f, 0.0f, 0.0f,
			0.0f, 2.4142137f, 0.0f, 0.0f,
			0.0f, 0.0f, -1.051282f, -1.0f,
			0.0f, 0.0f, -1.0256411f, 0.0f
		};

		for (;;) {
			SceGxmColorSurface msaaSurface, dispSurface;
			SceUInt32 prng;
			SceUInt8 running;

			sceKernelLockMutex(s_gpuMutex, 1, SCE_NULL);
			running = s_gpuRunning;
			s_frameCount++;
			sceKernelUnlockMutex(s_gpuMutex, 1);
			if (!running)
				break;

			sceGxmColorSurfaceInit(
				&msaaSurface,
				SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
				SCE_GXM_COLOR_SURFACE_LINEAR,
				SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE,
				SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
				GPU_DISPLAY_WIDTH, GPU_DISPLAY_HEIGHT, GPU_DISPLAY_STRIDE,
				s_swapBufData[s_backBufIdx]);

			ret = sceGxmBeginScene(
				context, 0, renderTarget, SCE_NULL, SCE_NULL,
				s_swapSync[s_backBufIdx], &msaaSurface, &s_depthSurface);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceGxmBeginScene(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 951, ret);
				goto cleanup;
			}

			sceGxmSetFrontDepthFunc(context, SCE_GXM_DEPTH_FUNC_ALWAYS);
			sceGxmSetFrontDepthWriteEnable(context, SCE_GXM_DEPTH_WRITE_ENABLED);
			sceGxmSetVertexProgram(context, clearVertProg);
			sceGxmSetFragmentProgram(context, clearFragProg);

			ret = sceGxmSetVertexStream(context, 0, clearVertData);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceGxmSetVertexStream(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 964, ret);
				goto cleanup;
			}
			ret = sceGxmDraw(context, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, clearIdxData, 3);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceGxmDraw(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 969, ret);
				goto cleanup;
			}

			prng = (frameSeed * 373399029u) % 3021377u;

			for (int d = 0; d < GPU_DRAWS_PER_FRAME; ++d) {
				SceUInt32 r1 = (prng * 2203u) % 1257787u;
				SceUInt32 r2 = (r1 * 2281u) % 1257787u;
				SceUInt32 r3 = (r2 * 3217u) % 1257787u;
				SceUInt32 r4 = (r3 * 4253u) % 1257787u;
				SceUInt32 r5 = (r4 * 4423u) % 1257787u;
				SceUInt32 r6 = (r5 * 9689u) % 1257787u;
				SceUInt32 r7 = (r6 * 9941u) % 2976221u;
				SceUInt32 r8 = (r7 * 11213u) % 2976221u;
				SceUInt32 r9 = (r8 * 19937u) % 3021377u;
				SceUInt32 r10 = (r9 * 21701u) % 3021377u;
				prng = (r10 * 23209u) % 6972593u;

				float ax = ((float)(2u * r1) / 1257787.0f) * (float)M_PI;
				float ay = ((float)(2u * r2) / 1257787.0f) * (float)M_PI;
				float az = ((float)(2u * r3) / 1257787.0f) * (float)M_PI;
				float tx = ((float)r4 / 1257787.0f) * 12.0f - 6.0f;
				float ty = ((float)r5 / 1257787.0f) * 6.0f - 3.0f;
				float tz = ((float)r6 / 1257787.0f) * 10.0f - 15.0f;

				float rx[16] = { 1,0,0,0, 0,cosf(ax),sinf(ax),0, 0,-sinf(ax),cosf(ax),0, 0,0,0,1 };
				float ry[16] = { cosf(ay),0,-sinf(ay),0, 0,1,0,0, sinf(ay),0,cosf(ay),0, 0,0,0,1 };
				float rz[16] = { cosf(az),sinf(az),0,0, -sinf(az),cosf(az),0,0, 0,0,1,0, 0,0,0,1 };
				float tr[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, tx,ty,tz,1 };
				float tmp1[16], tmp2[16], wvp[16];

				mat4Mul(tmp1, projMat, tr);
				mat4Mul(tmp2, tmp1, rx);
				mat4Mul(tmp1, tmp2, ry);
				mat4Mul(wvp,  tmp1, rz);

				SceUInt32 meshIdx = r7 % GPU_GRID_COUNT;
				SceUInt32 div     = s_gridDivisions[meshIdx];
				void *uniformBuf  = SCE_NULL;

				sceGxmSetVertexStream(context, 0, gridVerts[meshIdx]);
				sceGxmSetFrontDepthFunc(context, SCE_GXM_DEPTH_FUNC_LESS_EQUAL);
				sceGxmSetVertexProgram(context, vertProgs[r10 % GPU_SHADER_VARIANTS]);
				sceGxmSetFragmentProgram(context, fragProgs[prng % (GPU_SHADER_VARIANTS * 2)]);

				ret = sceGxmSetVertexTexture(context, 0, &textures[r9 & 0xFu]);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: sceGxmSetVertexTexture(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1017, ret);
					goto cleanup;
				}
				ret = sceGxmSetFragmentTexture(context, 0, &textures[r8 % GPU_TOTAL_TEX_COUNT]);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: sceGxmSetFragmentTexture(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1022, ret);
					goto cleanup;
				}
				ret = sceGxmReserveVertexDefaultUniformBuffer(context, &uniformBuf);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: sceGxmReserveVertexDefaultUniformBuffer(), ret=0x%08x\n",
					           "gpuTest/gpuTest.cpp", 1027, ret);
					goto cleanup;
				}
				ret = sceGxmSetUniformDataF(uniformBuf, wvpParam, 0, 16, wvp);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: sceGxmSetUniformDataF(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1032, ret);
					goto cleanup;
				}
				ret = sceGxmDraw(context, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16,
				                 gridIdxs[meshIdx], 6u * div * div);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: sceGxmDraw(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1037, ret);
					goto cleanup;
				}
			}

			ret = sceGxmEndScene(context, SCE_NULL, SCE_NULL);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceGxmEndScene(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1044, ret);
				goto cleanup;
			}

			sceGxmColorSurfaceInit(
				&dispSurface,
				SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
				SCE_GXM_COLOR_SURFACE_LINEAR,
				SCE_GXM_COLOR_SURFACE_SCALE_NONE,
				SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
				GPU_DISPLAY_WIDTH, GPU_DISPLAY_HEIGHT, GPU_DISPLAY_STRIDE,
				s_swapBufData[s_backBufIdx]);
			sceGxmPadHeartbeat(&dispSurface, s_swapSync[s_backBufIdx]);

			{
				DisplayCbData cb;
				cb.addr = s_swapBufData[s_backBufIdx];
				ret = sceGxmDisplayQueueAddEntry(s_swapSync[s_frontBufIdx], s_swapSync[s_backBufIdx], &cb);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: sceGxmDisplayQueueAddEntry(), ret=0x%08x\n",
					           "gpuTest/gpuTest.cpp", 1394, ret);
					pdDbgPrint("%s:%d: error: QueueFlip(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1049, ret);
					goto cleanup;
				}
			}
			s_frontBufIdx = s_backBufIdx;
			s_backBufIdx  = (s_backBufIdx + 1u) % GPU_SWAPCHAIN_COUNT;
			frameSeed++;
		}
	}

cleanup:
	sceGxmFinish(context);
	for (int i = 0; i < GPU_SHADER_VARIANTS * 2; ++i)
		if (fragProgs[i]) sceGxmShaderPatcherReleaseFragmentProgram(shaderPatcher, fragProgs[i]);
	for (int i = 0; i < GPU_SHADER_VARIANTS; ++i)
		if (vertProgs[i]) sceGxmShaderPatcherReleaseVertexProgram(shaderPatcher, vertProgs[i]);
	if (clearFragProg) sceGxmShaderPatcherReleaseFragmentProgram(shaderPatcher, clearFragProg);
	if (clearVertProg) sceGxmShaderPatcherReleaseVertexProgram(shaderPatcher, clearVertProg);

	for (int i = 0; i < GPU_GRID_COUNT; ++i) {
		graphicsFree(gridIdxUids[i]);
		graphicsFree(gridVertUids[i]);
	}
	graphicsFree(clearIdxUid);
	graphicsFree(clearVertUid);

	for (int i = 0; i < GPU_GXT_TEX_COUNT; ++i)
		graphicsFree(texUids[i]);
	for (int i = 0; i < GPU_PAL_TEX_COUNT; ++i) {
		graphicsFree(palDataUids[i]);
		graphicsFree(palUids[i]);
	}

	for (int i = 0; i < GPU_SHADER_VARIANTS; ++i) {
		if (fragIds[i]) sceGxmShaderPatcherUnregisterProgram(shaderPatcher, fragIds[i]);
		if (vertIds[i]) sceGxmShaderPatcherUnregisterProgram(shaderPatcher, vertIds[i]);
	}
	if (clearFragId) sceGxmShaderPatcherUnregisterProgram(shaderPatcher, clearFragId);
	if (clearVertId) sceGxmShaderPatcherUnregisterProgram(shaderPatcher, clearVertId);

	if (renderTarget) {
		SceUID rtUid = -1;
		sceGxmRenderTargetGetDriverMemBlock(renderTarget, &rtUid);
		sceGxmDestroyRenderTarget(renderTarget);
		if (rtUid >= 0) sceKernelFreeMemBlock(rtUid);
	}
	return ret;
}

} /* anonymous namespace */

extern "C" {

int gpuTest_setFinFlag(void)
{
	if (s_gpuMutex < 0) {
		pdDbgPrint("%s:%d: error: Mutex is not initialized...\n", "gpuTest/gpuTest.cpp", 293);
		return s_gpuMutex;
	}
	sceKernelLockMutex(s_gpuMutex, 1, SCE_NULL);
	s_gpuRunning = 0;
	sceKernelUnlockMutex(s_gpuMutex, 1);
	return 0;
}

int gpuTest_getFrameCount(SceUInt32 *outCount)
{
	if (s_gpuMutex < 0) {
		pdDbgPrint("%s:%d: error: Mutex is not initialized...\n", "gpuTest/gpuTest.cpp", 306);
		return s_gpuMutex;
	}
	sceKernelLockMutex(s_gpuMutex, 1, SCE_NULL);
	if (outCount != SCE_NULL)
		*outCount = s_frameCount;
	sceKernelUnlockMutex(s_gpuMutex, 1);
	return 0;
}

int gpuTest_main(SceUID mutexId, int dispEnable)
{
	SceGxmInitializeParams initParams;
	SceGxmContextParams ctxParams;
	SceGxmShaderPatcherParams patcherParams;
	SceGxmContext *context = SCE_NULL;
	SceGxmShaderPatcher *shaderPatcher = SCE_NULL;
	void *vdmRing = SCE_NULL, *vertRing = SCE_NULL, *fragRing = SCE_NULL, *fragUsseRing = SCE_NULL;
	void *patcherBuf = SCE_NULL, *patcherVertUsse = SCE_NULL, *patcherFragUsse = SCE_NULL;
	SceUID vdmUid = -1, vertUid = -1, fragUid = -1, fragUsseUid = -1;
	SceUID patcherBufUid = -1, patcherVertUsseUid = -1, patcherFragUsseUid = -1;
	SceUInt32 fragUsseOff = 0, patchVertUsseOff = 0, patchFragUsseOff = 0;
	int ret;

	s_displayEnable = dispEnable;
	s_gpuMutex      = mutexId;
	s_depthMemUid   = -1;

	for (int i = 0; i < GPU_SWAPCHAIN_COUNT; ++i) {
		s_swapBufUid[i]  = -1;
		s_swapBufData[i] = SCE_NULL;
		s_swapSync[i]    = SCE_NULL;
	}

	memset(&ctxParams, 0, sizeof(ctxParams));
	memset(&patcherParams, 0, sizeof(patcherParams));
	memset(&initParams, 0, sizeof(initParams));
	initParams.flags                        = 1;
	initParams.displayQueueMaxPendingCount  = 2;
	initParams.displayQueueCallback         = displayQueueCallback;
	initParams.displayQueueCallbackDataSize = sizeof(DisplayCbData);
	initParams.parameterBufferSize          = 0x2000000u;

	ret = sceGxmInitialize(&initParams);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmInitialize(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 374, ret);
		goto cleanup;
	}

	vdmRing      = graphicsAlloc(0x20000u,  4, SCE_GXM_MEMORY_ATTRIB_READ, &vdmUid);
	vertRing     = graphicsAlloc(0x200000u, 4, SCE_GXM_MEMORY_ATTRIB_READ, &vertUid);
	fragRing     = graphicsAlloc(0x80000u,  4, SCE_GXM_MEMORY_ATTRIB_READ, &fragUid);
	fragUsseRing = fragmentUsseAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x4000u, &fragUsseUid, &fragUsseOff);

	ctxParams.hostMem                       = malloc(0x800u);
	ctxParams.hostMemSize                   = 0x800u;
	ctxParams.vdmRingBufferMem              = vdmRing;
	ctxParams.vdmRingBufferMemSize          = 0x20000u;
	ctxParams.vertexRingBufferMem           = vertRing;
	ctxParams.vertexRingBufferMemSize       = 0x200000u;
	ctxParams.fragmentRingBufferMem         = fragRing;
	ctxParams.fragmentRingBufferMemSize     = 0x80000u;
	ctxParams.fragmentUsseRingBufferMem     = fragUsseRing;
	ctxParams.fragmentUsseRingBufferMemSize = 0x4000u;
	ctxParams.fragmentUsseRingBufferOffset  = fragUsseOff;

	ret = sceGxmCreateContext(&ctxParams, &context);
	if (ret < 0 || context == SCE_NULL) {
		pdDbgPrint("%s:%d: error: sceGxmCreateContext(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 414, ret);
		goto cleanup;
	}

	patcherBuf      = cdramAlloc(0x40000u, SCE_GXM_MEMORY_ATTRIB_RW, &patcherBufUid);
	patcherVertUsse = vertexUsseAlloc(0x40000u, &patcherVertUsseUid, &patchVertUsseOff);
	patcherFragUsse = fragmentUsseAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 0x80000u,
	                                    &patcherFragUsseUid, &patchFragUsseOff);

	patcherParams.hostAllocCallback   = patcherHostAlloc;
	patcherParams.hostFreeCallback    = patcherHostFree;
	patcherParams.bufferMem           = patcherBuf;
	patcherParams.bufferMemSize       = 0x10000u;
	patcherParams.vertexUsseMem       = patcherVertUsse;
	patcherParams.vertexUsseMemSize   = 0x10000u;
	patcherParams.vertexUsseOffset    = patchVertUsseOff;
	patcherParams.fragmentUsseMem     = patcherFragUsse;
	patcherParams.fragmentUsseMemSize = 0x80000u;
	patcherParams.fragmentUsseOffset  = patchFragUsseOff;

	ret = sceGxmShaderPatcherCreate(&patcherParams, &shaderPatcher);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceGxmShaderPatcherCreate(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 449, ret);
		goto cleanup;
	}

	for (int i = 0; i < GPU_SWAPCHAIN_COUNT; ++i) {
		s_swapBufData[i] = cdramAlloc(0x300000u, SCE_GXM_MEMORY_ATTRIB_RW, &s_swapBufUid[i]);
		if (s_swapBufData[i] == SCE_NULL) {
			ret = s_swapBufUid[i];
			pdDbgPrint("%s:%d: error: _createSwapChain(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 455, ret);
			goto cleanup;
		}
		ret = sceGxmSyncObjectCreate(&s_swapSync[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceGxmSyncObjectCreate(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 1305, ret);
			pdDbgPrint("%s:%d: error: _createSwapChain(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 455, ret);
			goto cleanup;
		}
	}
	s_backBufIdx  = 0;
	s_frontBufIdx = 0;

	{
		void *depthData = graphicsAlloc(8355840u, 16, SCE_GXM_MEMORY_ATTRIB_RW, &s_depthMemUid);
		sceGxmDepthStencilSurfaceInit(
			&s_depthSurface,
			SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
			SCE_GXM_DEPTH_STENCIL_SURFACE_TILED,
			0x780u, depthData, SCE_NULL);
	}

	ret = sceGxmMain(context, shaderPatcher);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceGxmMain(), ret=0x%08x\n", "gpuTest/gpuTest.cpp", 464, ret);

cleanup:
	graphicsFree(s_depthMemUid);
	if (shaderPatcher) sceGxmShaderPatcherDestroy(shaderPatcher);
	if (context)       sceGxmDestroyContext(context);
	sceGxmDisplayQueueFinish();
	for (int i = 0; i < GPU_SWAPCHAIN_COUNT; ++i) {
		if (s_swapSync[i]) sceGxmSyncObjectDestroy(s_swapSync[i]);
		graphicsFree(s_swapBufUid[i]);
	}
	fragmentUsseFree(patcherFragUsseUid);
	vertexUsseFree(patcherVertUsseUid);
	graphicsFree(patcherBufUid);
	fragmentUsseFree(fragUsseUid);
	graphicsFree(fragUid);
	graphicsFree(vertUid);
	graphicsFree(vdmUid);
	free(ctxParams.hostMem);
	sceGxmTerminate();
	return ret;
}

} /* extern "C" */
