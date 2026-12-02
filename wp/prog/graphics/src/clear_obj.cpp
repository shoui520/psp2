/*
 * Welcome Park ClearObj, RenderSystem, and hardware GXM shader renderer
 * (wp/prog/graphics/src/clear_obj.cpp).
 *
 * Registers all 24 compiled embedded Welcome Park core GXP shaders via
 * SceGxmShaderPatcher and renders screen clears, 2D colored geometry, and
 * textured quads through real SGX543 vertex/fragment GXM programs.
 */
#include "graphics_sys.h"
#include "file_sys.h"
#include "wp_core_shaders.h"

#include <cmath>
#include <cstring>

namespace wp {

static RenderSystem sRenderSystem;

ClearObj::ClearObj()
{
	mColor[0] = 0.08f;
	mColor[1] = 0.14f;
	mColor[2] = 0.24f;
	mColor[3] = 1.0f;
}

void ClearObj::setColor(float r, float g, float b, float a)
{
	mColor[0] = r;
	mColor[1] = g;
	mColor[2] = b;
	mColor[3] = a;
}

static uint32_t packAbgr(float r, float g, float b, float a)
{
	uint32_t cr = (uint32_t)(r < 0.0f ? 0.0f : (r > 1.0f ? 255.0f : r * 255.0f));
	uint32_t cg = (uint32_t)(g < 0.0f ? 0.0f : (g > 1.0f ? 255.0f : g * 255.0f));
	uint32_t cb = (uint32_t)(b < 0.0f ? 0.0f : (b > 1.0f ? 255.0f : b * 255.0f));
	uint32_t ca = (uint32_t)(a < 0.0f ? 0.0f : (a > 1.0f ? 255.0f : a * 255.0f));
	return (ca << 24) | (cb << 16) | (cg << 8) | cr;
}

static void unpackAbgr(uint32_t abgr, float &r, float &g, float &b, float &a)
{
	r = (float)(abgr & 0xFFU) * (1.0f / 255.0f);
	g = (float)((abgr >> 8) & 0xFFU) * (1.0f / 255.0f);
	b = (float)((abgr >> 16) & 0xFFU) * (1.0f / 255.0f);
	a = (float)((abgr >> 24) & 0xFFU) * (1.0f / 255.0f);
}

void ClearObj::clearFramebuffer(SurfacePsp2 &target) const
{
	uint32_t *pixels = (uint32_t *)target.data();
	if (!pixels)
		return;
	uint32_t fill = packAbgr(mColor[0], mColor[1], mColor[2], mColor[3]);
	uint32_t total = target.stride() * target.height();
	for (uint32_t i = 0U; i < total; ++i)
		pixels[i] = fill;
}

RenderSystem::RenderSystem()
	: mColor2DVertProg(NULL), mColor2DFragProg(NULL),
	  mTex2DVertProg(NULL), mTex2DFragProg(NULL),
	  mVideo2DVertProg(NULL), mVideo2DFragProg(NULL),
	  mDynVertCursor(0U), mDynIdxCursor(0U),
	  mGpuPipelinesReady(false), mInitialized(false)
{
	std::memset(mInstances, 0, sizeof(mInstances));
	std::memset(mLights, 0, sizeof(mLights));
	std::memset(mCoreProgramIds, 0, sizeof(mCoreProgramIds));
	std::memset(&mDynVertBuf, 0, sizeof(mDynVertBuf)); mDynVertBuf.uid = -1;
	std::memset(&mDynIdxBuf, 0, sizeof(mDynIdxBuf)); mDynIdxBuf.uid = -1;
}

RenderSystem::~RenderSystem()
{
	finalize();
}

bool RenderSystem::initCoreGpuPipelines()
{
	SceGxmShaderPatcher *patcher = mPatcher.handle();
	if (!patcher)
		return false;

	/* Register all 24 compiled embedded core GXP programs */
	uint32_t count = WpCore_shader_count < kMaxCoreShaders ? WpCore_shader_count : kMaxCoreShaders;
	for (uint32_t i = 0U; i < count; ++i) {
		const SceGxmProgram *prog = (const SceGxmProgram *)WpCore_shaders[i].gxpData;
		if (prog && sceGxmProgramCheck(prog) >= 0)
			sceGxmShaderPatcherRegisterProgram(patcher, prog, &mCoreProgramIds[i]);
	}

	/* Allocate GPU-mapped dynamic vertex and index buffers for batched 2D/UI draws */
	if (!VrmAdmin::allocGpu(kDynVertCap * sizeof(GpuVertex2D), WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 1U, &mDynVertBuf) ||
	    !VrmAdmin::allocGpu(kDynIdxCap * sizeof(uint16_t), WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 1U, &mDynIdxBuf)) {
		return false;
	}

	/* Standard alpha blend state (SRC_ALPHA, ONE_MINUS_SRC_ALPHA) */
	WpGxmBlendInfo blend;
	std::memset(&blend, 0, sizeof(blend));
	blend.colorMask = 0x0FU; /* ALL */
	blend.colorFunc = 1U;    /* ADD */
	blend.alphaFunc = 1U;    /* ADD */
	blend.colorSrc = 4U;     /* SRC_ALPHA */
	blend.colorDst = 5U;     /* ONE_MINUS_SRC_ALPHA */
	blend.alphaSrc = 1U;     /* ONE */
	blend.alphaDst = 5U;     /* ONE_MINUS_SRC_ALPHA */

	/* Pipeline 1: 2D colored geometry (core[07] vp_2d_vcol + core[08] fp_vcol) */
	if (mCoreProgramIds[7] && mCoreProgramIds[8]) {
		const SceGxmProgram *vp = sceGxmShaderPatcherGetProgramFromId(mCoreProgramIds[7]);
		const SceGxmProgramParameter *pVert = sceGxmProgramFindParameterByName(vp, "vert");
		const SceGxmProgramParameter *pCol = sceGxmProgramFindParameterByName(vp, "col");
		if (pVert && pCol) {
			WpGxmVertexAttribute attrs[2];
			attrs[0].streamIndex = 0U; attrs[0].offset = 0U;  attrs[0].format = 10U; /* F32 */
			attrs[0].componentCount = 4U; attrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pVert);
			attrs[1].streamIndex = 0U; attrs[1].offset = 16U; attrs[1].format = 10U;
			attrs[1].componentCount = 4U; attrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pCol);
			WpGxmVertexStream stream = { (uint16_t)sizeof(GpuVertex2D), 0U };
			sceGxmShaderPatcherCreateVertexProgram(patcher, mCoreProgramIds[7], attrs, 2U, &stream, 1U, &mColor2DVertProg);
			sceGxmShaderPatcherCreateFragmentProgram(patcher, mCoreProgramIds[8], 0U, 0U, &blend, vp, &mColor2DFragProg);
		}
	}

	/* Pipeline 2: 2D textured + colored sprites (core[16] vp_2d_tex_vcol + core[09] fp_tex_mod) */
	if (mCoreProgramIds[16] && mCoreProgramIds[9]) {
		const SceGxmProgram *vp = sceGxmShaderPatcherGetProgramFromId(mCoreProgramIds[16]);
		const SceGxmProgramParameter *pVert = sceGxmProgramFindParameterByName(vp, "vert");
		const SceGxmProgramParameter *pCol = sceGxmProgramFindParameterByName(vp, "col");
		const SceGxmProgramParameter *pSt = sceGxmProgramFindParameterByName(vp, "st");
		if (pVert && pCol && pSt) {
			WpGxmVertexAttribute attrs[3];
			attrs[0].streamIndex = 0U; attrs[0].offset = 0U;  attrs[0].format = 10U;
			attrs[0].componentCount = 4U; attrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pVert);
			attrs[1].streamIndex = 0U; attrs[1].offset = 16U; attrs[1].format = 10U;
			attrs[1].componentCount = 4U; attrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pCol);
			attrs[2].streamIndex = 0U; attrs[2].offset = 32U; attrs[2].format = 10U;
			attrs[2].componentCount = 4U; attrs[2].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pSt);
			WpGxmVertexStream stream = { (uint16_t)sizeof(GpuVertex2D), 0U };
			sceGxmShaderPatcherCreateVertexProgram(patcher, mCoreProgramIds[16], attrs, 3U, &stream, 1U, &mTex2DVertProg);
			sceGxmShaderPatcherCreateFragmentProgram(patcher, mCoreProgramIds[9], 0U, 0U, &blend, vp, &mTex2DFragProg);
		}
	}

	/* Pipeline 3: 2D AVPlayer YVU420P2 video quad (core[20] vp_2d_video + core[12] fp_tex_copy) */
	if (mCoreProgramIds[20] && mCoreProgramIds[12]) {
		const SceGxmProgram *vp = sceGxmShaderPatcherGetProgramFromId(mCoreProgramIds[20]);
		const SceGxmProgramParameter *pVert = sceGxmProgramFindParameterByName(vp, "vert");
		const SceGxmProgramParameter *pSt0 = sceGxmProgramFindParameterByName(vp, "st0");
		if (pVert && pSt0) {
			WpGxmVertexAttribute attrs[2];
			attrs[0].streamIndex = 0U; attrs[0].offset = 0U;  attrs[0].format = 10U;
			attrs[0].componentCount = 4U; attrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pVert);
			attrs[1].streamIndex = 0U; attrs[1].offset = 32U; attrs[1].format = 10U;
			attrs[1].componentCount = 4U; attrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pSt0);
			WpGxmVertexStream stream = { (uint16_t)sizeof(GpuVertex2D), 0U };
			sceGxmShaderPatcherCreateVertexProgram(patcher, mCoreProgramIds[20], attrs, 2U, &stream, 1U, &mVideo2DVertProg);
			sceGxmShaderPatcherCreateFragmentProgram(patcher, mCoreProgramIds[12], 0U, 0U, NULL, vp, &mVideo2DFragProg);
		}
	}

	mGpuPipelinesReady = (mColor2DVertProg != NULL && mColor2DFragProg != NULL);
	return mGpuPipelinesReady;
}

