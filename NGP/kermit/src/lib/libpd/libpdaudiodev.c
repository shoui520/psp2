/*
 * NGP/kermit/src/lib/libpd/libpdaudiodev.c
 *
 * Audio codec hardware control layer (Wolfson WM1803 / Conexant CX20709):
 * output/input path routing, Conexant HP+SPK max-volume safety cap (26),
 * codec register R/W, chip revision read, output frequency select,
 * and background headphone/microphone jack detection threads.
 */

#include "libpd.h"

#define ADEV_ERR_INVALID_PARAM     ((int)0x80010016)
#define ADEV_ERR_ALREADY_STARTED   ((int)0x80010078)
#define ADEV_EVF_TIMEOUT           ((int)0x80028005)
#define ADEV_EVF_COND              ((int)0x800280E3)

int vshSysconGetHardwareInfo2Wrapper(void *outBuf);

typedef struct HpThreadCtx {
	SceUID thid;
	SceUID evfid;
	int    unused;
	int    lastErr;
	const char *thName;
	const char *evfName;
	SceKernelThreadEntry entry;
} HpThreadCtx;

static int hp_check_wm_thread(SceSize args, void *argp);
static int hp_check_cx_thread(SceSize args, void *argp);

static HpThreadCtx s_hpThreads[2] = {
	{ -1, -1, -1, 0, "pdLibAudioDevHpWmThread", "pdLibAudioDevHpWmEvf", hp_check_wm_thread },
	{ -1, -1, -1, 0, "pdLibAudioDevHpCxThread", "pdLibAudioDevHpCxEvf", hp_check_cx_thread },
};

static int s_codecIsCx = 0;
static int s_outputVolume = 30;
static int s_hpState = 0;
static int s_micBiasOn = 0;
static int s_outputSelect = 0;
static SceUInt32 s_hpJackCnt = 19;
static SceUInt32 s_micDetectCnt = 2;
static SceUInt32 s_micDetectWaitCnt = 1;

static int hp_check_wm_thread(SceSize args, void *argp)
{
	HpThreadCtx *ctx = &s_hpThreads[0];
	SceUInt outBits = 0;
	int ret = 0;
	(void)args;
	(void)argp;

	sceKernelSetEventFlag(ctx->evfid, 2u);
	for (;;) {
		int hp = ScePdCtrl_24951A17();
		if (hp < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 901, "scePdCtrlGetHpConnect(), state=0x%08x\n", hp);
		} else if (hp == 0) {
			s_hpState = 1;
		} else {
			int mic = ScePdAudio_9A2A0EB5();
			s_hpState = (mic == 1) ? 3 : 2;
		}
		{
			int r = sceKernelPollEventFlag(ctx->evfid, 1u, 5u, &outBits);
			if (r == 0 && (outBits & 1u) != 0)
				break;
			if (r < 0 && r != ADEV_EVF_COND) {
				ret = r;
				break;
			}
		}
		sceDisplayWaitVblankStart();
	}
	ctx->lastErr = ret;
	return sceKernelExitThread(0);
}

