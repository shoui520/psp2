/*
 * Welcome Park ClearObj, RenderSystem, and 2D/3D scene renderer
 * (wp/prog/graphics/src/clear_obj.cpp).
 */
#include "graphics_sys.h"
#include "file_sys.h"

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
	: mInitialized(false)
{
	std::memset(mInstances, 0, sizeof(mInstances));
	std::memset(mLights, 0, sizeof(mLights));
}

RenderSystem::~RenderSystem()
{
	finalize();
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
	mPkContext.initialize(mDisplay.gxmContext(), mPatcher.handle());

	/* Load Welcome Park's compiled vertex & fragment .vsd shader packs if present */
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
	mPatcher.finalize();
	mDisplay.finalize();
	mInitialized = false;
}

void RenderSystem::beginFrame(float r, float g, float b, float a)
{
	if (!mInitialized)
		return;
	mClearObj.setColor(r, g, b, a);
	mClearObj.clearFramebuffer(mDisplay.backBuffer());
	mDisplay.beginScene();
}

static uint32_t alphaBlendAbgr(uint32_t dst, uint32_t src)
{
	uint32_t sa = (src >> 24) & 0xFFU;
	if (sa == 255U)
		return src;
	if (sa == 0U)
		return dst;
	uint32_t inv = 255U - sa;
	uint32_t r = (((src & 0xFFU) * sa) + ((dst & 0xFFU) * inv)) >> 8;
	uint32_t g = ((((src >> 8) & 0xFFU) * sa) + (((dst >> 8) & 0xFFU) * inv)) >> 8;
	uint32_t b = ((((src >> 16) & 0xFFU) * sa) + (((dst >> 16) & 0xFFU) * inv)) >> 8;
	return 0xFF000000U | (b << 16) | (g << 8) | r;
}

void RenderSystem::drawRect2D(float x, float y, float w, float h, uint32_t abgrColor)
{
	if (!mInitialized)
		return;
	SurfacePsp2 &back = mDisplay.backBuffer();
	uint32_t *fb = (uint32_t *)back.data();
	if (!fb)
		return;
	int x0 = (int)x;
	int y0 = (int)y;
	int x1 = (int)(x + w);
	int y1 = (int)(y + h);
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > (int)back.width()) x1 = (int)back.width();
	if (y1 > (int)back.height()) y1 = (int)back.height();
	uint32_t stride = back.stride();
	for (int py = y0; py < y1; ++py) {
		uint32_t *row = fb + (uint32_t)py * stride;
		for (int px = x0; px < x1; ++px)
			row[px] = alphaBlendAbgr(row[px], abgrColor);
	}
}

void RenderSystem::drawCircle2D(float cx, float cy, float radius, uint32_t abgrColor)
{
	if (!mInitialized || radius <= 0.0f)
		return;
	SurfacePsp2 &back = mDisplay.backBuffer();
	uint32_t *fb = (uint32_t *)back.data();
	if (!fb)
		return;
	int x0 = (int)(cx - radius);
	int y0 = (int)(cy - radius);
	int x1 = (int)(cx + radius);
	int y1 = (int)(cy + radius);
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 >= (int)back.width()) x1 = (int)back.width() - 1;
	if (y1 >= (int)back.height()) y1 = (int)back.height() - 1;
	float r2 = radius * radius;
	uint32_t stride = back.stride();
	for (int py = y0; py <= y1; ++py) {
		float dy = (float)py - cy;
		uint32_t *row = fb + (uint32_t)py * stride;
		for (int px = x0; px <= x1; ++px) {
			float dx = (float)px - cx;
			if (dx * dx + dy * dy <= r2)
				row[px] = alphaBlendAbgr(row[px], abgrColor);
		}
	}
}

void RenderSystem::drawLine2D(float x0, float y0, float x1, float y1, uint32_t abgrColor)
{
	if (!mInitialized)
		return;
	SurfacePsp2 &back = mDisplay.backBuffer();
	uint32_t *fb = (uint32_t *)back.data();
	if (!fb)
		return;
	float dx = x1 - x0;
	float dy = y1 - y0;
	float steps = std::fabs(dx) > std::fabs(dy) ? std::fabs(dx) : std::fabs(dy);
	if (steps < 1.0f) steps = 1.0f;
	float sx = dx / steps;
	float sy = dy / steps;
	float px = x0;
	float py = y0;
	uint32_t stride = back.stride();
	for (int i = 0; i <= (int)steps; ++i) {
		int ix = (int)px;
		int iy = (int)py;
		if (ix >= 0 && ix < (int)back.width() && iy >= 0 && iy < (int)back.height())
			fb[(uint32_t)iy * stride + (uint32_t)ix] = alphaBlendAbgr(fb[(uint32_t)iy * stride + (uint32_t)ix], abgrColor);
		px += sx;
		py += sy;
	}
}

void RenderSystem::drawTexture2D(const uint32_t *rgba, uint32_t tw, uint32_t th, float dx, float dy, float dw, float dh)
{
	if (!mInitialized || !rgba || tw == 0U || th == 0U || dw <= 0.0f || dh <= 0.0f)
		return;
	SurfacePsp2 &back = mDisplay.backBuffer();
	uint32_t *fb = (uint32_t *)back.data();
	if (!fb)
		return;
	int x0 = (int)dx;
	int y0 = (int)dy;
	int x1 = (int)(dx + dw);
	int y1 = (int)(dy + dh);
	int clipX0 = x0 < 0 ? 0 : x0;
	int clipY0 = y0 < 0 ? 0 : y0;
	int clipX1 = x1 > (int)back.width() ? (int)back.width() : x1;
	int clipY1 = y1 > (int)back.height() ? (int)back.height() : y1;
	uint32_t stride = back.stride();
	for (int py = clipY0; py < clipY1; ++py) {
		uint32_t ty = (uint32_t)(((float)(py - y0) / dh) * (float)th);
		if (ty >= th) ty = th - 1U;
		const uint32_t *texRow = rgba + ty * tw;
		uint32_t *dstRow = fb + (uint32_t)py * stride;
		for (int px = clipX0; px < clipX1; ++px) {
			uint32_t tx = (uint32_t)(((float)(px - x0) / dw) * (float)tw);
			if (tx >= tw) tx = tw - 1U;
			dstRow[px] = alphaBlendAbgr(dstRow[px], texRow[tx]);
		}
	}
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
			if (name) {
				std::strncpy(mInstances[i].name, name, sizeof(mInstances[i].name) - 1U);
			}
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
