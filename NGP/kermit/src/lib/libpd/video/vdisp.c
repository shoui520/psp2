/*
 * NGP/kermit/src/lib/libpd/video/vdisp.c
 *
 * VNZ-VIP double-buffered CDRAM video display presentation thread over SceDisplay.
 */

#include "vnzvip_internal.h"

static void vdisp_present_fb(PdVnzVdispCtx *ctx)
{
	SceDisplayFrameBuf fb;

	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = ctx->fbBase + (VNZ_FRAME_BUF_SIZE * (SceUInt32)ctx->readIdx);
	fb.pitch       = VNZ_FRAME_PITCH;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = VNZ_FRAME_WIDTH;
	fb.height      = VNZ_FRAME_HEIGHT;
	sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
}

static int vdisp_thread(SceSize args, void *argp)
{
	PdVnzVdispCtx *ctx = *(PdVnzVdispCtx **)argp;
	SceInt32 frameLimit = ctx->frameLimit;

	(void)args;

	for (;;) {
		SceInt32 state;
		SceInt32 queued;

		sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
		state  = ctx->state;
		queued = ctx->queuedCount;
		sceKernelUnlockLwMutex(&ctx->lwMutex, 1);

		switch (state) {
		case 1:
			if (g_pdVnzDispEnable != 0)
				vdisp_present_fb(ctx);
			sceDisplayWaitVblankStart();
			break;

		case 2:
			if (queued > 0) {
				sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
				if (ctx->state != 5)
					ctx->state = 3;
				sceKernelUnlockLwMutex(&ctx->lwMutex, 1);
				if (g_pdVnzDispEnable != 0)
					vdisp_present_fb(ctx);
			} else {
				if (g_pdVnzDispEnable != 0)
					vdisp_present_fb(ctx);
			}
			sceDisplayWaitVblankStart();
			break;

		case 3:
		case 4:
			if (queued <= 0 && state == 4) {
				sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
				if (ctx->state != 5)
					ctx->state = 6;
				sceKernelUnlockLwMutex(&ctx->lwMutex, 1);
				break;
			}
			if (g_pdVnzDispEnable != 0)
				vdisp_present_fb(ctx);
			sceDisplayWaitVblankStart();
			if (state == 5) {
				sceKernelExitThread(0);
				return 0;
			}
			break;

		case 6:
			sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
			ctx->writeIdx    = 0;
			ctx->readIdx     = 0;
			ctx->queuedCount = 0;
			ctx->frameLimit  = frameLimit;
			ctx->state       = 2;
			sceKernelUnlockLwMutex(&ctx->lwMutex, 1);
			break;

		default:
			if (state == 5) {
				sceKernelExitThread(0);
				return 0;
			}
			break;
		}
	}
}

int pdVnzVdispStart(PdVnzVdispCtx *ctx, SceInt32 frameLimit)
{
	PdVnzVdispCtx *argPtr = ctx;
	int ret;

	ctx->threadId = -1;
	ctx->fbMemUid = -1;

	ret = sceKernelCreateLwMutex(&ctx->lwMutex, "vdispLwMutex", 0, 0, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("video/vdisp.c", 25, "* %s: ERROR! sceKernelCreateLwMutex(), ret=0x%08x\n",
		           "vdispStart", ret);
		return ret;
	}

	ctx->fbMemUid = sceKernelAllocMemBlock("vdispFrameBuf",
	                                       SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
	                                       VNZ_FRAME_BUF_SIZE * 2u, SCE_NULL);
	if (ctx->fbMemUid < 0) {
		PD_LOG_ERR("video/vdisp.c", 36, "* %s: ERROR! sceKernelAllocMemBlock() 0x%08x\n",
		           "vdispStart", ctx->fbMemUid);
		sceKernelDeleteLwMutex(&ctx->lwMutex);
		return ctx->fbMemUid;
	}

	ret = sceKernelGetMemBlockBase(ctx->fbMemUid, (void **)&ctx->fbBase);
	if (ret < 0) {
		PD_LOG_ERR("video/vdisp.c", 43, "* %s: ERROR! sceKernelGetMemBlockBase() 0x%08x\n",
		           "vdispStart", ret);
		pdVnzVdispEnd(ctx);
		return ret;
	}

	ctx->state       = 2;
	ctx->writeIdx    = 0;
	ctx->readIdx     = 0;
	ctx->queuedCount = 0;
	ctx->frameLimit  = frameLimit;
	memset(ctx->fbBase, 0x80, VNZ_FRAME_BUF_SIZE);

	if (g_pdVnzDispEnable != 0)
		vdisp_present_fb(ctx);

	ctx->threadId = sceKernelCreateThread("vdispThread", vdisp_thread,
	                                      0x100000E0, 0x40000u, 0, 0x70000, SCE_NULL);
	if (ctx->threadId < 0) {
		PD_LOG_ERR("video/vdisp.c", 67, "* %s: ERROR! sceKernelCreateThread() 0x%08x\n",
		           "vdispStart", ret);
		pdVnzVdispEnd(ctx);
		return ctx->threadId;
	}

	return sceKernelStartThread(ctx->threadId, sizeof(argPtr), &argPtr);
}

int pdVnzVdispEnd(PdVnzVdispCtx *ctx)
{
	int ret = 0;

	if (ctx->threadId >= 0) {
		int w = sceKernelWaitThreadEnd(ctx->threadId, SCE_NULL, SCE_NULL);
		int d = sceKernelDeleteThread(ctx->threadId);
		ctx->threadId = -1;
		ret = w | d;
	}

	if (ctx->fbMemUid >= 0) {
		int f, m;
		sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
		f = sceKernelFreeMemBlock(ctx->fbMemUid);
		ctx->fbBase = SCE_NULL;
		sceKernelUnlockLwMutex(&ctx->lwMutex, 1);
		m = sceKernelDeleteLwMutex(&ctx->lwMutex);
		ctx->fbMemUid = -1;
		ret = ret | f | m;
	}

	return ret;
}

int pdVnzVdispSetState(PdVnzVdispCtx *ctx, SceInt32 state)
{
	sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
	if (ctx->state != 5)
		ctx->state = state;
	return sceKernelUnlockLwMutex(&ctx->lwMutex, 1);
}

void *pdVnzVdispGetWriteBuf(PdVnzVdispCtx *ctx)
{
	void *buf = SCE_NULL;

	sceKernelLockLwMutex(&ctx->lwMutex, 1, SCE_NULL);
	if (ctx->queuedCount > 0) {
		sceKernelClearEventFlag(ctx->evfId, 0xFFFFFFFEu);
		buf = SCE_NULL;
	} else {
		buf = ctx->fbBase + (VNZ_FRAME_BUF_SIZE * (SceUInt32)ctx->writeIdx);
	}
	sceKernelUnlockLwMutex(&ctx->lwMutex, 1);
	return buf;
}

void pdVnzVdispCommitFrame(PdVnzVdispCtx *ctx)
{
	(void)ctx;
}

int pdVnzVideoDisplayFrame(void *fbBase, SceUInt32 width, SceUInt32 height, SceUInt32 pitch)
{
	SceDisplayFrameBuf fb;

	if (fbBase == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = fbBase;
	fb.pitch       = pitch;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = width;
	fb.height      = height;
	return sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
}
