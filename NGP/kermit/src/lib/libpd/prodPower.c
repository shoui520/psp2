/*
 * NGP/kermit/src/lib/libpd/prodPower.c
 *
 * Production jig power, battery, charger, AC supply, and Syscon commands.
 */

#include "libpd.h"

int pdProdPowerDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen)
{
	int ret = SCE_OK;
	int val = 0;

	switch (cmdId & 0xFFu) {
	case 0x00: /* Get hardware info */
		val = ScePdPower_0C1BD4E1();
		memcpy(res, &val, 4);
		*resLen = 4;
		break;
	case 0x01: /* Get battery relative capacity */
		ret = ScePdPower_305AD34A(&val);
		if (ret >= 0) { memcpy(res, &val, 4); *resLen = 4; }
		break;
	case 0x02: /* Get battery calibration data */
		ret = ScePdPower_39C43C0A(res, 16);
		if (ret >= 0) *resLen = 16;
		break;
	case 0x03: /* Control battery charge */
		ret = ScePdPower_A920A2DF((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
		break;
	case 0x04: /* Control AC supply current */
		ret = ScePdPower_24BBB3C9((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
		break;
	case 0x05: /* Control charging current */
		ret = ScePdPower_FC7CCA6C((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
		break;
	case 0x06: /* Manual charge mode */
		ret = ScePdSyscon_C3835745((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
		break;
	case 0x07: /* Request standby / cold reset */
		if (req != SCE_NULL && reqLen > 0 && req[0] == 1)
			ret = scePowerRequestColdReset();
		else
			ret = scePowerRequestStandby();
		break;
	default:
		PD_LOG_ERR("prodPower.c", 220, "unknown prodPower cmd=0x%04x\n", cmdId);
		ret = SCE_PD_ERROR_INVALID_ARG;
		break;
	}
	return ret;
}
