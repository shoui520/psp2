/*
 * NGP/kermit/src/lib/libpd/design.c
 *
 * Jig design / engineering verification commands (hardware info, Syscon
 * configstorage scripts, product mode flags, eMMC/userext formatting,
 * and LED / Display / Motion engineering register access).
 */

#include "libpd.h"

int pdInternalGetMotionDeviceInfo(SceUInt32 outInfo[11]);

int pdLibJigDesignDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                           SceUInt8 *res, SceUInt32 *resLen)
{
	int ret = SCE_OK;

	switch (cmdId & 0xFFu) {
	case 0x00: { /* Get hardware info */
		SceUInt32 hwInfo = 0;
		ret = vshSysconGetHardwareInfoWrapper(&hwInfo);
		if (ret >= 0) {
			memcpy(res, &hwInfo, 4);
			*resLen = 4;
		}
		break;
	}
	case 0x01: { /* Get product mode */
		int prodMode = 0;
		ret = sceSblPmMgrGetProductModeForUser(&prodMode);
		if (ret >= 0) {
			memcpy(res, &prodMode, 4);
			*resLen = 4;
		}
		break;
	}
	case 0x02: /* Turn off product mode */
		ret = sceSblPmMgrSetProductModeOffForUser();
		break;
	case 0x03: { /* Get motion device info */
		SceUInt32 info[11];
		ret = pdInternalGetMotionDeviceInfo(info);
		if (ret >= 0) {
			memcpy(res, info, sizeof(info));
			*resLen = sizeof(info);
		}
		break;
	}
	case 0x04: /* Format userext */
		ret = pdLibCommonFormatUserExt();
		break;
	case 0x05: /* Format eMMC */
		ret = pdLibCommonFormatEmmc((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
		break;
	case 0x06: /* LED control */
		if (req == SCE_NULL || reqLen < 2)
			return SCE_PD_ERROR_INVALID_ARG;
		ret = req[1] ? pdLibLedSetOn(req[0]) : pdLibLedSetOff(req[0]);
		break;
	case 0x07: /* Display pattern */
		if (req == SCE_NULL || reqLen < 1)
			return SCE_PD_ERROR_INVALID_ARG;
		ret = pdLibDispEnableHead(req[0]);
		break;
	default:
		PD_LOG_ERR("design.c", 420, "unknown design cmd=0x%04x\n", cmdId);
		ret = SCE_PD_ERROR_INVALID_ARG;
		break;
	}
	return ret;
}
