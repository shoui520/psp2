/*
 * NGP/kermit/src/lib/libpd/libpdgraphicstest.c
 *
 * Thread wrapper around gpuTest/gpuTest.cpp for factory GPU stress testing.
 */

#include "libpd.h"

typedef struct GraphicsTestCtx {
	SceUID threadId;
	SceUID mutexId;
	int    mode;
	int    param;
	int    reserved;
} GraphicsTestCtx;

static GraphicsTestCtx s_gpuCtx = { -1, -1, 0, 0, 0 };

static int graphics_test_thread(SceSize args, void *argp)
{
	const GraphicsTestCtx *ctx = (const GraphicsTestCtx *)argp;
	int ret;

	(void)args;

	if (ctx->mode != 0) {
		ret = PD_GRAPHICS_ERROR_INVALID_MODE;
	} else {
		ret = gpuTest_main(ctx->mutexId, ctx->param);
		if (ret < 0)
			PD_LOG_ERR("libpdgraphicstest.c", 158, "gpuTest_main(), ret=0x%08x\n", ret);
	}

	sceKernelExitThread(ret);
	return ret;
}

int pdLibGraphicsTestStart(int mode, int param)
{
	SceUID mutexId, threadId;
	int ret;

	if (s_gpuCtx.threadId >= 0) {
		printf("GraphicsTest Already Running...(0x%08x)\n", PD_GRAPHICS_ERROR_ALREADY_RUNNING);
		return PD_GRAPHICS_ERROR_ALREADY_RUNNING;
	}

	mutexId = sceKernelCreateMutex("GpuTestMutex", 0, 0, SCE_NULL);
	if (mutexId < 0) {
		PD_LOG_ERR("libpdgraphicstest.c", 46, "sceKernelCreateMutex(), ret=0x%08x\n", mutexId);
		return mutexId;
	}
	s_gpuCtx.mutexId = mutexId;

	threadId = sceKernelCreateThread("GraphicsTestThread", graphics_test_thread,
	                                 0x10000100, 0x3000u, 0, 0x70000, SCE_NULL);
	if (threadId < 0) {
		PD_LOG_ERR("libpdgraphicstest.c", 62, "sceKernelCreateThread(), ret=0x%08x\n", threadId);
		return threadId;
	}

	s_gpuCtx.mode = mode;
	s_gpuCtx.param = param;

	ret = sceKernelStartThread(threadId, sizeof(s_gpuCtx), &s_gpuCtx);
	if (ret < 0) {
		PD_LOG_ERR("libpdgraphicstest.c", 71, "sceKernelStartThread(), ret=0x%08x\n", ret);
		return ret;
	}

	s_gpuCtx.threadId = threadId;
	return ret;
}

int pdLibGraphicsTestStop(void)
{
	int ret = 0;
	int threadStat = 0;
	SceUInt timeout = 5000000u;

	if (s_gpuCtx.threadId < 0) {
		PD_LOG_ERR("libpdgraphicstest.c", 96, "GraphicsTest Already Stopping...(0x%08x)\n",
		           PD_GRAPHICS_ERROR_ALREADY_STOPPED);
		return PD_GRAPHICS_ERROR_ALREADY_STOPPED;
	}
	if (s_gpuCtx.mode != 0)
		return PD_GRAPHICS_ERROR_INVALID_MODE;

	ret = gpuTest_setFinFlag();
	if (ret < 0)
		PD_LOG_ERR("libpdgraphicstest.c", 106, "gpuTest_setFinFlag(), ret=0x%08x\n", ret);

	int waitRet = sceKernelWaitThreadEnd(s_gpuCtx.threadId, &threadStat, &timeout);
	if (waitRet < 0) {
		PD_LOG_ERR("libpdgraphicstest.c", 116, "sceKernelWaitThreadEnd(), ret=0x%08x\n", waitRet);
		if (ret >= 0)
			ret = waitRet;
	}

	int delTh = sceKernelDeleteThread(s_gpuCtx.threadId);
	if (delTh < 0) {
		if (ret >= 0)
			ret = delTh;
		PD_LOG_ERR("libpdgraphicstest.c", 122, "sceKernelDeleteThreadEnd(), ret=0x%08x\n", delTh);
	} else {
		s_gpuCtx.threadId = -1;
	}

	int delMtx = sceKernelDeleteMutex(s_gpuCtx.mutexId);
	if (delMtx < 0) {
		if (ret >= 0)
			ret = delMtx;
		PD_LOG_ERR("libpdgraphicstest.c", 130, "sceKernelDeleteThread(), ret=0x%08x\n", delMtx);
	} else {
		s_gpuCtx.mutexId = -1;
	}

	if (threadStat < 0) {
		PD_LOG_ERR("libpdgraphicstest.c", 139, "Error in function(__graphicsTestThread) ret=0x%08x\n",
		           threadStat);
		return threadStat;
	}
	return ret;
}

int pdLibGraphicsTestReqStart(int mode, int param)
{
	return pdLibGraphicsTestStart(mode, param);
}

int pdLibGraphicsTestGetCount(int *outState, SceUInt32 *outCount)
{
	if (outState != SCE_NULL)
		*outState = (s_gpuCtx.threadId >= 0) ? 1 : 0;
	if (outCount != SCE_NULL)
		*outCount = 0;
	return SCE_OK;
}
