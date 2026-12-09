/*
 * NGP/kermit/src/application/factTest/anadevCalib.c
 *
 * Dual analog stick center/range calibration & IDStorage persistence
 * using g_factInfo.anadev_threshold (default 6144).
 */

#include "factTest.h"

typedef struct AnadevCalibData {
	SceUInt16 lxCenter;
	SceUInt16 lyCenter;
	SceUInt16 rxCenter;
	SceUInt16 ryCenter;
	SceInt32  threshold;
} AnadevCalibData;

int pdTestAnadevCalibRun(void)
{
	SceCtrlData pad;
	SceUInt32 sumLx = 0, sumLy = 0, sumRx = 0, sumRy = 0;
	AnadevCalibData calib;
	int i;
	const int samples = 16;

	sceCtrlSetSamplingMode(1);
	for (i = 0; i < samples; i++) {
		memset(&pad, 0, sizeof(pad));
		sceCtrlPeekBufferPositive(0, &pad, 1);
		sumLx += pad.lx;
		sumLy += pad.ly;
		sumRx += pad.rx;
		sumRy += pad.ry;
		sceKernelDelayThread(10000);
	}

	calib.lxCenter  = (SceUInt16)(sumLx / samples);
	calib.lyCenter  = (SceUInt16)(sumLy / samples);
	calib.rxCenter  = (SceUInt16)(sumRx / samples);
	calib.ryCenter  = (SceUInt16)(sumRy / samples);
	calib.threshold = g_factInfo.anadev_threshold;

	return pdLibIdStorageWriteAnadevCalib(&calib, sizeof(calib));
}

int pdTestAnadevCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen)
{
	(void)inBuf;
	(void)inLen;
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01:
		return pdTestAnadevCalibRun();
	case 0x02: {
		AnadevCalibData calib;
		int ret;
		memset(&calib, 0, sizeof(calib));
		ret = pdLibIdStorageReadAnadevCalib(&calib, sizeof(calib));
		if (ret >= 0 && outBuf != SCE_NULL) {
			memcpy(outBuf, &calib, sizeof(calib));
			if (outLen != SCE_NULL)
				*outLen = sizeof(calib);
		}
		return ret;
	}
	default:
		return -1;
	}
}
