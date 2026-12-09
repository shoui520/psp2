/*
 * NGP/kermit/src/application/factTest/barkleyHaltErrata.c
 *
 * Barkley STM32 motion MCU halt-errata detection monitor thread & jig handler.
 */

#include "factTest.h"

static SceUID s_errataMutex   = -1;
static SceUID s_errataTid     = -1;
static volatile int s_errataRunning  = 0;
static volatile int s_errataLoopCnt  = 0;
static volatile int s_errataOtherErr = 0;
static int s_evalTimeMs = 1000;
static int s_waitTimeMs = 50;

static int _barkleyErrataDetectThread(SceSize args, void *argp)
{
	SceUInt64 startUs, nowUs;
	SceUInt32 devInfo = 0;
	int ret;

	(void)args;
	(void)argp;
	PD_LOG_DBG("barkleyHaltErrata.c", 58, "%s() : thread start\n", "_barkleyErrataDetectThread");

	startUs = sceKernelGetProcessTimeWide();
	for (;;) {
		ret = pdLibMotionDevReadRaw(&devInfo, 1);
		if (ret < 0) {
			s_errataOtherErr++;
			PD_LOG_ERR("barkleyHaltErrata.c", 70, "ret=0x%08x\n", ret);
		}
		s_errataLoopCnt++;

		nowUs = sceKernelGetProcessTimeWide();
		if ((SceInt64)(nowUs - startUs) >= (SceInt64)s_evalTimeMs * 1000LL)
			break;
		sceKernelDelayThread((SceUInt32)(s_waitTimeMs > 0 ? s_waitTimeMs : 10) * 1000u);
	}

	PD_LOG_DBG("barkleyHaltErrata.c", 84, "loop_cnt = %d\n", s_errataLoopCnt);
	PD_LOG_DBG("barkleyHaltErrata.c", 85, "other_errcnt = %d\n", s_errataOtherErr);
	s_errataRunning = 0;
	sceKernelExitDeleteThread(0);
	return 0;
}

int pdTestBarkleyErrataInit(void)
{
	s_errataLoopCnt  = 0;
	s_errataOtherErr = 0;
	s_errataRunning  = 0;
	s_errataMutex = sceKernelCreateMutex("BarkleyErrataDetectMutex", 0, 0, SCE_NULL);
	if (s_errataMutex < 0) {
		PD_LOG_ERR("barkleyHaltErrata.c", 104,
		           "sceKernelCreateMutex() failed. ret=%08x\n", s_errataMutex);
		return s_errataMutex;
	}
	return 0;
}

int pdTestBarkleyErrataStart(int evalTimeMs, int waitTimeMs)
{
	if (s_errataMutex >= 0)
		sceKernelLockMutex(s_errataMutex, 1, SCE_NULL);

	if (s_errataRunning) {
		if (s_errataMutex >= 0)
			sceKernelUnlockMutex(s_errataMutex, 1);
		PD_LOG_ERR("barkleyHaltErrata.c", 122, "Now Processing...ret=0x%08x\n", -1);
		return -1;
	}

	s_evalTimeMs     = (evalTimeMs > 0) ? evalTimeMs : 1000;
	s_waitTimeMs     = (waitTimeMs > 0) ? waitTimeMs : 50;
	s_errataLoopCnt  = 0;
	s_errataOtherErr = 0;
	s_errataRunning  = 1;

	PD_LOG_DBG("barkleyHaltErrata.c", 132, "EvaluationTime = %d , InternalWaitTime = %d\n",
	           s_evalTimeMs, s_waitTimeMs);

	s_errataTid = sceKernelCreateThread("_barkleyErrataDetectThread",
	                                    _barkleyErrataDetectThread,
	                                    0x70, 0x4000, 0, 0, SCE_NULL);
	if (s_errataTid < 0) {
		s_errataRunning = 0;
		if (s_errataMutex >= 0)
			sceKernelUnlockMutex(s_errataMutex, 1);
		return s_errataTid;
	}

	sceKernelStartThread(s_errataTid, 0, SCE_NULL);
	if (s_errataMutex >= 0)
		sceKernelUnlockMutex(s_errataMutex, 1);
	return 0;
}

int pdTestBarkleyErrataGetStatus(int *outLoopCnt, int *outErrCnt)
{
	if (outLoopCnt != SCE_NULL)
		*outLoopCnt = s_errataLoopCnt;
	if (outErrCnt != SCE_NULL)
		*outErrCnt = s_errataOtherErr;
	return s_errataRunning ? 1 : 0;
}

int pdTestBarkleyErrataJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                              SceUInt8 *outBuf, SceSize *outLen)
{
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: {
		int evalMs = (inBuf != SCE_NULL && inLen >= 4)
		           ? (inBuf[0] | (inBuf[1] << 8) | (inBuf[2] << 16) | (inBuf[3] << 24)) : 1000;
		int waitMs = (inBuf != SCE_NULL && inLen >= 8)
		           ? (inBuf[4] | (inBuf[5] << 8) | (inBuf[6] << 16) | (inBuf[7] << 24)) : 50;
		return pdTestBarkleyErrataStart(evalMs, waitMs);
	}
	case 0x02: {
		int loopCnt = 0, errCnt = 0;
		int busy = pdTestBarkleyErrataGetStatus(&loopCnt, &errCnt);
		if (outBuf != SCE_NULL) {
			SceInt32 vals[3] = { busy, loopCnt, errCnt };
			memcpy(outBuf, vals, sizeof(vals));
			if (outLen != SCE_NULL)
				*outLen = sizeof(vals);
		}
		return 0;
	}
	default:
		return -1;
	}
}
