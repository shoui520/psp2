/*
 * NGP/kermit/src/lib/libpd/prodUsb.c
 *
 * Production jig USB host/device detection and power commands.
 */

#include "libpd.h"

int pdProdUsbDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                      SceUInt8 *res, SceUInt32 *resLen)
{
	int det = 0;
	int ret;
	(void)req;
	(void)reqLen;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = _vshSysconGetUsbDetStatus(&det);
		if (ret >= 0) { memcpy(res, &det, 4); *resLen = 4; }
		return ret;
	case 0x01:
		return SceUdcd_FCD876FB(0);
	default:
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
