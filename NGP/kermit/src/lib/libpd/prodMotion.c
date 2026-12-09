/*
 * NGP/kermit/src/lib/libpd/prodMotion.c
 *
 * Production jig motion sensor (Barkley STM32) evaluation & calibration commands.
 */

#include "libpd.h"

int pdLibMotionDevGetDeviceInfo(SceUInt32 *outVersionWord);

int pdProdMotionDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                         SceUInt8 *res, SceUInt32 *resLen)
{
	int ret = SCE_OK;
	(void)req;
	(void)reqLen;

	switch (cmdId & 0xFFu) {
	case 0x00: {
		SceUInt32 ver = 0;
		ret = pdLibMotionDevGetDeviceInfo(&ver);
		if (ret >= 0) { memcpy(res, &ver, 4); *resLen = 4; }
		break;
	}
	case 0x01:
		ret = pdLibMotionDevReadRaw(res, 1);
		if (ret >= 0) *resLen = 64;
		break;
	case 0x02:
		ret = pdLibMotionDevReadCalib(res, res + 32);
		if (ret >= 0) *resLen = 64;
		break;
	default:
		PD_LOG_ERR("prodMotion.c", 90, "unknown prodMotion cmd=0x%04x\n", cmdId);
		ret = SCE_PD_ERROR_INVALID_ARG;
		break;
	}
	return ret;
}
