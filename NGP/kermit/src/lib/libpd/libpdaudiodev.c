/*
 * NGP/kermit/src/lib/libpd/libpdaudiodev.c
 *
 * Factory audio codec device control (Wolfson / Conexant codec detection,
 * output/input path selection, volume limiting, HP jack / mic monitor,
 * codec register R/W, and sample rate control).
 */

#include "libpd.h"

#define PD_AUDIO_MAX_VOL            30
#define PD_AUDIO_CONEXANT_DUAL_MAX  26
#define PD_AUDIO_ERR_TIMEOUT        ((int)0x80028005)

int vshSysconGetHardwareInfo2Wrapper(void *outBuf);

typedef struct AudioCodecReg {
	SceUInt16 reg;
	SceUInt16 val;
} AudioCodecReg;

static int s_isConexant = 0;
static int s_volume = 0;
static int s_outputSelect = 0;
static int s_hpJackCnt = 19;
static int s_micDetectCnt = 2;
static int s_micDetectWaitCnt = 1;

static SceUID s_hpThreadId = -1;
static SceUID s_hpEventId = -1;
static int    s_hpThreadResult = 0;
static int    s_hpPlugged = 0;
static int    s_micPlugged = 0;

static int audio_check_hp_thread(SceSize args, void *argp)
{
	SceUInt outBits = 0;
	int ret = 0;

	(void)args;
	(void)argp;

	sceKernelSetEventFlag(s_hpEventId, 2u);
	for (;;) {
		int poll = sceKernelPollEventFlag(s_hpEventId, 1u,
		                                  SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
		                                  &outBits);
		if (poll == 0 && (outBits & 1u) != 0)
			break;

		int state = ScePdAudio_146F4950();
		if (state >= 0) {
			s_hpPlugged = (state & 1) ? 1 : 0;
			s_micPlugged = (state & 2) ? 1 : 0;
		}
		sceDisplayWaitVblankStart();
	}

	PD_LOG_DBG("libpdaudiodev.c", 1000, "_audioCheckHpStateThread() end, ret=0x%08x\n", ret);
	s_hpThreadResult = ret;
	return sceKernelExitThread(0);
}