static int hp_check_cx_thread(SceSize args, void *argp)
{
	HpThreadCtx *ctx = &s_hpThreads[1];
	SceUInt outBits = 0;
	int phase = 0, lastLogged = 0, lastMic = -1;
	SceUInt32 jackStreak = 0, waitCnt = 0, micRemain = s_micDetectCnt;
	int ret = 0;
	(void)args;
	(void)argp;

	PD_LOG_DBG("libpdaudiodev.c", 881, "_audioCheckHpStateForCxThread() start\n");
	ScePdAudio_146F4950(0);
	s_micBiasOn = 0;

	ret = sceKernelSetEventFlag(ctx->evfid, 2u);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 890, "sceKernelSetEventFlag() ret=0x%x\n", ret);
		ctx->lastErr = ret;
		return sceKernelExitThread(0);
	}

	for (;;) {
		int hp = ScePdCtrl_24951A17();
		if (hp < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 901, "scePdCtrlGetHpConnect(), state=0x%08x\n", hp);
		} else if (hp == 0) {
			s_hpState = 1;
			if (s_micBiasOn != 0) {
				ScePdAudio_146F4950(0);
				s_micBiasOn = 0;
			}
			jackStreak = 0;
			phase = 0;
			lastMic = -1;
			goto log_and_poll;
		}

		switch (phase) {
		case 0:
			if (++jackStreak >= s_hpJackCnt) {
				s_hpState = 2;
				waitCnt = 0;
				phase = 1;
			}
			break;
		case 1:
			if (waitCnt++ >= s_micDetectWaitCnt) {
				phase = 2;
				micRemain = s_micDetectCnt;
			}
			break;
		case 2:
		{
			int mic;
			ScePdAudio_146F4950(1);
			s_micBiasOn = 1;
			mic = ScePdAudio_9A2A0EB5();
			if (mic != lastMic)
				micRemain = s_micDetectCnt;
			if (micRemain == 1) {
				if (mic == 1) {
					s_hpState = 3;
					lastMic = 1;
					phase = 3;
				} else {
					phase = 3;
					lastMic = mic;
					if (s_hpState != 3) {
						ScePdAudio_146F4950(0);
						s_micBiasOn = 0;
					}
				}
			} else {
				--micRemain;
				lastMic = mic;
				if (s_hpState != 3) {
					ScePdAudio_146F4950(0);
					s_micBiasOn = 0;
				}
			}
			break;
		}
		case 3:
		default:
			break;
		}

log_and_poll:
		if (lastLogged != s_hpState) {
			PD_LOG_DBG("libpdaudiodev.c", 980, "hpState = %d\n", s_hpState);
			lastLogged = s_hpState;
		}
		{
			int r = sceKernelPollEventFlag(ctx->evfid, 1u, 5u, &outBits);
			if (r == 0 && (outBits & 1u) != 0) {
				ret = 0;
				break;
			}
			if (r < 0 && r != ADEV_EVF_COND) {
				PD_LOG_ERR("libpdaudiodev.c", 992, "sceKernelPollEventFlag() ret=0x%x\n", r);
				ret = r;
				break;
			}
		}
		sceDisplayWaitVblankStart();
	}

	PD_LOG_DBG("libpdaudiodev.c", 1000, "_audioCheckHpStateThread() end, ret=0x%08x\n", ret);
	ctx->lastErr = ret;
	return sceKernelExitThread(0);
}

int pdLibAudioDevInit(void)
{
	SceUInt8 hwInfo[20];
	int ret;

	s_codecIsCx = 0;
	s_outputVolume = 0;
	s_hpState = 0;
	s_micBiasOn = 0;
	s_outputSelect = 0;
	s_hpJackCnt = 19;
	s_micDetectCnt = 2;
	s_micDetectWaitCnt = 1;

	memset(hwInfo, 0, sizeof(hwInfo));
	ret = vshSysconGetHardwareInfo2Wrapper(hwInfo);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 1167, "vshSysconGetHardwareInfo2() fail (%08x)\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 110, "_audioDevCheckCodecIcType(), ret=0x%08x\n", ret);
		return ret;
	}
	s_codecIsCx = (hwInfo[0] & 0x40u) != 0;
	PD_LOG_DBG("libpdaudiodev.c", 1177, "codecType=%d\n", s_codecIsCx);

	ret = ScePdAudio_E8F72377(0, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 160, "scePdAudioOutputDevice() ret=0x%x\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 117, "pdLibAudioDevOutputSelect(), ret=0x%08x\n", ret);
		return ret;
	}
	ret = ScePdAudio_CEDAF82B(1);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 180, "scePdAudioCodecOutputSelect() ret=0x%x\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 117, "pdLibAudioDevOutputSelect(), ret=0x%08x\n", ret);
		return ret;
	}
	s_outputSelect = 1;

	ret = ScePdAudio_F802726E(0);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 298, "scePdAudioCodecInputSelect() ret=0x%x\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 125, "pdLibAudioDevInputSelect(), ret=0x%08x\n", ret);
		return ret;
	}

	s_outputVolume = 30;
	ret = ScePdAudio_999FAF7E(30);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 340, "scePdAudioCodecOutputVolume() ret=0x%x\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 132, "pdLibAudioDevOutputVolume(), ret=0x%08x\n", ret);
	}
	return ret;
}

