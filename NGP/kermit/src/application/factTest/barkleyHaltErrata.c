/*
 * NGP/kermit/src/application/factTest/barkleyHaltErrata.c
 *
 * Barkley STM32 motion controller halt-errata detection stress thread and Jig
 * start/status commands for Sony's SDK 4.00 PlayStation Vita factory test app.
 */

#include "factTest.h"

#define BARKLEY_ERR_INVALID_ARG ((int)0x80EE8401)
#define BARKLEY_ERR_BUSY        ((int)0x80EE8461)
#define BARKLEY_ERR_UNSUPPORTED ((int)0x80EE846E)

static SceUID   s_barkleyMutex = -1;
static SceUID   s_barkleyThreadId = -1;
static SceInt32 s_barkleyRunning = 0;
static SceInt32 s_barkleyLastRet = 0;
static SceInt32 s_barkleyLoopCnt = 0;
static SceInt32 s_barkleyHaltErrCnt = 0;
static SceInt32 s_barkleyOtherErrCnt = 0;
static SceInt32 s_barkleyEvalTimeMs = 0;
static SceInt32 s_barkleyWaitTimeMs = 0;

static int _makeModeFrame(SceUInt8 *frame, SceUInt8 mode)
{
	SceUInt32 devInfo = 0;
	int ret;

	if (frame == SCE_NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "barkleyHaltErrata.c", 461, -1);
		return -1;
	}

	ret = pdLibMotionDevGetDeviceInfo(&devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMotionDevGetDeviceInfo(), ret=0x%08x\n",
		           "barkleyHaltErrata.c", 467, ret);
		return ret;
	}

	memset(frame, 0, 59);
	if (((devInfo & 0xFFFFu) >> 8) > 0x0Fu) {
		frame[0] = 6;
		frame[1] = 15;
		frame[2] = 3;
		frame[3] = mode;
		frame[4] = 0;
		frame[5] = (SceUInt8)(mode + 24u);
	} else {
		frame[0] = 8;
		frame[1] = 2;
		frame[2] = 2;
		frame[3] = 15;
		frame[4] = 3;
		frame[5] = mode;
		frame[6] = 0;
		frame[7] = (SceUInt8)(mode + 30u);
	}
	return 0;
}

static int _barkleyErrataDetectThread(SceSize args, void *argp)
{
	SceUInt32 lastCounter = 0;
	SceInt32 evalTimeMs, waitTimeMs;
	SceUInt64 evalDurationUs, startUs;
	int needReset = 1;
	int ret = 0;
	SceUInt8 txFrame[60];
	SceUInt8 rxFrame[64];

	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n",
	           "barkleyHaltErrata.c", 276, "_barkleyErrataDetectThread");

	sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
	evalTimeMs           = s_barkleyEvalTimeMs;
	waitTimeMs           = s_barkleyWaitTimeMs;
	s_barkleyLoopCnt     = 0;
	s_barkleyHaltErrCnt  = 0;
	s_barkleyOtherErrCnt = 0;
	s_barkleyRunning     = 1;
	sceKernelUnlockMutex(s_barkleyMutex, 1);

	evalDurationUs = (SceUInt64)(SceUInt32)evalTimeMs * 1000ULL;
	startUs = sceKernelGetProcessTimeWide();

	for (;;) {
		int i;
		SceUInt8 sum;

		sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
		s_barkleyLoopCnt++;
		pdDbgPrint("%s:%d: debug: loop_cnt = %d\n", "barkleyHaltErrata.c", 296, (int)s_barkleyLoopCnt);
		sceKernelUnlockMutex(s_barkleyMutex, 1);

		if (needReset == 1) {
			ret = pdLibMotionDevUpdateFunctionTest();
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibMotionDevUpdateFunctionTest(), re=0x%08x\n",
				           "barkleyHaltErrata.c", 306, ret);
				break;
			}
			lastCounter = 0;
		}

		_makeModeFrame(txFrame, 0);
		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n",
			           "barkleyHaltErrata.c", 317, ret);
			break;
		}

		sceKernelDelayThread(8000);

		_makeModeFrame(txFrame, 3);
		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n",
			           "barkleyHaltErrata.c", 328, ret);
			break;
		}

		if (waitTimeMs != 0)
			sceKernelDelayThread((SceUInt32)waitTimeMs * 1000u);

		memset(txFrame, 0, 59);
		txFrame[0] = 3;
		txFrame[2] = 3;
		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n",
			           "barkleyHaltErrata.c", 342, ret);
			break;
		}

		sceKernelDelayThread(80000);

		txFrame[0] = 9;
		txFrame[1] = 21;
		txFrame[2] = 6;
		txFrame[3] = 1;
		txFrame[4] = 1;
		txFrame[5] = 16;
		txFrame[6] = 0;
		txFrame[7] = 0;
		sum = 0;
		for (i = 0; i < 8; ++i)
			sum = (SceUInt8)(sum + txFrame[i]);
		txFrame[8] = sum;

		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n",
			           "barkleyHaltErrata.c", 357, ret);
			goto count_other_err;
		}

		memset(txFrame, 0, 59);
		txFrame[0] = 3;
		txFrame[2] = 3;
		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n",
			           "barkleyHaltErrata.c", 366, ret);
			goto count_other_err;
		}

		if (rxFrame[1] == 10u && rxFrame[2] == 5u && rxFrame[3] == 0u) {
			SceUInt32 curCounter = (SceUInt32)rxFrame[4] | ((SceUInt32)rxFrame[5] << 8);
			if (lastCounter >= curCounter) {
				needReset = 1;
				sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
				s_barkleyHaltErrCnt++;
				pdDbgPrint("%s:%d: debug: halt_errcnt = %d\n",
				           "barkleyHaltErrata.c", 386, (int)s_barkleyHaltErrCnt);
				sceKernelUnlockMutex(s_barkleyMutex, 1);
			} else {
				needReset = 0;
				lastCounter = curCounter;
			}
			goto check_elapsed;
		}

