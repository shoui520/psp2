/*
 * NGP/kermit/src/lib/libpd/libpdcom.c
 *
 * Factory 3G cellular modem (BBMC) control and AT command wrapper over SceBbmc.
 */

#include "libpd.h"

static int s_comInitialized = 0;

int pdLibComInit(void)
{
	int ret;
	if (s_comInitialized)
		return SCE_OK;

	ret = sceBbmcTurnOn();
	if (ret < 0) {
		PD_LOG_ERR("libpdcom.c", 120, "sceBbmcTurnOn() failed: 0x%08x\n", ret);
		return ret;
	}
	ret = sceBbmcUsbExtIfStart();
	if (ret < 0)
		PD_LOG_ERR("libpdcom.c", 128, "sceBbmcUsbExtIfStart() failed: 0x%08x\n", ret);
	s_comInitialized = 1;
	return SCE_OK;
}

int pdLibComTerm(void)
{
	if (!s_comInitialized)
		return SCE_OK;
	sceBbmcUsbExtIfStop();
	sceBbmcTurnOff();
	s_comInitialized = 0;
	return SCE_OK;
}

int pdLibComSendAt(const char *cmd, char *resp, SceSize respSize, SceUInt32 timeoutMs)
{
	int ret;

	if (cmd == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	ret = sceBbmcUsbExtIfWrite(cmd, (SceSize)strlen(cmd));
	if (ret < 0)
		return ret;

	if (timeoutMs > 0)
		sceKernelDelayThread(timeoutMs * 1000u);

	if (resp != SCE_NULL && respSize > 0) {
		memset(resp, 0, respSize);
		ret = sceBbmcUsbExtIfRead(resp, respSize - 1u);
	}
	return ret;
}