void RenderSystem::destroyCoreGpuPipelines()
{
	SceGxmShaderPatcher *patcher = mPatcher.handle();
	if (patcher) {
		if (mColor2DVertProg) { sceGxmShaderPatcherReleaseVertexProgram(patcher, mColor2DVertProg); mColor2DVertProg = NULL; }
		if (mColor2DFragProg) { sceGxmShaderPatcherReleaseFragmentProgram(patcher, mColor2DFragProg); mColor2DFragProg = NULL; }
		if (mTex2DVertProg)   { sceGxmShaderPatcherReleaseVertexProgram(patcher, mTex2DVertProg); mTex2DVertProg = NULL; }
		if (mTex2DFragProg)   { sceGxmShaderPatcherReleaseFragmentProgram(patcher, mTex2DFragProg); mTex2DFragProg = NULL; }
		if (mVideo2DVertProg) { sceGxmShaderPatcherReleaseVertexProgram(patcher, mVideo2DVertProg); mVideo2DVertProg = NULL; }
		if (mVideo2DFragProg) { sceGxmShaderPatcherReleaseFragmentProgram(patcher, mVideo2DFragProg); mVideo2DFragProg = NULL; }
		for (uint32_t i = 0U; i < kMaxCoreShaders; ++i) {
			if (mCoreProgramIds[i]) {
				sceGxmShaderPatcherUnregisterProgram(patcher, mCoreProgramIds[i]);
				mCoreProgramIds[i] = NULL;
			}
		}
	}
	mScratchTex.destroy();
	VrmAdmin::freeBlock(&mDynIdxBuf);
	VrmAdmin::freeBlock(&mDynVertBuf);
	mGpuPipelinesReady = false;
}