int pdLibAudioDevOutputSelect(int port, int path)
{
	int isHdmi = (path & 8) != 0;
	int ret = ScePdAudio_E8F72377(port, isHdmi);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 160, "scePdAudioOutputDevice() ret=0x%x\n", ret);
		return ret;
	}
	if (!isHdmi) {
		int mask = path & 7;
		ret = ScePdAudio_CEDAF82B(mask);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 180, "scePdAudioCodecOutputSelect() ret=0x%x\n", ret);
			return ret;
		}
		if ((path & 2) != 0) {
			ret = ScePdAudio_EE7A5A3A(256);
			if (ret < 0) {
				PD_LOG_ERR("libpdaudiodev.c", 188, "scePdAudioCodecDspControl(), ret=0x%08x\n", ret);
				return ret;
			}
		}
	}
	s_outputSelect = path;
	return ret;
}

int pdLibAudioDevOutputSelectSafe(int port, int path)
{
	int ret;

	if (s_codecIsCx == 1 && (path & 3) == 3 && s_outputVolume > 26) {
		s_outputVolume = 26;
		ret = ScePdAudio_999FAF7E(26);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 218, "scePdAudioCodecOutputVolume() ret=0x%x\n", ret);
			return ret;
		}
		PD_LOG_DBG("libpdaudiodev.c", 221, "OutputSelect: Conexant HP+SPK Vol Max Limit\n");
	}
	ret = pdLibAudioDevOutputSelect(port, path);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 228, "pdLibAudioDevOutputSelect(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibAudioDevGetOutputSelect(void)
{
	return s_outputSelect;
}

