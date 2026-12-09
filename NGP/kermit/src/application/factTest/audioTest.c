/*
 * NGP/kermit/src/application/factTest/audioTest.c
 *
 * Full IDA-faithful reimplementation of Sony's SDK 4.00 audioTest.c
 * (0x8100503c..0x81006294, all 25 functions):
 *   - Audio init/HP-detect param setup/teardown
 *   - Speaker playback start/stop (RIFF WAV blobs omitted per project policy;
 *     playback invokes pdLibAudioPlayBufStart cleanly with NULL/0 PCM fallback)
 *   - All 20 Jig audio command handlers (SinOut LR/L/R/Stop, OutSelect HP/Ext/Spk/Line,
 *     Loopback Mic/Line/Int/Ext/Stop, CheckHpState, CheckMicState, Stop,
 *     MicroUsbAutoCtrl get/set, GetLoopbackDbgTime)
 */

#include "factTest.h"

static int      s_microUsbAutoCtrl = 0;       /* 0x818F1298 */
static SceUInt8 s_loopbackDbgTimeBuf[0x400];  /* 0x818F129C */

/* 0x8100503c: pdTestAudioEnd */
int pdTestAudioEnd(void)
{
	return 0;
}

/* 0x81005044: pdTestAudioSetHpDetectParam */
int pdTestAudioSetHpDetectParam(const SceUInt32 *hpDetectParams)
{
	PdAudioHpDetectParam param;
	int ret;

	if (hpDetectParams == SCE_NULL)
		return FACT_ERR_INVALID_ARG;

	param.hpJackCnt        = hpDetectParams[0];
	param.micDetectCnt     = hpDetectParams[1];
	param.micDetectWaitCnt = hpDetectParams[2];
	ret = pdLibAudioDevSetHpDetectParam(&param);
	if (ret < 0)
		PD_LOG_ERR("audioTest.c", 97, "pdLibAudioDevSetHpDetectParam(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x810050a8: pdTestAudioInit */
int pdTestAudioInit(const SceUInt32 *hpDetectParams)
{
	int ret;

	ret = pdLibAudioInit();
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 45, "pdLibAudioInit(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdLibAudioDevInit();
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 50, "pdLibAudioDevInit(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdTestAudioSetHpDetectParam(hpDetectParams);
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 57, "pdTestAudioSetHpDetectParam(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = pdLibAudioDevCheckHpStateStart();
	if (ret < 0)
		PD_LOG_ERR("audioTest.c", 64, "pdLibAudioDevCheckHpStateStart(), ret=0x%08x\n", ret);
	else
		s_microUsbAutoCtrl = 0;
	return ret;
}

/* 0x81005188: pdTestAudioSpeakerStart */
int pdTestAudioSpeakerStart(SceInt16 mode)
{
	PdAudioPlayBufParam param;
	int chMode = ((int)mode) & 0xFF00;
	int ret, vol;

	PD_LOG_DBG("audioTest.c", 115, "Called %s\n", "pdTestAudioSpeakerStart");

	memset(&param, 0, sizeof(param));
	param.port        = 0;
	param.sampleRate  = 48000;
	param.sampleRate2 = 48000;
	/* Raw RIFF WAV assets are intentionally omitted; pcmBuf=NULL uses runtime sine fallback */
	param.pcmBuf      = SCE_NULL;
	param.pcmSize     = 0;
	param.flags       = 0;

	switch (chMode) {
	case 0x0100:
		param.volL = 0x8000;
		param.volR = 0;
		break;
	case 0x0200:
		param.volL = 0;
		param.volR = 0x8000;
		break;
	case 0x0300:
		param.volL = 0;
		param.volR = 0;
		break;
	default:
		param.volL = 0x8000;
		param.volR = 0x8000;
		break;
	}

	ret = pdLibAudioDevOutputSelect(param.port, 2);
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 157, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);
		return ret;
	}
	PD_LOG_DBG("audioTest.c", 160, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);

	ret = pdLibAudioDevSetOutputVolume(0);
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 166, "pdLibAudioDevSetOutputVolume(), ret=0x%08x\n", ret);
		return ret;
	}

	vol = pdLibAudioDevGetOutputVolume();
	PD_LOG_DBG("audioTest.c", 175, "pdLibAudioDevGetOutputVolume() vol=%d\n", vol);

	ret = pdLibAudioPlayBufStart(&param);
	if (ret < 0)
		PD_LOG_ERR("audioTest.c", 181, "pdLibAudioPlayBufStart(), ret=0x%08x\n", ret);
	else
		PD_LOG_DBG("audioTest.c", 184, "pdLibAudioPlayBufStart(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x81005334: pdTestAudioSpeakerStop */
int pdTestAudioSpeakerStop(void)
{
	int ret = pdLibAudioPlayBufStop(1000);
	if (ret < 0)
		PD_LOG_ERR("audioTest.c", 200, "pdLibAudioPlayBufStop(), ret=0x%08x\n", ret);
	else
		PD_LOG_DBG("audioTest.c", 203, "pdLibAudioPlayBufStop(), ret=0x%08x\n", ret);
	return ret;
}

/* 0x8100537c: Audio Test Start */
int pdTestAudioCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 219, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 224, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		PD_LOG_DBG("audioTest.c", 230, "Audio Test Start\n");
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005410: Audio SinOut Stop */
int pdTestAudioCmdSinOutStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 250, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 257, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioSinOutStop(1000);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 264, "pdLibAudioSinOutStop(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x810054b8: Audio SinOut L+R (1kHz, 48kHz) */
int pdTestAudioCmdSinOutLR(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	PdAudioSinOutParam param = { 0, 48000, 48000, 0x8000, 0x8000, 1000 };
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 294, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 300, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioSinoutStartEx(&param);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 308, "pdLibAudioSinoutStart(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x8100558c: Audio SinOut Left Only */
int pdTestAudioCmdSinOutL(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	PdAudioSinOutParam param = { 0, 48000, 48000, 0x8000, 0, 1000 };
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 337, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 344, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioSinoutStartEx(&param);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 352, "pdLibAudioSinoutStart(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005664: Audio SinOut Right Only */
int pdTestAudioCmdSinOutR(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	PdAudioSinOutParam param = { 0, 48000, 48000, 0, 0x8000, 1000 };
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 381, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 388, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioSinoutStartEx(&param);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 396, "pdLibAudioSinoutStart(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x8100573c: Output Select HP (path 1) */
int pdTestAudioCmdOutSelectHp(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 416, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 423, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevOutputSelect(0, 1);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 431, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x810057e8: Output Select Ext / MicroUSB (path 4) */
int pdTestAudioCmdOutSelectExt(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 451, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 458, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevOutputSelect(0, 4);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 466, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005894: Loopback Stop */
int pdTestAudioCmdLoopbackStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 486, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 493, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioLoopbackStopEx(1000);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 500, "pdLibAudioLoopbackStop(), ret = 0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005940: Loopback Start Input 1 (Internal Mic) */
int pdTestAudioCmdLoopbackMic(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 520, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 527, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevInputSelectEx(1);
		if (ret < 0) {
			PD_LOG_ERR("audioTest.c", 535, "pdLibAudioDevInputSelect(), ret=0x%x\n", ret);
		} else {
			PdAudioLoopbackParam lp = { 0, 48000, 1, 0x8000, 0x8000 };
			ret = pdLibAudioLoopbackStartEx(&lp);
			if (ret < 0)
				PD_LOG_ERR("audioTest.c", 547, "pdLibAdudioLoopbackStart(), ret=0x%x\n", ret);
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005a44: Loopback Start Input 2 (Headset Mic) */
int pdTestAudioCmdLoopbackLine(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 567, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 574, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevInputSelectEx(2);
		if (ret < 0) {
			PD_LOG_ERR("audioTest.c", 582, "pdLibAudioDevInputSelect(), ret=0x%x\n", ret);
		} else {
			PdAudioLoopbackParam lp = { 0, 48000, 2, 0x8000, 0x8000 };
			ret = pdLibAudioLoopbackStartEx(&lp);
			if (ret < 0)
				PD_LOG_ERR("audioTest.c", 594, "pdLibAdudioLoopbackStart(), ret=0x%x\n", ret);
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005b48: Loopback Start Input 0 (Default/Internal) */
int pdTestAudioCmdLoopbackInt(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 614, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 621, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevInputSelectEx(0);
		if (ret < 0) {
			PD_LOG_ERR("audioTest.c", 629, "pdLibAudioDevInputSelect(), ret=0x%x\n", ret);
		} else {
			PdAudioLoopbackParam lp = { 0, 48000, 0, 0x8000, 0x8000 };
			ret = pdLibAudioLoopbackStartEx(&lp);
			if (ret < 0)
				PD_LOG_ERR("audioTest.c", 641, "pdLibAdudioLoopbackStart(), ret=0x%x\n", ret);
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005c48: Check Headphone Jack Connected */
int pdTestAudioCmdCheckHp(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 660, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 667, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevGetHpState();
		if (ret >= 0)
			ret = (ret == 1) ? 0 : FACT_ERR_HP_STATE_MISMATCH;
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005cdc: Check Mic State (param 0 => expect 2, param 1 => expect 3) */
int pdTestAudioCmdCheckMic(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret, expect;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 701, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("audioTest.c", 708, "Parameter Size Error, size=%ld\n", (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	if (prmBuf[0] == 0) {
		expect = 2;
	} else if (prmBuf[0] == 1) {
		expect = 3;
	} else {
		PD_LOG_ERR("audioTest.c", 720, "Param Error, param=0x%x\n", prmBuf[0]);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}

	ret = pdLibAudioDevGetMicStateEx();
	if (ret >= 0)
		ret = (ret == expect) ? 0 : FACT_ERR_MIC_STATE_MISMATCH;
	*prmLen = 0;
	return ret;
}

/* 0x81005db8: Audio Test Stop (sets g_factJigStopFlag = 1) */
int pdTestAudioCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 754, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 761, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		PD_LOG_DBG("audioTest.c", 767, "Audio Test Stop\n");
		g_factJigStopFlag = 1;
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005e5c: Output Select Speaker (path 2) */
int pdTestAudioCmdOutSelectSpk(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 788, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 795, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevOutputSelect(0, 2);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 803, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005f08: Output Select Line (path 3) */
int pdTestAudioCmdOutSelectLine(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 823, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 830, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevOutputSelect(0, 3);
		if (ret < 0)
			PD_LOG_ERR("audioTest.c", 838, "pdLibAudioDevOutputSelect(), ret=0x%x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x81005fb4: Loopback Start Input 3 (Ext Mic) */
int pdTestAudioCmdLoopbackExt(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 858, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 865, "invalid argument length(%ld)\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		ret = pdLibAudioDevInputSelectEx(3);
		if (ret < 0) {
			PD_LOG_ERR("audioTest.c", 873, "pdLibAudioDevInputSelect(), ret=0x%x\n", ret);
		} else {
			PdAudioLoopbackParam lp = { 0, 48000, 3, 0x8000, 0x8000 };
			ret = pdLibAudioLoopbackStartEx(&lp);
			if (ret < 0)
				PD_LOG_ERR("audioTest.c", 885, "pdLibAdudioLoopbackStart(), ret=0x%x\n", ret);
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x810060b8: Set MicroUSB Auto Control */
int pdTestAudioCmdSetMicroUsbAutoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 904, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("audioTest.c", 911, "Parameter Size Error, size=%ld\n", (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else if ((prmBuf[0] & 0xFEu) != 0u) {
		PD_LOG_ERR("audioTest.c", 918, "Parameter Error, ctrl=%d\n", prmBuf[0]);
		ret = FACT_ERR_INVALID_ARG;
	} else {
		s_microUsbAutoCtrl = (int)prmBuf[0];
		PD_LOG_DBG("audioTest.c", 925, "microUsb Auto Ctrl=%d\n", s_microUsbAutoCtrl);
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

/* 0x81006198: pdTestAudioGetMicroUsbAutoCtrl */
int pdTestAudioGetMicroUsbAutoCtrl(void)
{
	return s_microUsbAutoCtrl;
}

/* 0x810061a8: Get Loopback Debug Timestamps */
int pdTestAudioCmdGetLoopbackDbgTime(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("audioTest.c", 955, "invalid argument\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("audioTest.c", 962, "invalid argument length(%ld)\n", (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}

	memset(s_loopbackDbgTimeBuf, 0, sizeof(s_loopbackDbgTimeBuf));
	ret = pdLibAudioGetLoopbackDbgTime(s_loopbackDbgTimeBuf, 128);
	if (ret < 0) {
		PD_LOG_ERR("audioTest.c", 971, "pdLibAudioGetLoopbackDbgTime(), ret=0x%x\n", ret);
		*prmLen = 0;
	} else {
		memcpy(prmBuf + 4, s_loopbackDbgTimeBuf, sizeof(s_loopbackDbgTimeBuf));
		*prmLen = sizeof(s_loopbackDbgTimeBuf);
	}
	return ret;
}

int pdTestAudioHeadphoneCheck(void)
{
	int hp = pdLibAudioDevGetHpState();
	int mic = pdLibAudioDevGetMicStateEx();
	char msg[64];

	snprintf(msg, sizeof(msg), "HP: %d  Mic: %d", hp, mic);
	pdTestDisplayMessage("AUDIO", msg);
	pdTestAudioSpeakerStart(0x0101);
	sceKernelDelayThread(500000);
	pdTestAudioSpeakerStop();
	return 0;
}

int pdTestAudioMicLoopback(int durationMs)
{
	PdAudioLoopbackParam lp = { 0, 48000, 1, 0x8000, 0x8000 };
	int ret = pdLibAudioLoopbackStartEx(&lp);
	if (ret < 0)
		return ret;
	sceKernelDelayThread((SceUInt32)(durationMs > 0 ? durationMs : 1000) * 1000u);
	return pdLibAudioLoopbackStopEx(1000);
}

int pdTestAudioJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 buf[1040];
	SceUInt32 len = (SceUInt32)inLen;
	int ret;

	if (len > sizeof(buf))
		len = sizeof(buf);
	memset(buf, 0, sizeof(buf));
	if (inBuf != SCE_NULL && len > 0)
		memcpy(buf, inBuf, len);

	switch (cmd & 0xFFu) {
	case 0x01: ret = pdTestAudioCmdStart(buf, &len); break;
	case 0x02: ret = pdTestAudioCmdSinOutStop(buf, &len); break;
	case 0x03: ret = pdTestAudioCmdSinOutLR(buf, &len); break;
	case 0x04: ret = pdTestAudioCmdSinOutL(buf, &len); break;
	case 0x05: ret = pdTestAudioCmdSinOutR(buf, &len); break;
	case 0x06: ret = pdTestAudioCmdOutSelectHp(buf, &len); break;
	case 0x07: ret = pdTestAudioCmdOutSelectExt(buf, &len); break;
	case 0x08: ret = pdTestAudioCmdOutSelectSpk(buf, &len); break;
	case 0x09: ret = pdTestAudioCmdOutSelectLine(buf, &len); break;
	case 0x0A: ret = pdTestAudioCmdLoopbackStop(buf, &len); break;
	case 0x0B: ret = pdTestAudioCmdLoopbackMic(buf, &len); break;
	case 0x0C: ret = pdTestAudioCmdLoopbackLine(buf, &len); break;
	case 0x0D: ret = pdTestAudioCmdLoopbackInt(buf, &len); break;
	case 0x0E: ret = pdTestAudioCmdLoopbackExt(buf, &len); break;
	case 0x0F: ret = pdTestAudioCmdCheckHp(buf, &len); break;
	case 0x10: ret = pdTestAudioCmdCheckMic(buf, &len); break;
	case 0x11: ret = pdTestAudioCmdStop(buf, &len); break;
	case 0x12: ret = pdTestAudioCmdSetMicroUsbAutoCtrl(buf, &len); break;
	case 0x13: ret = pdTestAudioCmdGetLoopbackDbgTime(buf, &len); break;
	default:   ret = FACT_ERR_INVALID_ARG; len = 0; break;
	}

	if (outBuf != SCE_NULL && len > 0)
		memcpy(outBuf, buf, len);
	if (outLen != SCE_NULL)
		*outLen = (SceSize)len;
	return ret;
}