SceGxmShaderPatcherId RenderSystem::coreShaderId(uint32_t index) const
{
	if (index >= kMaxCoreShaders)
		return NULL;
	return mCoreProgramIds[index];
}

bool RenderSystem::initialize()
{
	if (mInitialized)
		return true;
	if (!mDisplay.initialize())
		return false;
	if (!mPatcher.initialize()) {
		mDisplay.finalize();
		return false;
	}

	initCoreGpuPipelines();
	mPkContext.initialize(mDisplay.gxmContext(), mPatcher.handle());

	/* Load Welcome Park's compiled vertex & fragment .vsd shader packs */
	FileBuffer vsdBuf;
	if (getFileSys().loadFile("shader/vsd/irh_surface_v.psp2.vsd", vsdBuf))
		mPatcher.loadVsdArchive(vsdBuf.data, vsdBuf.size, true);
	if (getFileSys().loadFile("shader/vsd/irh_surface_f.psp2.vsd", vsdBuf))
		mPatcher.loadVsdArchive(vsdBuf.data, vsdBuf.size, false);

	mInitialized = true;
	return true;
}

void RenderSystem::finalize()
{
	if (!mInitialized)
		return;
	mDisplay.waitIdle();
	mPkContext.shutdown();
	destroyCoreGpuPipelines();
	mPatcher.finalize();
	mDisplay.finalize();
	mInitialized = false;
}