int pdLibAudioDevOutputDevice(int port, int dev)
{
	int ret = ScePdAudio_E8F72377(port, dev & 1);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 262, "scePdAudioOutputDevice() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevInputSelectEx(int inputMode)
{
	int ret;

	if (inputMode < 0 || inputMode > 3) {
		PD_LOG_ERR("libpdaudiodev.c", 291, "Parameter Error, select=%d\n", inputMode);
		return ADEV_ERR_INVALID_PARAM;
	}
	ret = ScePdAudio_F802726E(inputMode);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 298, "scePdAudioCodecInputSelect() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevInputSelect(int port, int path)
{
	(void)port;
	return pdLibAudioDevInputSelectEx(path);
}

int pdLibAudioDevOutputVolume(int mode)
{
	int ret;

	switch (mode) {
	case 0: s_outputVolume = 30; break;
	case 1: s_outputVolume = 0;  break;
	case 2: if (++s_outputVolume > 30) s_outputVolume = 30; break;
	case 3: if (--s_outputVolume < 0)  s_outputVolume = 0;  break;
	default:
		PD_LOG_ERR("libpdaudiodev.c", 333, "Parameter Mode Error, mode=%d\n", mode);
		return ADEV_ERR_INVALID_PARAM;
	}
	ret = ScePdAudio_999FAF7E(s_outputVolume);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 340, "scePdAudioCodecOutputVolume() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevSetOutputVolume(int mode)
{
	int ret;

	switch (mode) {
	case 0: s_outputVolume = 30; break;
	case 1: s_outputVolume = 0;  break;
	case 2: if (++s_outputVolume > 30) s_outputVolume = 30; break;
	case 3: if (--s_outputVolume < 0)  s_outputVolume = 0;  break;
	default:
		PD_LOG_ERR("libpdaudiodev.c", 376, "Parameter Mode Error, mode=%d\n", mode);
		return ADEV_ERR_INVALID_PARAM;
	}
	if (s_codecIsCx == 1 && (s_outputSelect & 3) == 3 && s_outputVolume > 26) {
		s_outputVolume = 26;
		PD_LOG_DBG("libpdaudiodev.c", 387, "OutputVolume: Conexant HP+SPK Vol Max Limit\n");
	}
	ret = ScePdAudio_999FAF7E(s_outputVolume);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 394, "scePdAudioCodecOutputVolume() ret=0x%x\n", ret);
	else
		PD_LOG_DBG("libpdaudiodev.c", 397, "OutputSelect: SetVolume = %d\n", s_outputVolume);
	return ret;
}

int pdLibAudioDevGetOutputVolume(void)
{
	return s_outputVolume;
}

int pdLibAudioDevGetVolume(void)
{
	return s_outputVolume;
}

int pdLibAudioDevRegisterRead(SceUInt16 reg, SceUInt16 *val)
{
	SceUInt16 buf[2];
	int ret;

	if (val == SCE_NULL) {
		PD_LOG_ERR("libpdaudiodev.c", 420, "Data Parameter NULL\n");
		return ADEV_ERR_INVALID_PARAM;
	}
	buf[0] = reg;
	buf[1] = 0;
	ret = ScePdAudio_09A66DCB(buf);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 428, "scePdAudioCodecReadRegister() ret=0x%x\n", ret);
	else
		*val = buf[1];
	return ret;
}

int pdLibAudioDevRegisterWrite(SceUInt16 reg, SceUInt16 val)
{
	SceUInt16 buf[2];
	int ret;

	buf[0] = reg;
	buf[1] = val;
	ret = ScePdAudio_FFF8A76A(buf);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 449, "scePdAudioCodecWriteRegister() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevCheckHpStateStart(void)
{
	HpThreadCtx *ctx = &s_hpThreads[s_codecIsCx ? 1 : 0];
	SceUID ev, th;
	SceUInt outBits = 0;
	SceUInt timeout = 1000000u;
	int ret;

	if (ctx->thid != -1 || ctx->evfid != -1) {
		PD_LOG_ERR("libpdaudiodev.c", 1025, "Thread Already Start, thId=0x%x\n", ctx->thid);
		return ADEV_ERR_ALREADY_STARTED;
	}
	ev = sceKernelCreateEventFlag(ctx->evfName, 0, 0, SCE_NULL);
	if (ev < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 1033, "sceKernelCreateEventFlag() ret=0x%x\n", ev);
		return ev;
	}
	ctx->evfid = ev;

	th = sceKernelCreateThread(ctx->thName, ctx->entry, 0x100000E0, 0x40000u, 0, 0x70000, SCE_NULL);
	if (th < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 1045, "sceKernelCreateThread() ret=0x%x\n", th);
		return th;
	}
	ctx->thid = th;

	ret = sceKernelStartThread(th, 0, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 1053, "sceKernelStartThread() ret=0x%x\n", ret);
		return ret;
	}
	ret = sceKernelWaitEventFlag(ctx->evfid, 2u, 5u, &outBits, &timeout);
	if (ret < 0 && ret != ADEV_EVF_TIMEOUT) {
		PD_LOG_ERR("libpdaudiodev.c", 1065, "sceKernelWaitEventFlag(), ret=0x%08x\n", ret);
		return ret;
	}
	if (ctx->lastErr < 0) {
		ret = ctx->lastErr;
		ctx->lastErr = 0;
	}
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 545, "_audioThreadStart() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevCheckHpStateStop(SceUInt32 timeoutMs)
{
	HpThreadCtx *ctx = &s_hpThreads[s_codecIsCx ? 1 : 0];
	int ret = 0;

	if (ctx->thid != -1) {
		SceUInt timeoutUs = timeoutMs * 1000u;
		sceKernelSetEventFlag(ctx->evfid, 1u);
		ret = sceKernelWaitThreadEnd(ctx->thid, SCE_NULL, &timeoutUs);
		sceKernelDeleteThread(ctx->thid);
		ctx->thid = -1;
	}
	if (ctx->evfid != -1) {
		sceKernelDeleteEventFlag(ctx->evfid);
		ctx->evfid = -1;
	}
	return ret;
}

