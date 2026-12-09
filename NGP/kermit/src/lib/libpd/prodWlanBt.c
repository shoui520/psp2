/*
 * NGP/kermit/src/lib/libpd/prodWlanBt.c
 *
 * Production jig WLAN / Bluetooth RF power and scan commands.
 */

#include "libpd.h"

int pdProdWlanBtDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                         SceUInt8 *res, SceUInt32 *resLen)
{
	int ret = SCE_OK;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = ScePdSyscon_44FD71DB((req != SCE_NULL && reqLen > 0) ? req[0] : 1);
		break;
	case 0x01:
		ret = ScePdSyscon_929AA97B((req != SCE_NULL && reqLen > 0) ? req[0] : 1);
		break;
	case 0x02:
		ret = pdLibWlanScan(res, 8, 500);
		if (ret >= 0) *resLen = 64;
		break;
	case 0x03:
		ret = pdLibBtInquiry(res, 4, 3);
		if (ret >= 0) *resLen = 64;
		break;
	default:
		PD_LOG_ERR("prodWlanBt.c", 110, "unknown prodWlanBt cmd=0x%04x\n", cmdId);
		ret = SCE_PD_ERROR_INVALID_ARG;
		break;
	}
	return ret;
}
