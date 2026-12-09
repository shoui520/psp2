/*
 * NGP/kermit/src/lib/libpd/prodUpdate.c
 *
 * Production jig PUP firmware update initiation and progress query commands.
 */

#include "libpd.h"

int pdLibPupUpdateInit(void);

static SceUID s_prodUpdateEvent = -1;

int pdLibJigCmdPupUpdateInit(void)
{
	int ret = pdLibPupUpdateInit();
	if (ret < 0)
		return ret;
	if (s_prodUpdateEvent < 0) {
		s_prodUpdateEvent = sceKernelCreateEventFlag("ProdUpdateEvent", 0, 0, SCE_NULL);
		if (s_prodUpdateEvent < 0)
			return s_prodUpdateEvent;
	}
	return SCE_OK;
}

int pdProdUpdateDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                         SceUInt8 *res, SceUInt32 *resLen)
{
	switch (cmdId & 0xFFu) {
	case 0x00: {
		const char *path = (req != SCE_NULL && reqLen > 0) ? (const char *)req : "ux0:PSP2UPDAT.PUP";
		SceIoStat st;
		if (sceIoGetstat(path, &st) < 0)
			return SCE_PD_ERROR_INVALID_ARG;
		return pdLibPupUpdateStart(path, 0);
	}
	case 0x01: {
		int pct = 0, err = 0;
		int st = pdLibPupUpdateGetProgress(&pct, &err);
		memcpy(res, &st, 4);
		memcpy(res + 4, &pct, 4);
		memcpy(res + 8, &err, 4);
		*resLen = 12;
		return SCE_OK;
	}
	default:
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
