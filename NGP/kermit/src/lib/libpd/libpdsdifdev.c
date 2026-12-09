/*
 * NGP/kermit/src/lib/libpd/libpdsdifdev.c
 *
 * Factory SDIF host controller initialization and card type probing.
 */

#include "libpd.h"

int pdLibMmcDevGetInfo(int slot, void *outInfo);
int pdLibSdDevGetInfo(void *outInfo);

int pdLibSdifModuleStart(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	return SCE_OK;
}

int pdLibSdifModuleStop(void)
{
	return SCE_OK;
}

int pdLibSdifDevInit(int slot)
{
	int ret = ScePdSdif_04433803(slot);
	if (ret < 0)
		PD_LOG_ERR("libpdsdifdev.c", 45, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdifDevDetectCard(void)
{
	void *mmcInfo = malloc(0x398u);
	void *sdInfo;
	int ret;

	if (mmcInfo == SCE_NULL) {
		PD_LOG_ERR("libpdsdifdev.c", 66, "Can't allocate memory\n");
		return (int)0x8001000C;
	}

	sdInfo = malloc(0xC0u);
	if (sdInfo == SCE_NULL) {
		PD_LOG_ERR("libpdsdifdev.c", 72, "Can't allocate memory\n");
		free(mmcInfo);
		return (int)0x8001000C;
	}

	if (pdLibMmcDevGetInfo(1, mmcInfo) >= 0) {
		ret = 1;
	} else {
		int sdRet = pdLibSdDevGetInfo(sdInfo);
		ret = (sdRet < 0) ? sdRet : 0;
	}

	free(mmcInfo);
	free(sdInfo);
	return ret;
}
