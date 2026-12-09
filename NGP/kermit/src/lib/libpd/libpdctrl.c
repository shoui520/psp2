/*
 * NGP/kermit/src/lib/libpd/libpdctrl.c
 *
 * Mutex-protected controller sampling wrapper over SceCtrl.
 */

#include "libpd.h"

#define PD_CTRL_ERR_INVALID_PARAM   ((int)0x80EE4C01)
#define PD_CTRL_ERR_ALREADY_INIT    ((int)0x80EE4C05)
#define PD_CTRL_ERR_NOT_INIT        ((int)0x80EE4C06)

static SceUID s_ctrlMutex = -1;

int pdLibCtrlInit(void)
{
	SceUID mid;

	if (s_ctrlMutex != -1) {
		PD_LOG_ERR("libpdctrl.c", 27, "PdCtrlLibrary is already running... , ret=0x%08x\n",
		           PD_CTRL_ERR_ALREADY_INIT);
		return PD_CTRL_ERR_ALREADY_INIT;
	}

	mid = sceKernelCreateMutex("PdCtrlLibraryMutex", 0, 0, SCE_NULL);
	if (mid < 0) {
		s_ctrlMutex = -1;
		PD_LOG_ERR("libpdctrl.c", 39, "sceKernelCreateMutex(), ret=%08x\n", mid);
		return mid;
	}
	s_ctrlMutex = mid;
	return SCE_OK;
}

int pdLibCtrlTerm(void)
{
	int ret;

	if (s_ctrlMutex == -1)
		return PD_CTRL_ERR_NOT_INIT;

	ret = sceKernelDeleteMutex(s_ctrlMutex);
	if (ret < 0)
		PD_LOG_ERR("libpdctrl.c", 61, "sceKernelDeleteMutex(), ret=0x%08x\n", ret);
	s_ctrlMutex = -1;
	return ret;
}

int pdLibCtrlDevSetSamplingMode(int mode)
{
	return sceCtrlSetSamplingMode(mode);
}

int pdLibCtrlDevGetSamplingMode(int *mode)
{
	return sceCtrlGetSamplingMode(mode);
}

int pdLibCtrlGetBuffer(int type, int port, SceCtrlData *padData, int count)
{
	int ret = sceKernelTryLockMutex(s_ctrlMutex, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrl.c", 103, "sceKernelTryLockMutex(), ret=0x%08x\n", ret);
		return ret;
	}

	if (padData == SCE_NULL) {
		PD_LOG_ERR("libpdctrl.c", 109, "Invalid Param!(NULL) ret=0x%08x\n",
		           PD_CTRL_ERR_INVALID_PARAM);
		sceKernelUnlockMutex(s_ctrlMutex, 1);
		return PD_CTRL_ERR_INVALID_PARAM;
	}

	switch (type) {
	case 0: ret = sceCtrlReadBufferPositive(port, padData, count); break;
	case 1: ret = sceCtrlReadBufferNegative(port, padData, count); break;
	case 2: ret = sceCtrlPeekBufferPositive(port, padData, count); break;
	case 3: ret = sceCtrlPeekBufferNegative(port, padData, count); break;
	default: ret = PD_CTRL_ERR_INVALID_PARAM; break;
	}

	if (ret < 0)
		PD_LOG_ERR("libpdctrl.c", 133, "sceCtrlGetBuffer(), ret=0x%08x\n", ret);

	sceKernelUnlockMutex(s_ctrlMutex, 1);
	return ret;
}

int pdLibCtrlCheckButtonReleased(SceUInt32 mask)
{
	SceCtrlData pad;
	int ret = pdLibCtrlGetBuffer(0, 0, &pad, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdctrl.c", 156, "pdLibCtrlGetBuffer(), ret=0x%08x\n", ret);
		return ret;
	}
	return (pad.buttons & mask) == 0;
}

int pdLibCtrlReadPad(SceCtrlData *pad)
{
	return pdLibCtrlGetBuffer(0, 0, pad, 1);
}

int pdLibCtrlWaitButton(SceUInt32 mask, SceUInt32 timeoutMs)
{
	SceUInt32 elapsed = 0;
	SceCtrlData pad;

	for (;;) {
		int ret = pdLibCtrlGetBuffer(0, 0, &pad, 1);
		if (ret < 0)
			return ret;
		if ((pad.buttons & mask) != 0)
			return (int)(pad.buttons & mask);
		if (timeoutMs > 0 && elapsed >= timeoutMs)
			return 0;
		sceKernelDelayThread(16000);
		elapsed += 16;
	}
}

int pdLibCtrlSetSamplingMode(int mode)
{
	return pdLibCtrlDevSetSamplingMode(mode);
}

int pdLibCtrlReadBufferPositive(int type, int port, SceCtrlData *padData, int count)
{
	return pdLibCtrlGetBuffer(type, port, padData, count);
}
