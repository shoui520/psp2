/*
 * NGP/kermit/src/application/factTest/hdmiTest.c
 *
 * HDMI video/audio output & HDCP AKSV verification test (Dolce / DevKit).
 */

#include "factTest.h"

int pdTestHdmiRun(void)
{
	SceUInt32 devId = 0;
	SceUInt8 aksv[8];
	int ret;

	PD_LOG_DBG("hdmiTest.c", 30, "pdTestHdmiRun() start\n");
	ret = pdLibHdmiDevGetDeviceId(&devId);
	if (ret < 0) {
		PD_LOG_ERR("hdmiTest.c", 34, "pdLibHdmiDevGetDeviceId(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = pdLibHdmiDevSetVideoConfig(1); /* 720p */
	if (ret < 0)
		return ret;
	ret = pdLibHdmiDevSetAudioConfig(1);
	if (ret < 0)
		return ret;

	memset(aksv, 0, sizeof(aksv));
	ret = pdLibHdmiDevCheckAksv(aksv);
	if (ret < 0)
		PD_LOG_ERR("hdmiTest.c", 48, "pdLibHdmiDevCheckAksv(), ret=0x%08x\n", ret);

	pdTestDisplaySweep2();
	pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
	return 0;
}

int pdTestHdmiJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                     SceUInt8 *outBuf, SceSize *outLen)
{
	int ret = 0;

	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: {
		SceUInt32 devId = 0;
		ret = pdLibHdmiDevGetDeviceId(&devId);
		if (ret >= 0 && outBuf != SCE_NULL) {
			memcpy(outBuf, &devId, sizeof(devId));
			if (outLen != SCE_NULL)
				*outLen = sizeof(devId);
		}
		break;
	}
	case 0x02:
		ret = pdLibHdmiDevSetVideoConfig((inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 1);
		break;
	case 0x03:
		ret = pdLibHdmiDevSetHdcpMode((inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 1);
		break;
	default:
		ret = -1;
		break;
	}
	return ret;
}
