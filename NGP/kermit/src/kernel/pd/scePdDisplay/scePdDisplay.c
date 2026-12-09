/*
 * scePdDisplayModule (os0:kd/scePdDisplay.skprx, FW 3.650.011 reset image)
 *
 * Factory diagnostic display controller bridge wrapping SceDisplayForDriver,
 * SceModulemgrForDriver, and SceDsiForDriver. Detects active panel type
 * (SceSamantha=0, SceOled=1, SceLcd=2) and tracks per-head enable/scale state.
 */

#include "pd_common.h"

typedef struct ScePdDisplayHeadState {
	int enabled;
	int scaleX;
	int scaleY;
} ScePdDisplayHeadState;

/* Imported driver functions */
int sceDisplayEnableHead(SceUInt32 head);
int sceDisplayDisableHead(SceUInt32 head);
int SceDisplayForDriver_AF5EE5BE(SceUInt32 head, int scaleX, int scaleY);
int SceDisplayForDriver_D2CED235(SceUInt32 head, int *scaleX, int *scaleY);
int SceDisplayForDriver_EB390A76(int head, int a2, int mode, float brightness)
	__attribute__((pcs("aapcs-vfp")));

int SceModulemgrForDriver_BBE1771C(const char *modName);

int sceGpioSetPortMode(int bus, int port, int mode);
int sceGpioPortSet(int bus, int port);
int sceGpioPortClear(int bus, int port);

int sceDsiStopDisplay(SceUInt32 head);
int sceDsiStopMaster(SceUInt32 head);

/* .bss state (0x28 bytes exact: 4 + 3 * 12) */
static int                   g_panelType;
static ScePdDisplayHeadState g_headState[3];

static int findKernelModule(const char *name)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceModulemgrForDriver_BBE1771C(name);

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplayForDriver_B2DBFD3B(void)
{
	SceUInt32 state = sceSyscallEnter();
	int i;

	g_panelType = -1;
	for (i = 0; i < 3; i++) {
		g_headState[i].enabled = 1;
		g_headState[i].scaleX = 0;
		g_headState[i].scaleY = 0;
	}

	sceSyscallLeave(state);
	return 0;
}

int module_start(SceSize arglen, const void *argp)
{
	ScePdDisplayForDriver_B2DBFD3B();

	if (findKernelModule("SceSamantha") >= 0) {
		g_panelType = 0;
	} else if (findKernelModule("SceOled") >= 0) {
		g_panelType = 1;
	} else if (findKernelModule("SceLcd") >= 0) {
		g_panelType = 2;
	} else {
		g_panelType = -1;
	}

	return SCE_KERNEL_START_SUCCESS;
}

int ScePdDisplayForDriver_B3DB03CF(void)
{
	SceUInt32 state = sceSyscallEnter();

	sceSyscallLeave(state);
	return 0;
}

int ScePdDisplayForDriver_39E355DB(SceUInt32 head, int scaleX, int scaleY)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (head > 2U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceDisplayForDriver_AF5EE5BE(head, scaleX, scaleY);
		if (ret >= 0) {
			g_headState[head].scaleX = scaleX;
			g_headState[head].scaleY = scaleY;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplayForDriver_263C37DE(SceUInt32 head, int *scaleX, int *scaleY)
{
	int ret;

	if (scaleY == NULL || scaleX == NULL || head > 2U)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	ret = SceDisplayForDriver_D2CED235(head, scaleX, scaleY);
	if (ret >= 0) {
		g_headState[head].scaleX = *scaleX;
		g_headState[head].scaleY = *scaleY;
	}
	return ret;
}

int ScePdDisplayForDriver_83078016(SceUInt32 head)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (head > 2U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceDisplayEnableHead(head);
		if (ret >= 0)
			g_headState[head].enabled = 1;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplayForDriver_720B5E37(SceUInt32 head)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (head > 2U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceDisplayDisableHead(head);
		if (ret >= 0)
			g_headState[head].enabled = 0;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplayForDriver_9DFD9526(SceUInt32 head, ScePdDisplayHeadState *outState)
{
	if (outState == NULL || head > 2U)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	*outState = g_headState[head];
	return 0;
}

int ScePdDisplay_A5C68C22(int *userOut)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (userOut != NULL) {
		ret = sceKernelCopyToUser(userOut, &g_panelType, sizeof(g_panelType));
		if (ret >= 0 && g_panelType != -1)
			ret = 0;
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplay_7237387A(int head, int a2, int mode)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (mode == 0) {
		ret = SceDisplayForDriver_EB390A76(head, a2, 0x40, 0.0f);
	} else if ((mode & 0x7F) != 0) {
		float pct = (float)(mode & 0x7F) / 100.0f;
		ret = SceDisplayForDriver_EB390A76(head, a2, (mode & ~0xFF) | 1, pct);
	} else {
		ret = SceDisplayForDriver_EB390A76(head, a2, mode, 0.0f);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplay_95608C6B(const char *modName)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (modName == NULL) {
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	ret = SceModulemgrForDriver_BBE1771C(modName);
	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplay_F510E2FA(SceUInt32 head)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (head > 1U) {
		ret = SCE_ERROR_ERRNO_EINVAL;
	} else {
		ret = sceDsiStopDisplay(head);
		if (ret >= 0)
			ret = sceDsiStopMaster(head);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdDisplay_F39ECC63(SceUInt32 head, int *userScaleX, int *userScaleY)
{
	int scaleX = 0;
	int scaleY = 0;
	int ret;

	if (userScaleY == NULL || userScaleX == NULL || head > 2U)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	ret = SceDisplayForDriver_D2CED235(head, &scaleX, &scaleY);
	if (ret >= 0) {
		ret = sceKernelCopyToUser(userScaleX, &scaleX, sizeof(scaleX));
		if (ret >= 0)
			ret = sceKernelCopyToUser(userScaleY, &scaleY, sizeof(scaleY));
	}
	return ret;
}

int ScePdDisplay_7E472674(SceUInt32 head, ScePdDisplayHeadState *userOut)
{
	int ret;

	if (userOut == NULL || head > 2U)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	ret = sceKernelCopyToUser(userOut, &g_headState[head], sizeof(g_headState[head]));
	return (ret < 0) ? ret : 0;
}
