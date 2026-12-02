/*
 * Welcome Park GXM color surface wrapper (wp/prog/graphics/src/surface_psp2.cpp).
 */
#include "graphics_sys.h"

#include <cstring>

namespace wp {

SurfacePsp2::SurfacePsp2()
	: mSyncObj(NULL), mWidth(0U), mHeight(0U), mStride(0U)
{
	std::memset(&mMem, 0, sizeof(mMem));
	mMem.uid = -1;
	std::memset(&mSurface, 0, sizeof(mSurface));
}

SurfacePsp2::~SurfacePsp2()
{
	destroy();
}

bool SurfacePsp2::create(uint32_t width, uint32_t height, uint32_t strideInPixels, uint32_t colorFormat)
{
	destroy();
	uint32_t bytes = strideInPixels * height * 4U;
	if (!VrmAdmin::allocGpu(bytes, WP_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 3U, &mMem))
		return false;
	std::memset(mMem.addr, 0, bytes);

	if (sceGxmColorSurfaceInit(&mSurface, colorFormat, 0U, 0U, 0U,
			width, height, strideInPixels, mMem.addr) < 0) {
		VrmAdmin::freeBlock(&mMem);
		return false;
	}
	if (sceGxmSyncObjectCreate(&mSyncObj) < 0) {
		VrmAdmin::freeBlock(&mMem);
		return false;
	}

	mWidth = width;
	mHeight = height;
	mStride = strideInPixels;
	return true;
}

void SurfacePsp2::destroy()
{
	if (mSyncObj) {
		sceGxmSyncObjectDestroy(mSyncObj);
		mSyncObj = NULL;
	}
	VrmAdmin::freeBlock(&mMem);
	mWidth = 0U;
	mHeight = 0U;
	mStride = 0U;
}

} /* namespace wp */
