/*
 * NGP/kermit/src/application/factTest/testCommand.c
 *
 * Jig test command dispatcher routing subsystem command groups
 * (Display, Audio, Touch, Camera, BT/WLAN, USB, GPU, HDMI, Motion, Analog, Errata).
 */

#include "factTest.h"

int pdTestDispatchTestCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                          SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 group = (SceUInt8)((cmd >> 8) & 0xFFu);

	if (outLen != SCE_NULL)
		*outLen = 0;

	PD_LOG_DBG("testCommand.c", 32, "dispatch cmd=0x%04x len=%u\n",
	           (unsigned)cmd, (unsigned)inLen);

	switch (group) {
	case 0x01: return pdTestDisplayJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x02: return pdTestAudioJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x03: return pdTestTouchJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x04: return pdTestCameraJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x05: return pdTestBtWlanJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x06: return pdTestUsbJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x07: return pdTestGpuJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x08: return pdTestHdmiJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x09: return pdTestMotionCalibJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x0A: return pdTestAnadevCalibJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x0B: return pdTestBarkleyErrataJigCmd(cmd, inBuf, inLen, outBuf, outLen);
	case 0x0C: return pdTestDispatchIntgCmd(cmd, inBuf, inLen, outBuf, outLen);
	default: {
		/* Fallback to libpd production test command handler */
		SceUInt32 resLen = 0;
		int ret = pdLibJigCmdDispatch(cmd, inBuf, (SceUInt32)inLen, outBuf, &resLen);
		if (outLen != SCE_NULL)
			*outLen = (SceSize)resLen;
		return ret;
	}
	}
}
