/*
 * NGP/kermit/src/application/factTest/hdmiTest.c
 *
 * HDMI audio sine-wave output start/stop helpers for Sony's SDK 4.00
 * PlayStation Vita / PlayStation TV (Dolce) factory test application.
 */

#include "factTest.h"

#define HDMI_ERR_SIN_START ((int)0x80EE8430)
#define HDMI_ERR_SIN_STOP  ((int)0x80EE8431)

int pdTestHdmiStartSpdif(void)
{
	PdAudioSinOutParam param;
	int ret;

	param.port = 0;
	param.sampleRate = 48000;
	param.sampleRate2 = 48000;
	param.volL = 0x8000;
	param.volR = 0x8000;
	param.freqHz = 1000;

	ret = pdLibAudioDevOutputSelect(0, 8);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioDevOutputSelect : 0x%08x\n", "hdmiTest.c", 130, ret);
		return HDMI_ERR_SIN_START;
	}
	ret = pdLibAudioSinoutStartEx(&param);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioSinOutStart : 0x%08x\n", "hdmiTest.c", 138, ret);
		return HDMI_ERR_SIN_START;
	}
	return ret;
}

int pdTestHdmiStopSpdif(void)
{
	int ret = pdLibAudioSinOutStop(1000);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibAudioSinOutStop : 0x%08x\n", "hdmiTest.c", 157, ret);
		return HDMI_ERR_SIN_STOP;
	}
	return ret;
}

int pdTestHdmiRun(void)
{
	int ret = pdTestHdmiStartSpdif();
	if (ret < 0)
		return ret;
	pdTestWaitKeyCtrlNum(1, 5, 5);
	return pdTestHdmiStopSpdif();
}

int pdTestHdmiJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                     SceUInt8 *outBuf, SceSize *outLen)
{
	(void)inBuf;
	(void)inLen;
	(void)outBuf;
	if (outLen != SCE_NULL)
		*outLen = 0;
	if (cmd == 0x0800)
		return pdTestHdmiStartSpdif();
	if (cmd == 0x0801)
		return pdTestHdmiStopSpdif();
	return FACT_ERR_INVALID_ARG;
}
