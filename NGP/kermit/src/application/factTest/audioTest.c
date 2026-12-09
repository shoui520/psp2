/*
 * NGP/kermit/src/application/factTest/audioTest.c
 *
 * Factory audio subsystem tests: speaker/headphone sine-wave output,
 * headphone jack & microphone insertion detection, and mic loopback.
 * (Raw RIFF WAV media blobs are omitted per project asset policy.)
 */

#include "factTest.h"

static int s_audioInited = 0;
static SceUInt32 s_hpJackCnt = 19;
static SceUInt32 s_micDetectCnt = 2;
static SceUInt32 s_micWaitCnt = 1;

int pdTestAudioInit(const SceUInt32 *hpDetectParams)
{
	int ret;

	if (hpDetectParams != SCE_NULL) {
		s_hpJackCnt    = hpDetectParams[0];
		s_micDetectCnt = hpDetectParams[1];
		s_micWaitCnt   = hpDetectParams[2];
	}

	ret = pdLibAudioDevInit();
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 54, "pdLibAudioDevInit(), ret=0x%08x\n", ret);
		return ret;
	}

	s_audioInited = 1;
	return 0;
}

int pdTestAudioEnd(void)
{
	if (!s_audioInited)
		return 0;
	pdLibAudioSinoutStop();
	pdLibAudioLoopbackStop();
	s_audioInited = 0;
	return pdLibAudioDevTerm();
}

int pdTestAudioSpeakerStart(int freqHz, int volume)
{
	int ret;

	PD_LOG_DBG("audioTest.c", 82, "Called %s\n", "pdTestAudioSpeakerStart");
	ret = pdLibAudioDevOutputSelect(0, 1); /* Speaker path */
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 86, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);
		return ret;
	}
	return pdLibAudioSinoutStart(freqHz > 0 ? freqHz : 1000, volume, 3);
}

int pdTestAudioSpeakerStop(void)
{
	int ret = pdLibAudioSinoutStop();
	if (ret < 0)
		PD_LOG_ERR("audioTest.c", 98, "pdLibAudioSinOutStop(), ret=0x%x\n", ret);
	return ret;
}

int pdTestAudioHeadphoneCheck(void)
{
	int hp = 0, mic = 0;
	char msg[64];

	PD_LOG_DBG("audioTest.c", 110, "Audio Test Start\n");
	pdLibAudioDevGetHpJackState(&hp);
	pdLibAudioDevGetMicState(&mic);

	snprintf(msg, sizeof(msg), "HP Jack: %s  Mic: %s",
	         hp ? "CONNECTED" : "OPEN", mic ? "DETECTED" : "NONE");
	pdTestDisplayMessage("AUDIO TEST", msg);

	pdTestAudioSpeakerStart(1000, 16384);
	sceKernelDelayThread(500000);
	pdTestAudioSpeakerStop();
	return 0;
}

int pdTestAudioMicLoopback(int durationMs)
{
	int ret = pdLibAudioLoopbackStart(0);
	if (ret < 0)
		return ret;
	sceKernelDelayThread((SceUInt32)(durationMs > 0 ? durationMs : 1000) * 1000u);
	return pdLibAudioLoopbackStop();
}

int pdTestAudioJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen)
{
	int ret = 0;

	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: {
		int freq = (inBuf != SCE_NULL && inLen >= 2) ? (inBuf[0] | (inBuf[1] << 8)) : 1000;
		int vol  = (inBuf != SCE_NULL && inLen >= 4) ? (inBuf[2] | (inBuf[3] << 8)) : 16384;
		ret = pdTestAudioSpeakerStart(freq, vol);
		break;
	}
	case 0x02:
		ret = pdTestAudioSpeakerStop();
		break;
	case 0x03: {
		int hp = 0, mic = 0;
		pdLibAudioDevGetHpJackState(&hp);
		pdLibAudioDevGetMicState(&mic);
		if (outBuf != SCE_NULL) {
			outBuf[0] = (SceUInt8)(hp & 0xFF);
			outBuf[1] = (SceUInt8)(mic & 0xFF);
			if (outLen != SCE_NULL)
				*outLen = 2;
		}
		break;
	}
	case 0x04:
		ret = pdLibAudioLoopbackStart((inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0);
		break;
	case 0x05:
		ret = pdLibAudioLoopbackStop();
		break;
	default:
		ret = -1;
		break;
	}
	return ret;
}
