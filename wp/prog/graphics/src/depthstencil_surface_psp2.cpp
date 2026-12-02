/*
 * Welcome Park GXM depth/stencil surface wrapper
 * (wp/prog/graphics/src/depthstencil_surface_psp2.cpp).
 */
#include "graphics_sys.h"

#include <cstring>

namespace wp {

DepthStencilSurfacePsp2::DepthStencilSurfacePsp2()
{
	std::memset(&mMem, 0, sizeof(mMem));
	mMem.uid = -1;
	std::memset(&mSurface, 0, sizeof(mSurface));
}

DepthStencilSurfacePsp2::~DepthStencilSurfacePsp2()
{
	destroy();
}

bool DepthStencilSurfacePsp2::create(uint32_t width, uint32_t height)
{
	destroy();
	uint32_t alignedW = (width + 31U) & ~31U;
	uint32_t alignedH = (height + 31U) & ~31U;
	uint32_t sampleCount = alignedW * alignedH;
	uint32_t strideInSamples = alignedW * 32U;

	if (!VrmAdmin::allocGpu(sampleCount * 4U, WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 3U, &mMem))
		return false;

	/* SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24 = 0x00000000, TILED = 0x00011000 */
	if (sceGxmDepthStencilSurfaceInit(&mSurface, 0x00000000U, 0x00011000U,
			strideInSamples, mMem.addr, NULL) < 0) {
		VrmAdmin::freeBlock(&mMem);
		return false;
	}
	return true;
}

void DepthStencilSurfacePsp2::destroy()
{
	VrmAdmin::freeBlock(&mMem);
	std::memset(&mSurface, 0, sizeof(mSurface));
}

} /* namespace wp */