void RenderSystem::submitColoredQuadNdc(float x0, float y0, float x1, float y1, uint32_t abgrColor)
{
	if (!mGpuPipelinesReady || !mDynVertBuf.addr || !mDynIdxBuf.addr)
		return;
	if (mDynVertCursor + 4U > kDynVertCap || mDynIdxCursor + 6U > kDynIdxCap)
		return;

	float r, g, b, a;
	unpackAbgr(abgrColor, r, g, b, a);
	GpuVertex2D *verts = (GpuVertex2D *)mDynVertBuf.addr + mDynVertCursor;
	uint16_t *idxs = (uint16_t *)mDynIdxBuf.addr + mDynIdxCursor;

	verts[0].x = x0; verts[0].y = y0; verts[0].z = 0.5f; verts[0].w = 1.0f;
	verts[0].r = r;  verts[0].g = g;  verts[0].b = b;    verts[0].a = a;
	verts[0].u = 0.0f; verts[0].v = 0.0f; verts[0].pad0 = 0.0f; verts[0].pad1 = 0.0f;

	verts[1].x = x1; verts[1].y = y0; verts[1].z = 0.5f; verts[1].w = 1.0f;
	verts[1].r = r;  verts[1].g = g;  verts[1].b = b;    verts[1].a = a;
	verts[1].u = 1.0f; verts[1].v = 0.0f; verts[1].pad0 = 0.0f; verts[1].pad1 = 0.0f;

	verts[2].x = x0; verts[2].y = y1; verts[2].z = 0.5f; verts[2].w = 1.0f;
	verts[2].r = r;  verts[2].g = g;  verts[2].b = b;    verts[2].a = a;
	verts[2].u = 0.0f; verts[2].v = 1.0f; verts[2].pad0 = 0.0f; verts[2].pad1 = 0.0f;

	verts[3].x = x1; verts[3].y = y1; verts[3].z = 0.5f; verts[3].w = 1.0f;
	verts[3].r = r;  verts[3].g = g;  verts[3].b = b;    verts[3].a = a;
	verts[3].u = 1.0f; verts[3].v = 1.0f; verts[3].pad0 = 0.0f; verts[3].pad1 = 0.0f;

	idxs[0] = 0U; idxs[1] = 1U; idxs[2] = 2U;
	idxs[3] = 2U; idxs[4] = 1U; idxs[5] = 3U;

	SceGxmContext *ctx = mDisplay.gxmContext();
	sceGxmSetVertexProgram(ctx, mColor2DVertProg);
	sceGxmSetFragmentProgram(ctx, mColor2DFragProg);
	sceGxmSetVertexStream(ctx, 0U, verts);
	sceGxmDraw(ctx, 0U, 0U, idxs, 6U);

	mDynVertCursor += 4U;
	mDynIdxCursor += 6U;
}

