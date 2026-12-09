/*
 * NGP/kermit/src/application/factTest/motionCalib.c
 *
 * 6-axis IMU (accelerometer + gyroscope) factory calibration and
 * Barkley STM32 NVS calibration read/write test module.
 */

#include "factTest.h"

typedef struct MotionCalibState {
	int      initialized;
	SceInt16 accOffset[3];
	SceInt16 gyroOffset[3];
	SceInt32 accGain[3];
	SceInt32 gyroGain[3];
} MotionCalibState;

static MotionCalibState s_motionCalib;

int pdTestMotionCalibInit(void)
{
	memset(&s_motionCalib, 0, sizeof(s_motionCalib));
	s_motionCalib.initialized = 1;
	return 0;
}

int pdTestMotionCalibRun(int axisMode)
{
	SceUInt8 raw[64];
	SceInt32 sum[6];
	int i, s, ret;
	const int samples = 32;

	(void)axisMode;
	memset(sum, 0, sizeof(sum));

	ret = pdLibMotionDevInit();
	if (ret < 0)
		return ret;

	for (s = 0; s < samples; s++) {
		memset(raw, 0, sizeof(raw));
		ret = pdLibMotionDevReadRaw(raw, 1);
		if (ret < 0)
			break;
		for (i = 0; i < 6; i++) {
			SceInt16 v = (SceInt16)((SceUInt16)raw[i * 2] | ((SceUInt16)raw[i * 2 + 1] << 8));
			sum[i] += v;
		}
		sceKernelDelayThread(10000);
	}

	if (ret >= 0) {
		for (i = 0; i < 3; i++) {
			s_motionCalib.accOffset[i]  = (SceInt16)(sum[i] / samples);
			s_motionCalib.gyroOffset[i] = (SceInt16)(sum[3 + i] / samples);
		}
		ret = pdLibMotionDevWriteCalib(s_motionCalib.accOffset, s_motionCalib.gyroOffset);
	}

	pdLibMotionDevTerm();
	return ret;
}

int pdTestMotionCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen)
{
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01:
		return pdTestMotionCalibRun((inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0);
	case 0x02: {
		SceUInt8 acc[32], gyro[32];
		int ret;
		memset(acc, 0, sizeof(acc));
		memset(gyro, 0, sizeof(gyro));
		ret = pdLibMotionDevReadCalib(acc, gyro);
		if (ret >= 0 && outBuf != SCE_NULL) {
			memcpy(outBuf, acc, 16);
			memcpy(outBuf + 16, gyro, 16);
			if (outLen != SCE_NULL)
				*outLen = 32;
		}
		return ret;
	}
	default:
		return -1;
	}
}
