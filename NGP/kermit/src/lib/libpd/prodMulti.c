/*
 * NGP/kermit/src/lib/libpd/prodMulti.c
 *
 * Production jig Multi-Connector power/UART sense commands.
 */

#include "libpd.h"

int pdProdMultiDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen)
{
	int info = 0;
	int ret;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = ScePdUart_7DD853FC(&info);
		if (ret >= 0) { memcpy(res, &info, 4); *resLen = 4; }
		return ret;
	case 0x01:
		return ScePdPower_E0ECB6EE((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
	case 0x02:
		ret = ScePdPower_6F214E15(&info);
		if (ret >= 0) { memcpy(res, &info, 4); *resLen = 4; }
		return ret;
	default:
		PD_LOG_ERR("prodMulti.c", 80, "unknown prodMulti cmd=0x%04x\n", cmdId);
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