void RenderSystem::beginFrame(float r, float g, float b, float a)
{
	if (!mInitialized)
		return;
	mDynVertCursor = 0U;
	mDynIdxCursor = 0U;
	mClearObj.setColor(r, g, b, a);
	mDisplay.beginScene();

	SceGxmContext *ctx = mDisplay.gxmContext();
	sceGxmSetViewport(ctx, 480.0f, 480.0f, 272.0f, -272.0f, 0.5f, 0.5f);
	sceGxmSetCullMode(ctx, 0U); /* NONE */
	sceGxmSetFrontDepthFunc(ctx, 7U); /* ALWAYS */
	sceGxmSetFrontDepthWriteEnable(ctx, 0U);

	/* Fullscreen hardware GXM clear quad using compiled core[07]+core[08] shaders */
	submitColoredQuadNdc(-1.0f, 1.0f, 1.0f, -1.0f, packAbgr(r, g, b, a));
}

void RenderSystem::drawRect2D(float x, float y, float w, float h, uint32_t abgrColor)
{
	if (!mInitialized || w <= 0.0f || h <= 0.0f)
		return;
	float x0 = (x / 480.0f) - 1.0f;
	float x1 = ((x + w) / 480.0f) - 1.0f;
	float y0 = 1.0f - (y / 272.0f);
	float y1 = 1.0f - ((y + h) / 272.0f);
	submitColoredQuadNdc(x0, y0, x1, y1, abgrColor);
}

void RenderSystem::drawCircle2D(float cx, float cy, float radius, uint32_t abgrColor)
{
	if (!mInitialized || !mGpuPipelinesReady || radius <= 0.0f)
		return;
	const uint32_t kSegs = 24U;
	if (mDynVertCursor + kSegs + 1U > kDynVertCap || mDynIdxCursor + kSegs * 3U > kDynIdxCap)
		return;

	float r, g, b, a;
	unpackAbgr(abgrColor, r, g, b, a);
	GpuVertex2D *verts = (GpuVertex2D *)mDynVertBuf.addr + mDynVertCursor;
	uint16_t *idxs = (uint16_t *)mDynIdxBuf.addr + mDynIdxCursor;

	verts[0].x = (cx / 480.0f) - 1.0f;
	verts[0].y = 1.0f - (cy / 272.0f);
	verts[0].z = 0.5f; verts[0].w = 1.0f;
	verts[0].r = r; verts[0].g = g; verts[0].b = b; verts[0].a = a;
	verts[0].u = 0.5f; verts[0].v = 0.5f; verts[0].pad0 = 0.0f; verts[0].pad1 = 0.0f;

	for (uint32_t i = 0U; i < kSegs; ++i) {
		float ang = (float)i * (6.2831853f / (float)kSegs);
		float px = cx + std::cos(ang) * radius;
		float py = cy + std::sin(ang) * radius;
		verts[i + 1U].x = (px / 480.0f) - 1.0f;
		verts[i + 1U].y = 1.0f - (py / 272.0f);
		verts[i + 1U].z = 0.5f; verts[i + 1U].w = 1.0f;
		verts[i + 1U].r = r; verts[i + 1U].g = g; verts[i + 1U].b = b; verts[i + 1U].a = a;
		verts[i + 1U].u = 0.5f; verts[i + 1U].v = 0.5f; verts[i + 1U].pad0 = 0.0f; verts[i + 1U].pad1 = 0.0f;

		idxs[i * 3U + 0U] = 0U;
		idxs[i * 3U + 1U] = (uint16_t)(i + 1U);
		idxs[i * 3U + 2U] = (uint16_t)(((i + 1U) % kSegs) + 1U);
	}

	SceGxmContext *ctx = mDisplay.gxmContext();
	sceGxmSetVertexProgram(ctx, mColor2DVertProg);
	sceGxmSetFragmentProgram(ctx, mColor2DFragProg);
	sceGxmSetVertexStream(ctx, 0U, verts);
	sceGxmDraw(ctx, 0U, 0U, idxs, kSegs * 3U);

	mDynVertCursor += kSegs + 1U;
	mDynIdxCursor += kSegs * 3U;
}

