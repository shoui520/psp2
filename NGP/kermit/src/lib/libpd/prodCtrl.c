/*
 * NGP/kermit/src/lib/libpd/prodCtrl.c
 *
 * Production jig controller button / analog pad test commands.
 */

#include "libpd.h"

int pdProdCtrlDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                       SceUInt8 *res, SceUInt32 *resLen)
{
	SceCtrlData pad;
	int ret;
	(void)req;
	(void)reqLen;

	switch (cmdId & 0xFFu) {
	case 0x00:
		memset(&pad, 0, sizeof(pad));
		ret = pdLibCtrlReadPad(&pad);
		if (ret >= 0) { memcpy(res, &pad, sizeof(pad)); *resLen = sizeof(pad); }
		return ret;
	case 0x01:
		ret = pdLibCtrlDevApGetDeviceInfo(res);
		if (ret >= 0) *resLen = 9;
		return ret;
	default:
		PD_LOG_ERR("prodCtrl.c", 60, "unknown prodCtrl cmd=0x%04x\n", cmdId);
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
