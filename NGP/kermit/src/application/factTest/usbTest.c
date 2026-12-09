/*
 * NGP/kermit/src/application/factTest/usbTest.c
 *
 * USB device controller (UDCD) & micro-USB connection diagnostic tests.
 */

#include "factTest.h"

int pdTestUsbDeviceCheck(void)
{
	int detStatus = 0;
	int ret = _vshSysconGetUsbDetStatus(&detStatus);
	if (ret < 0) {
		PD_LOG_ERR("usbTest.c", 28, "_vshSysconGetUsbDetStatus(), ret=0x%08x\n", ret);
		return ret;
	}
	return detStatus;
}

int pdTestUsbJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                    SceUInt8 *outBuf, SceSize *outLen)
{
	int ret = 0;

	(void)inBuf;
	(void)inLen;
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: {
		int det = pdTestUsbDeviceCheck();
		if (det < 0)
			return det;
		if (outBuf != SCE_NULL) {
			memcpy(outBuf, &det, sizeof(det));
			if (outLen != SCE_NULL)
				*outLen = sizeof(det);
		}
		break;
	}
	default:
		ret = -1;
		break;
	}
	return ret;
}
