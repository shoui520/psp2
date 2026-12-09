/*
 * NGP/kermit/src/lib/libpd/prodSdif.c
 *
 * Production jig eMMC / SD / GameCard read/write/verify commands.
 */

#include "libpd.h"

int pdProdSdifDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                       SceUInt8 *res, SceUInt32 *resLen)
{
	int ret = SCE_OK;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = pdLibMmcGetCid(res, 16);
		if (ret >= 0) *resLen = 16;
		break;
	case 0x01:
		ret = pdLibMmcGetExtCsd(res, 512);
		if (ret >= 0) *resLen = 512;
		break;
	case 0x02:
		ret = pdLibMmcGpioReset();
		break;
	case 0x03: {
		int ins = 0;
		ret = pdLibSdCheckInsert((req != SCE_NULL && reqLen > 0) ? req[0] : 0, &ins);
		if (ret >= 0) { memcpy(res, &ins, 4); *resLen = 4; }
		break;
	}
	default:
		PD_LOG_ERR("prodSdif.c", 140, "unknown prodSdif cmd=0x%04x\n", cmdId);
		ret = SCE_PD_ERROR_INVALID_ARG;
		break;
	}
	return ret;
}
