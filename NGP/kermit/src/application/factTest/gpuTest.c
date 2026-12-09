/*
 * NGP/kermit/src/application/factTest/gpuTest.c
 *
 * Factory GPU stress test wrapper invoking libpd/libpdgraphicstest.c
 * (gpuTest/gpuTest.cpp with all 13 psp2cgc-compiled gpuTest GXP shaders).
 */

#include "factTest.h"

int pdTestGpuRun(int mode, int frames)
{
	int ret;

	PD_LOG_DBG("gpuTest.c", 28, "pdTestGpuRun(mode=%d, frames=%d)\n", mode, frames);
	ret = pdLibGraphicsTestStart(mode, frames);
	if (ret < 0) {
		PD_LOG_ERR("gpuTest.c", 32, "pdLibGraphicsTestStart(), ret=0x%08x\n", ret);
		return ret;
	}
	sceKernelDelayThread((SceUInt32)(frames > 0 ? frames : 60) * 16667u);
	return pdLibGraphicsTestStop();
}

int pdTestGpuJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                    SceUInt8 *outBuf, SceSize *outLen)
{
	(void)outBuf;
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: {
		int mode   = (inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0;
		int frames = (inBuf != SCE_NULL && inLen >= 2) ? inBuf[1] : 60;
		return pdTestGpuRun(mode, frames);
	}
	case 0x02:
		return pdLibGraphicsTestStop();
	default:
		return -1;
	}
}
