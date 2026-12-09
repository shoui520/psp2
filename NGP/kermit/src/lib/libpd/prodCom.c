/*
 * NGP/kermit/src/lib/libpd/prodCom.c
 *
 * Production jig 3G modem (BBMC) & GPS diagnostic commands.
 */

#include "libpd.h"

int pdProdComDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                      SceUInt8 *res, SceUInt32 *resLen)
{
	int ret = SCE_OK;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = pdLibComInit();
		break;
	case 0x01:
		ret = pdLibComTerm();
		break;
	case 0x02:
		if (req == SCE_NULL || reqLen == 0)
			return SCE_PD_ERROR_INVALID_ARG;
		ret = pdLibComSendAt((const char *)req, (char *)res, 256, 500);
		if (ret >= 0) *resLen = (SceUInt32)strlen((const char *)res);
		break;
	case 0x03:
		ret = pdLibGpsOpen();
		if (ret >= 0) {
			ret = pdLibGpsGetData(res);
			if (ret >= 0) *resLen = 64;
			pdLibGpsClose();
		}
		break;
	default:
		PD_LOG_ERR("prodCom.c", 160, "unknown prodCom cmd=0x%04x\n", cmdId);
		ret = SCE_PD_ERROR_INVALID_ARG;
		break;
	}
	return ret;
}