count_other_err:
		needReset = 1;
		sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
		s_barkleyOtherErrCnt++;
		pdDbgPrint("%s:%d: debug: other_errcnt = %d\n",
		           "barkleyHaltErrata.c", 400, (int)s_barkleyOtherErrCnt);
		sceKernelUnlockMutex(s_barkleyMutex, 1);

check_elapsed:
		if (sceKernelGetProcessTimeWide() - startUs >= evalDurationUs) {
			SceUInt64 elapsed = sceKernelGetProcessTimeWide() - startUs;
			pdDbgPrint("%s:%d: debug: time = %d [ms]\n",
			           "barkleyHaltErrata.c", 408, (int)(elapsed / 1000ULL));
			break;
		}
	}

	sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
	s_barkleyRunning = 0;
	s_barkleyLastRet = ret;
	sceKernelUnlockMutex(s_barkleyMutex, 1);

	pdDbgPrint("%s:%d: debug: %s() : thread end\n",
	           "barkleyHaltErrata.c", 420, "_barkleyErrataDetectThread");
	s_barkleyThreadId = -1;
	return sceKernelExitDeleteThread(ret);
}

int pdTestBarkleyErrataInit(void)
{
	SceUID mtx = sceKernelCreateMutex("BarkleyErrataDetectMutex", 0, 0, SCE_NULL);
	s_barkleyMutex = mtx;
	if (mtx < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateMutex() failed. ret=%08x\n",
		           "barkleyHaltErrata.c", 81, mtx);
		return mtx;
	}
	return 0;
}

int pdTestBarkleyErrataCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 running, lastRet, loopCnt, haltCnt, otherCnt;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "barkleyHaltErrata.c", 102, BARKLEY_ERR_INVALID_ARG);
		return BARKLEY_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "barkleyHaltErrata.c", 109, BARKLEY_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return BARKLEY_ERR_INVALID_ARG;
	}

	sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
	running  = s_barkleyRunning;
	lastRet  = s_barkleyLastRet;
	loopCnt  = s_barkleyLoopCnt;
	haltCnt  = s_barkleyHaltErrCnt;
	otherCnt = s_barkleyOtherErrCnt;
	sceKernelUnlockMutex(s_barkleyMutex, 1);

	prmBuf[4]  = (SceUInt8)running;
	prmBuf[5]  = (SceUInt8)(lastRet & 0xFF);
	prmBuf[6]  = (SceUInt8)((lastRet >> 8) & 0xFF);
	prmBuf[7]  = (SceUInt8)((lastRet >> 16) & 0xFF);
	prmBuf[8]  = (SceUInt8)((lastRet >> 24) & 0xFF);
	prmBuf[9]  = (SceUInt8)(loopCnt & 0xFF);
	prmBuf[10] = (SceUInt8)((loopCnt >> 8) & 0xFF);
	prmBuf[11] = (SceUInt8)((loopCnt >> 16) & 0xFF);
	prmBuf[12] = (SceUInt8)((loopCnt >> 24) & 0xFF);
	prmBuf[13] = (SceUInt8)(haltCnt & 0xFF);
	prmBuf[14] = (SceUInt8)((haltCnt >> 8) & 0xFF);
	prmBuf[15] = (SceUInt8)((haltCnt >> 16) & 0xFF);
	prmBuf[16] = (SceUInt8)((haltCnt >> 24) & 0xFF);
	prmBuf[17] = (SceUInt8)(otherCnt & 0xFF);
	prmBuf[18] = (SceUInt8)((otherCnt >> 8) & 0xFF);
	prmBuf[19] = (SceUInt8)((otherCnt >> 16) & 0xFF);
	prmBuf[20] = (SceUInt8)((otherCnt >> 24) & 0xFF);
	*prmLen = 17;
	return 0;
}

int pdTestBarkleyErrataCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 evalTime, waitTime;
	SceUInt32 devInfo = 0;
	SceUID thid;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "barkleyHaltErrata.c", 169, BARKLEY_ERR_INVALID_ARG);
		return BARKLEY_ERR_INVALID_ARG;
	}
	if (*prmLen != 8u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "barkleyHaltErrata.c", 176, BARKLEY_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return BARKLEY_ERR_INVALID_ARG;
	}

	evalTime = (SceInt32)((SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
	                      ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24));
	waitTime = (SceInt32)((SceUInt32)prmBuf[4] | ((SceUInt32)prmBuf[5] << 8) |
	                      ((SceUInt32)prmBuf[6] << 16) | ((SceUInt32)prmBuf[7] << 24));
	pdDbgPrint("%s:%d: debug: EvaluationTime = %d , InternalWaitTime = %d\n",
	           "barkleyHaltErrata.c", 191, (int)evalTime, (int)waitTime);

	if (evalTime == 0) {
		ret = BARKLEY_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x eva_time=0x%08x\n",
		           "barkleyHaltErrata.c", 195, ret, 0);
		*prmLen = 0;
		return ret;
	}

	ret = pdLibMotionDevGetDeviceInfo(&devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMotionDevGetDeviceInfo(), ret=0x%08x\n",
		           "barkleyHaltErrata.c", 202, ret);
		*prmLen = 0;
		return ret;
	}

	if (((devInfo >> 8) & 0xFFu) <= 0x0Fu) {
		ret = BARKLEY_ERR_UNSUPPORTED;
		pdDbgPrint("%s:%d: error: It is not supported function. ret=0x%08x\n",
		           "barkleyHaltErrata.c", 207, ret);
		*prmLen = 0;
		return ret;
	}

	if (s_barkleyThreadId > 0) {
		ret = BARKLEY_ERR_BUSY;
		pdDbgPrint("%s:%d: error: Now Processing...ret=0x%08x\n",
		           "barkleyHaltErrata.c", 215, ret);
		*prmLen = 0;
		return ret;
	}

	thid = sceKernelCreateThread("BarkleyHaltErrataDetectThread", _barkleyErrataDetectThread,
	                             0x10000100, 0x1000u, 0, 0x70000, SCE_NULL);
	if (thid < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n",
		           "barkleyHaltErrata.c", 229, thid);
		*prmLen = 0;
		return thid;
	}

	s_barkleyThreadId = thid;
	sceKernelLockMutex(s_barkleyMutex, 1, SCE_NULL);
	s_barkleyRunning    = 1;
	s_barkleyEvalTimeMs = evalTime;
	s_barkleyWaitTimeMs = waitTime;
	sceKernelUnlockMutex(s_barkleyMutex, 1);

	ret = sceKernelStartThread(thid, 0, SCE_NULL);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelStartThread(), ret=0x%08x\n",
		           "barkleyHaltErrata.c", 244, ret);
	*prmLen = 0;
	return ret;
}
