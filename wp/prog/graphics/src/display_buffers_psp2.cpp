/*
 * Welcome Park triple-buffered GXM display queue & context manager
 * (wp/prog/graphics/src/display_buffers_psp2.cpp).
 */
#include "graphics_sys.h"

#include <cstdlib>
#include <cstring>

namespace wp {

struct DisplayCallbackData {
	void *addr;
};

DisplayBuffersPsp2::DisplayBuffersPsp2()
	: mGxmContext(NULL), mRenderTarget(NULL),
	  mBackBufferIdx(0U), mFrontBufferIdx(0U), mInitialized(false)
{
	std::memset(&mHostMem, 0, sizeof(mHostMem)); mHostMem.uid = -1;
	std::memset(&mVdmRing, 0, sizeof(mVdmRing)); mVdmRing.uid = -1;
	std::memset(&mVertexRing, 0, sizeof(mVertexRing)); mVertexRing.uid = -1;
	std::memset(&mFragmentRing, 0, sizeof(mFragmentRing)); mFragmentRing.uid = -1;
	std::memset(&mFragmentUsseRing, 0, sizeof(mFragmentUsseRing)); mFragmentUsseRing.uid = -1;
}

DisplayBuffersPsp2::~DisplayBuffersPsp2()
{
	finalize();
}

void DisplayBuffersPsp2::displayCallback(const void *callbackData)
{
	const DisplayCallbackData *cb = (const DisplayCallbackData *)callbackData;
	WpDisplayFrameBuf fb;
	std::memset(&fb, 0, sizeof(fb));
	fb.size = sizeof(fb);
	fb.base = cb->addr;
	fb.pitch = WP_DISPLAY_STRIDE;
	fb.pixelformat = 0U; /* SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 */
	fb.width = WP_DISPLAY_WIDTH;
	fb.height = WP_DISPLAY_HEIGHT;
	sceDisplaySetFrameBuf(&fb, 1); /* NEXTFRAME */
	sceDisplayWaitVblankStartMulti(1U);
}

bool DisplayBuffersPsp2::initialize()
{
	if (mInitialized)
		return true;

	WpGxmInitializeParams initParams;
	std::memset(&initParams, 0, sizeof(initParams));
	initParams.flags = 0U;
	initParams.displayQueueMaxPendingCount = kBufferCount - 1U;
	initParams.displayQueueCallback = displayCallback;
	initParams.displayQueueCallbackDataSize = sizeof(DisplayCallbackData);
	initParams.parameterBufferSize = 16U * 1024U * 1024U;

	if (sceGxmInitialize(&initParams) < 0)
		return false;

	mHostMem.addr = std::malloc(256U * 1024U);
	mHostMem.size = 256U * 1024U;
	if (!mHostMem.addr) {
		finalize();
		return false;
	}

	if (!VrmAdmin::allocGpu(128U * 1024U, WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 1U, &mVdmRing) ||
	    !VrmAdmin::allocGpu(2U * 1024U * 1024U, WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 1U, &mVertexRing) ||
	    !VrmAdmin::allocGpu(512U * 1024U, WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 1U, &mFragmentRing) ||
	    !VrmAdmin::allocFragmentUsse(64U * 1024U, &mFragmentUsseRing)) {
		finalize();
		return false;
	}

	WpGxmContextParams ctxParams;
	std::memset(&ctxParams, 0, sizeof(ctxParams));
	ctxParams.hostMem = mHostMem.addr;
	ctxParams.hostMemSize = mHostMem.size;
	ctxParams.vdmRingBufferMem = mVdmRing.addr;
	ctxParams.vdmRingBufferMemSize = mVdmRing.size;
	ctxParams.vertexRingBufferMem = mVertexRing.addr;
	ctxParams.vertexRingBufferMemSize = mVertexRing.size;
	ctxParams.fragmentRingBufferMem = mFragmentRing.addr;
	ctxParams.fragmentRingBufferMemSize = mFragmentRing.size;
	ctxParams.fragmentUsseRingBufferMem = mFragmentUsseRing.addr;
	ctxParams.fragmentUsseRingBufferMemSize = mFragmentUsseRing.size;
	ctxParams.fragmentUsseRingBufferOffset = mFragmentUsseRing.usseOffset;

	if (sceGxmCreateContext(&ctxParams, &mGxmContext) < 0) {
		finalize();
		return false;
	}

	WpGxmRenderTargetParams rtParams;
	std::memset(&rtParams, 0, sizeof(rtParams));
	rtParams.width = WP_DISPLAY_WIDTH;
	rtParams.height = WP_DISPLAY_HEIGHT;
	rtParams.scenesPerFrame = 1U;
	rtParams.multisampleMode = 0U;
	rtParams.driverMemBlock = -1;
	if (sceGxmCreateRenderTarget(&rtParams, &mRenderTarget) < 0) {
		finalize();
		return false;
	}

	for (uint32_t i = 0U; i < kBufferCount; ++i) {
		if (!mColorBuffers[i].create(WP_DISPLAY_WIDTH, WP_DISPLAY_HEIGHT, WP_DISPLAY_STRIDE, 0U)) {
			finalize();
			return false;
		}
	}
	if (!mDepthBuffer.create(WP_DISPLAY_WIDTH, WP_DISPLAY_HEIGHT)) {
		finalize();
		return false;
	}

	mBackBufferIdx = 0U;
	mFrontBufferIdx = kBufferCount - 1U;
	mInitialized = true;
	return true;
}

void DisplayBuffersPsp2::finalize()
{
	if (mGxmContext) {
		sceGxmFinish(mGxmContext);
		sceGxmDestroyContext(mGxmContext);
		mGxmContext = NULL;
	}
	if (mRenderTarget) {
		sceGxmDestroyRenderTarget(mRenderTarget);
		mRenderTarget = NULL;
	}
	for (uint32_t i = 0U; i < kBufferCount; ++i)
		mColorBuffers[i].destroy();
	mDepthBuffer.destroy();
	VrmAdmin::freeBlock(&mFragmentUsseRing);
	VrmAdmin::freeBlock(&mFragmentRing);
	VrmAdmin::freeBlock(&mVertexRing);
	VrmAdmin::freeBlock(&mVdmRing);
	if (mHostMem.addr) {
		std::free(mHostMem.addr);
		mHostMem.addr = NULL;
	}
	if (mInitialized) {
		sceGxmTerminate();
		mInitialized = false;
	}
}

bool DisplayBuffersPsp2::beginScene()
{
	if (!mInitialized)
		return false;
	SurfacePsp2 &back = mColorBuffers[mBackBufferIdx];
	return sceGxmBeginScene(mGxmContext, 0U, mRenderTarget, NULL, NULL,
		back.syncObject(), &back.gxmSurface(), &mDepthBuffer.gxmSurface()) >= 0;
}

void DisplayBuffersPsp2::endSceneAndSwap()
{
	if (!mInitialized)
		return;
	SurfacePsp2 &back = mColorBuffers[mBackBufferIdx];
	SurfacePsp2 &front = mColorBuffers[mFrontBufferIdx];

	sceGxmEndScene(mGxmContext, NULL, NULL);
	sceGxmPadHeartbeat(&back.gxmSurface(), back.syncObject());

	DisplayCallbackData cb;
	cb.addr = back.data();
	sceGxmDisplayQueueAddEntry(front.syncObject(), back.syncObject(), &cb);

	mFrontBufferIdx = mBackBufferIdx;
	mBackBufferIdx = (mBackBufferIdx + 1U) % kBufferCount;
}

void DisplayBuffersPsp2::waitIdle()
{
	if (mGxmContext)
		sceGxmFinish(mGxmContext);
}

} /* namespace wp */