int pdLibAudioDevOutputSelect(int port, int path)
{
	int isHdmi = (path & 8) ? 1 : 0;
	int ret;

	ret = ScePdAudio_E8F72377(port, isHdmi);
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

	if (s_isConexant == 1 && (path & 3) == 3 && s_volume > PD_AUDIO_CONEXANT_DUAL_MAX) {
		s_volume = PD_AUDIO_CONEXANT_DUAL_MAX;
		ret = ScePdAudio_999FAF7E(s_volume);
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

int pdLibAudioDevInputSelect(int port, int select)
{
	int ret;
	(void)port;

	if (select < 0 || select > 3) {
		PD_LOG_ERR("libpdaudiodev.c", 291, "Parameter Error, select=%d\n", select);
		return SCE_PD_ERROR_INVALID_ARG;
	}
	ret = ScePdAudio_F802726E(select);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 298, "scePdAudioCodecInputSelect() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevOutputVolume(int mode)
{
	int vol;
	int ret;

	switch (mode) {
	case 0: vol = PD_AUDIO_MAX_VOL; break;
	case 1: vol = 0; break;
	case 2: vol = (s_volume + 1 <= PD_AUDIO_MAX_VOL) ? (s_volume + 1) : PD_AUDIO_MAX_VOL; break;
	case 3: vol = (s_volume - 1 >= 0) ? (s_volume - 1) : 0; break;
	default:
		PD_LOG_ERR("libpdaudiodev.c", 376, "Parameter Mode Error, mode=%d\n", mode);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	s_volume = vol;
	if (s_isConexant == 1 && (s_outputSelect & 3) == 3 && s_volume > PD_AUDIO_CONEXANT_DUAL_MAX) {
		s_volume = PD_AUDIO_CONEXANT_DUAL_MAX;
		PD_LOG_DBG("libpdaudiodev.c", 387, "OutputVolume: Conexant HP+SPK Vol Max Limit\n");
	}

	ret = ScePdAudio_999FAF7E(s_volume);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 394, "scePdAudioCodecOutputVolume() ret=0x%x\n", ret);
	else
		PD_LOG_DBG("libpdaudiodev.c", 397, "OutputSelect: SetVolume = %d\n", s_volume);
	return ret;
}

int pdLibAudioDevGetVolume(void)
{
	return s_volume;
}

int pdLibAudioDevInit(void)
{
	SceUInt8 hwInfo2[20];
	int ret;

	s_isConexant = 0;
	s_volume = 0;
	s_outputSelect = 0;
	s_hpJackCnt = 19;
	s_micDetectCnt = 2;
	s_micDetectWaitCnt = 1;

	memset(hwInfo2, 0, sizeof(hwInfo2));
	ret = vshSysconGetHardwareInfo2Wrapper(hwInfo2);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 1167, "vshSysconGetHardwareInfo2() fail (%08x)\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 110, "_audioDevCheckCodecIcType(), ret=0x%08x\n", ret);
		return ret;
	}

	s_isConexant = (hwInfo2[0] & 0x40) ? 1 : 0;
	PD_LOG_DBG("libpdaudiodev.c", 1177, "codecType=%d\n", s_isConexant);

	ret = pdLibAudioDevOutputSelect(0, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 117, "pdLibAudioDevOutputSelect(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = pdLibAudioDevInputSelect(0, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 125, "pdLibAudioDevInputSelect(), ret=0x%08x\n", ret);
		return ret;
	}

	s_volume = PD_AUDIO_MAX_VOL;
	ret = ScePdAudio_999FAF7E(s_volume);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudiodev.c", 340, "scePdAudioCodecOutputVolume() ret=0x%x\n", ret);
		PD_LOG_ERR("libpdaudiodev.c", 132, "pdLibAudioDevOutputVolume(), ret=0x%08x\n", ret);
	}
	return ret;
}

int pdLibAudioDevTerm(void)
{
	if (s_hpEventId >= 0) {
		sceKernelSetEventFlag(s_hpEventId, 1u);
		if (s_hpThreadId >= 0) {
			SceUInt timeout = 3000000u;
			sceKernelWaitThreadEnd(s_hpThreadId, SCE_NULL, &timeout);
			sceKernelDeleteThread(s_hpThreadId);
			s_hpThreadId = -1;
		}
		sceKernelDeleteEventFlag(s_hpEventId);
		s_hpEventId = -1;
	}
	return SCE_OK;
}

int pdLibAudioDevSetDetectCounts(const int counts[3])
{
	if (counts == SCE_NULL) {
		PD_LOG_ERR("libpdaudiodev.c", 606, "Parameter Error\n");
		return SCE_PD_ERROR_INVALID_ARG;
	}
	if (s_isConexant == 1) {
		s_hpJackCnt        = counts[0];
		s_micDetectCnt     = counts[1];
		s_micDetectWaitCnt = counts[2];
		PD_LOG_DBG("libpdaudiodev.c", 614, "hpJackCnt        = %d\n", s_hpJackCnt);
		PD_LOG_DBG("libpdaudiodev.c", 615, "micDetectCnt     = %d\n", s_micDetectCnt);
		PD_LOG_DBG("libpdaudiodev.c", 616, "micDetectWaitCnt = %d\n", s_micDetectWaitCnt);
	}
	return SCE_OK;
}

int pdLibAudioDevStartHpCheck(void)
{
	SceUInt outBits = 0;
	SceUInt timeout = 1000000u;
	int ret;

	if (s_hpThreadId != -1 || s_hpEventId != -1) {
		PD_LOG_ERR("libpdaudiodev.c", 1025, "Thread Already Start, thId=0x%x\n", s_hpThreadId);
		return SCE_PD_ERROR_INVALID_ID;
	}

	s_hpEventId = sceKernelCreateEventFlag("AudioHpCheckEvent", 0, 0, SCE_NULL);
	if (s_hpEventId < 0)
		return s_hpEventId;

	s_hpThreadId = sceKernelCreateThread("AudioHpCheckThread", audio_check_hp_thread,
	                                     0x100000E0, 0x40000u, 0, 0x70000, SCE_NULL);
	if (s_hpThreadId < 0)
		return s_hpThreadId;

	ret = sceKernelStartThread(s_hpThreadId, 0, SCE_NULL);
	if (ret < 0)
		return ret;

	ret = sceKernelWaitEventFlag(s_hpEventId, 2u,
	                             SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
	                             &outBits, &timeout);
	if (s_hpThreadResult < 0) {
		ret = s_hpThreadResult;
		s_hpThreadResult = 0;
	}
	return ret;
}

int pdLibAudioDevRegisterRead(SceUInt16 reg, SceUInt16 *val)
{
	AudioCodecReg req;
	int ret;

	if (val == SCE_NULL) {
		PD_LOG_ERR("libpdaudiodev.c", 420, "Data Parameter NULL\n");
		return SCE_PD_ERROR_INVALID_ARG;
	}
	req.reg = reg;
	req.val = 0;
	ret = ScePdAudio_09A66DCB(&req);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 428, "scePdAudioCodecReadRegister() ret=0x%x\n", ret);
	else
		*val = req.val;
	return ret;
}

int pdLibAudioDevGetChipRev(SceUInt8 *outRev)
{
	SceUInt16 val = 0;
	int ret;

	if (s_isConexant == 1) {
		ret = pdLibAudioDevRegisterRead(275, &val);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 668, "pdLibAudioDevRegisterRead(), ret=0x%08x\n", ret);
			return ret;
		}
		*outRev = (SceUInt8)(val & 0xFu);
	} else {
		ret = pdLibAudioDevRegisterRead(1, &val);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudiodev.c", 676, "pdLibAudioDevRegisterRead(), ret=0x%08x\n", ret);
			return ret;
		}
		*outRev = (SceUInt8)((val >> 9) & 7u);
	}
	PD_LOG_DBG("libpdaudiodev.c", 681, "chipRev: 0x%02x\n", *outRev);
	return ret;
}

int pdLibAudioDevSetOutputFreq(int freq)
{
	int ret = ScePdAudio_4AAEAC25(0, freq, 0, 0);
	if (ret < 0)
		PD_LOG_ERR("libpdaudiodev.c", 717, "scePdAudioSetOutputFreq() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioDevGetHpJackState(int *plugged)
{
	if (plugged != SCE_NULL)
		*plugged = s_hpPlugged;
	return SCE_OK;
}

int pdLibAudioDevGetMicState(int *plugged)
{
	if (plugged != SCE_NULL)
		*plugged = s_micPlugged;
	return SCE_OK;
}