void RenderSystem::drawLine2D(float x0, float y0, float x1, float y1, uint32_t abgrColor)
{
	if (!mInitialized || !mGpuPipelinesReady)
		return;
	float dx = x1 - x0;
	float dy = y1 - y0;
	float len = std::sqrt(dx * dx + dy * dy);
	if (len < 0.5f)
		return;
	float nx = (-dy / len) * 2.0f;
	float ny = (dx / len) * 2.0f;

	if (mDynVertCursor + 4U > kDynVertCap || mDynIdxCursor + 6U > kDynIdxCap)
		return;
	float r, g, b, a;
	unpackAbgr(abgrColor, r, g, b, a);
	GpuVertex2D *verts = (GpuVertex2D *)mDynVertBuf.addr + mDynVertCursor;
	uint16_t *idxs = (uint16_t *)mDynIdxBuf.addr + mDynIdxCursor;

	float pts[4][2] = {
		{ x0 + nx, y0 + ny }, { x1 + nx, y1 + ny },
		{ x0 - nx, y0 - ny }, { x1 - nx, y1 - ny }
	};
	for (int i = 0; i < 4; ++i) {
		verts[i].x = (pts[i][0] / 480.0f) - 1.0f;
		verts[i].y = 1.0f - (pts[i][1] / 272.0f);
		verts[i].z = 0.5f; verts[i].w = 1.0f;
		verts[i].r = r; verts[i].g = g; verts[i].b = b; verts[i].a = a;
		verts[i].u = 0.0f; verts[i].v = 0.0f; verts[i].pad0 = 0.0f; verts[i].pad1 = 0.0f;
	}
	idxs[0] = 0U; idxs[1] = 1U; idxs[2] = 2U;
	idxs[3] = 2U; idxs[4] = 1U; idxs[5] = 3U;

	SceGxmContext *ctx = mDisplay.gxmContext();
	sceGxmSetVertexProgram(ctx, mColor2DVertProg);
	sceGxmSetFragmentProgram(ctx, mColor2DFragProg);
	sceGxmSetVertexStream(ctx, 0U, verts);
	sceGxmDraw(ctx, 0U, 0U, idxs, 6U);

	mDynVertCursor += 4U;
	mDynIdxCursor += 6U;
}

