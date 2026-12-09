/*
 * NGP/kermit/src/application/factTest/gpuTest.c
 *
 * GPU / GXM stress test Jig command handlers for Sony's SDK 4.00
 * PlayStation Vita factory test application.
 */

#include "factTest.h"

#define GPU_ERR_INVALID_ARG ((int)0x80EE8401)

int pdTestGpuCmdControl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "gpuTest.c", 30);
		return GPU_ERR_INVALID_ARG;
	}
	if (*prmLen != 3u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "gpuTest.c", 36, GPU_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return GPU_ERR_INVALID_ARG;
	}

	if (prmBuf[0] != 0u) {
		ret = pdTestStopSetFramebufThread();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdTestStopSetFramebufThread(), ret=0x%08x\n", "gpuTest.c", 68, ret);
		} else {
			ret = pdLibGraphicsTestReqStart((SceInt8)prmBuf[1], 0);
			if (ret < 0)
				printf("pdLibGraphicsTestReqStart(), ret=0x%08x\n", ret);
		}
	} else {
		ret = pdLibGraphicsTestStop();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibGraphicsTestStop(), ret=0x%08x\n", "gpuTest.c", 48, ret);
		} else {
			ret = pdTestClearMainFb();
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdTestSetMainFrameBuffer(), ret=0x%08x\n", "gpuTest.c", 54, ret);
			} else {
				ret = pdTestStartSetFramebufThread();
				if (ret < 0)
					pdDbgPrint("%s:%d: error: pdTestStartSetFramebufThread(), ret=0x%08x\n",
					           "gpuTest.c", 59, ret);
			}
		}
	}

	*prmLen = 0;
	return ret;
}

int pdTestGpuCmdGetCount(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int state = 0;
	SceUInt32 count = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "gpuTest.c", 98);
		return GPU_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "gpuTest.c", 104, GPU_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return GPU_ERR_INVALID_ARG;
	}

	ret = pdLibGraphicsTestGetCount(&state, &count);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibGraphicsTestGetCount(), ret=0x%08x\n", "gpuTest.c", 110, ret);
		*prmLen = 0;
		return ret;
	}

	prmBuf[4] = (SceUInt8)state;
	prmBuf[5] = (SceUInt8)(count & 0xFFu);
	prmBuf[6] = (SceUInt8)((count >> 8) & 0xFFu);
	prmBuf[7] = (SceUInt8)((count >> 16) & 0xFFu);
	prmBuf[8] = (SceUInt8)((count >> 24) & 0xFFu);
	*prmLen = 5u;
	return ret;
}

int pdTestGpuRun(int mode, int frames)
{
	int ret;
	(void)frames;
	ret = pdTestStopSetFramebufThread();
	if (ret < 0)
		return ret;
	ret = pdLibGraphicsTestReqStart(mode, 0);
	if (ret < 0)
		return ret;
	pdLibGraphicsTestStop();
	pdTestClearMainFb();
	pdTestStartSetFramebufThread();
	return 0;
}

int pdTestGpuJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                    SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 prm[32];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;

	if (inLen > 16u)
		return GPU_ERR_INVALID_ARG;
	if (inBuf != SCE_NULL && inLen > 0u)
		memcpy(prm, inBuf, inLen);

	if (cmd == 0x0700)
		ret = pdTestGpuCmdControl(prm, &prmLen);
	else if (cmd == 0x0701)
		ret = pdTestGpuCmdGetCount(prm, &prmLen);
	else
		return GPU_ERR_INVALID_ARG;

	if (outBuf != SCE_NULL && outLen != SCE_NULL && prmLen > 0u) {
		memcpy(outBuf, &prm[4], prmLen);
		*outLen = prmLen;
	} else if (outLen != SCE_NULL) {
		*outLen = 0;
	}
	return ret;
}
