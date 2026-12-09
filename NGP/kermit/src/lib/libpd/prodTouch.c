/*
 * NGP/kermit/src/lib/libpd/prodTouch.c
 *
 * Production jig touch panel info, calibration, and raw panel scan commands.
 */

#include "libpd.h"

int pdProdTouchDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen)
{
	int port = (req != SCE_NULL && reqLen > 0) ? req[0] : 0;
	int ret;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = pdLibTouchGetDeviceInfo(port, res);
		if (ret >= 0) *resLen = 32;
		return ret;
	case 0x01:
		return pdLibTouchCalibrate(port);
	case 0x02:
		ret = pdLibTouchPanelScan(port, (reqLen > 1) ? req[1] : 0, res, 360);
		if (ret >= 0) *resLen = 360;
		return ret;
	default:
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