void RenderSystem::drawTexture2D(const uint32_t *rgba, uint32_t tw, uint32_t th, float dx, float dy, float dw, float dh)
{
	if (!mInitialized || !mTex2DVertProg || !mTex2DFragProg || !rgba || tw == 0U || th == 0U || dw <= 0.0f || dh <= 0.0f)
		return;
	if (mDynVertCursor + 4U > kDynVertCap || mDynIdxCursor + 6U > kDynIdxCap)
		return;

	if (!mScratchTex.valid || mScratchTex.width != tw || mScratchTex.height != th) {
		mScratchTex.createFromRgba(rgba, tw, th);
	} else if (mScratchTex.texels) {
		uint32_t stridePx = (tw + 7U) & ~7U;
		uint8_t *dst = (uint8_t *)mScratchTex.texels;
		const uint8_t *src = (const uint8_t *)rgba;
		for (uint32_t y = 0U; y < th; ++y)
			std::memcpy(dst + y * stridePx * 4U, src + y * tw * 4U, tw * 4U);
	}
	if (!mScratchTex.valid)
		return;

	float x0 = (dx / 480.0f) - 1.0f;
	float x1 = ((dx + dw) / 480.0f) - 1.0f;
	float y0 = 1.0f - (dy / 272.0f);
	float y1 = 1.0f - ((dy + dh) / 272.0f);

	GpuVertex2D *verts = (GpuVertex2D *)mDynVertBuf.addr + mDynVertCursor;
	uint16_t *idxs = (uint16_t *)mDynIdxBuf.addr + mDynIdxCursor;
	float coords[4][4] = {
		{ x0, y0, 0.0f, 0.0f }, { x1, y0, 1.0f, 0.0f },
		{ x0, y1, 0.0f, 1.0f }, { x1, y1, 1.0f, 1.0f }
	};
	for (int i = 0; i < 4; ++i) {
		verts[i].x = coords[i][0]; verts[i].y = coords[i][1]; verts[i].z = 0.5f; verts[i].w = 1.0f;
		verts[i].r = 1.0f; verts[i].g = 1.0f; verts[i].b = 1.0f; verts[i].a = 1.0f;
		verts[i].u = coords[i][2]; verts[i].v = coords[i][3]; verts[i].pad0 = 0.0f; verts[i].pad1 = 0.0f;
	}
	idxs[0] = 0U; idxs[1] = 1U; idxs[2] = 2U;
	idxs[3] = 2U; idxs[4] = 1U; idxs[5] = 3U;

	SceGxmContext *ctx = mDisplay.gxmContext();
	sceGxmSetVertexProgram(ctx, mTex2DVertProg);
	sceGxmSetFragmentProgram(ctx, mTex2DFragProg);
	sceGxmSetFragmentTexture(ctx, 0U, &mScratchTex.gxmTex);
	sceGxmSetVertexStream(ctx, 0U, verts);
	sceGxmDraw(ctx, 0U, 0U, idxs, 6U);

	mDynVertCursor += 4U;
	mDynIdxCursor += 6U;
}

void RenderSystem::endFrame()
{
	if (!mInitialized)
		return;
	mDisplay.endSceneAndSwap();
}

int32_t RenderSystem::addInstance(const char *name, uint32_t layer)
{
	for (uint32_t i = 0U; i < kMaxInstances; ++i) {
		if (!mInstances[i].active) {
			std::memset(&mInstances[i], 0, sizeof(mInstances[i]));
			if (name)
				std::strncpy(mInstances[i].name, name, sizeof(mInstances[i].name) - 1U);
			mInstances[i].transform = Pk::Mat4::identity();
			mInstances[i].colorTint.x = 1.0f;
			mInstances[i].colorTint.y = 1.0f;
			mInstances[i].colorTint.z = 1.0f;
			mInstances[i].colorTint.w = 1.0f;
			mInstances[i].layer = layer;
			mInstances[i].visible = true;
			mInstances[i].active = true;
			return (int32_t)i;
		}
	}
	return -1;
}

void RenderSystem::removeInstance(int32_t handle)
{
	if (handle >= 0 && (uint32_t)handle < kMaxInstances)
		mInstances[handle].active = false;
}

RenderModelInstance *RenderSystem::instance(int32_t handle)
{
	if (handle >= 0 && (uint32_t)handle < kMaxInstances && mInstances[handle].active)
		return &mInstances[handle];
	return NULL;
}

int32_t RenderSystem::addLight(const RenderLightInstance &light)
{
	for (uint32_t i = 0U; i < kMaxLights; ++i) {
		if (!mLights[i].active) {
			mLights[i] = light;
			mLights[i].active = true;
			return (int32_t)i;
		}
	}
	return -1;
}

void RenderSystem::removeLight(int32_t handle)
{
	if (handle >= 0 && (uint32_t)handle < kMaxLights)
		mLights[handle].active = false;
}

RenderSystem &getRenderSystem()
{
	return sRenderSystem;
}

} /* namespace wp */