int pdLibAudioDevTerm(void)
{
	return pdLibAudioDevCheckHpStateStop(3000);
}

int pdLibAudioDevSetHpDetectParam(const PdAudioHpDetectParam *param)
{
	if (param == SCE_NULL) {
		PD_LOG_ERR("libpdaudiodev.c", 606, "Parameter Error\n");
		return ADEV_ERR_INVALID_PARAM;
	}
	if (s_codecIsCx == 1) {
		s_hpJackCnt = param->hpJackCnt;
		s_micDetectCnt = param->micDetectCnt;
		s_micDetectWaitCnt = param->micDetectWaitCnt;
		PD_LOG_DBG("libpdaudiodev.c", 614, "hpJackCnt        = %d\n", (int)s_hpJackCnt);
		PD_LOG_DBG("libpdaudiodev.c", 615, "micDetectCnt     = %d\n", (int)s_micDetectCnt);
		PD_LOG_DBG("libpdaudiodev.c", 616, "micDetectWaitCnt = %d\n", (int)s_micDetectWaitCnt);
	}
	return SCE_OK;
}

int pdLibAudioDevGetHpState(void)
{
	return s_hpState;
}

int pdLibAudioDevGetMicStateEx(void)
{
	int ret = ScePdCtrl_29483FED();
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 632, "scePdCtrlGetIfConnect(), ret=0x%08x\n", ret);
		return ret;
	}
	return (ret == 1) ? 1 : 0;
}

int pdLibAudioDevGetChipRev(SceUInt8 *outRev)
{
	SceUInt16 regVal = 0;
	int ret;

	if (outRev == SCE_NULL)
		return ADEV_ERR_INVALID_PARAM;
	if (s_codecIsCx == 1) {
		ret = pdLibAudioDevRegisterRead(0x0113u, &regVal);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 668, "pdLibAudioDevRegisterRead(), ret=0x%08x\n", ret);
			return ret;
		}
		*outRev = (SceUInt8)(regVal & 0x0Fu);
	} else {
		ret = pdLibAudioDevRegisterRead(0x0001u, &regVal);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 676, "pdLibAudioDevRegisterRead(), ret=0x%08x\n", ret);
			return ret;
		}
		*outRev = (SceUInt8)((regVal >> 9) & 0x07u);
	}
	PD_LOG_DBG("libpdaudiodev.c", 681, "chipRev: 0x%02x\n", *outRev);
	return ret;
}

int pdLibAudioDevSetWolfsonGain(void)
{
	int ret = pdLibAudioDevRegisterWrite(90, 155);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 699, "pdLibAudioDevRegisterWrite(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibAudioDevSetOutputFreqEx(int freq, int arg1, int arg2)
{
	int ret = ScePdAudio_4AAEAC25(0, freq, arg1, arg2);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 717, "scePdAudioSetOutputFreq() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevSetOutputFreq(int freq)
{
	return pdLibAudioDevSetOutputFreqEx(freq, 0, 0);
}

int pdLibAudioDevGetHpJackState(int *plugged)
{
	if (plugged != SCE_NULL)
		*plugged = (s_hpState >= 2) ? 1 : 0;
	return SCE_OK;
}

int pdLibAudioDevGetMicState(int *plugged)
{
	if (plugged != SCE_NULL)
		*plugged = (s_hpState == 3) ? 1 : 0;
	return SCE_OK;
}
