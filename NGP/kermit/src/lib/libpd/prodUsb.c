/*
 * NGP/kermit/src/lib/libpd/prodUsb.c
 *
 * Production jig USB detection status command (Dolce / PS Vita TV only)
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODUSB_ERR_INVALID_ARG ((int)0x80EE7001)
#define PRODUSB_ERR_UNSUPPORTED ((int)0x80EE7002)

int pdLibJigCmdUsbGetDetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 detStatus = 0;
	SceUInt32 outLen = 0;
	int hwType, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodUsb.c", 45);
		return PRODUSB_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodUsb.c", 52, (long)*prmLen);
		*prmLen = 0;
		return PRODUSB_ERR_INVALID_ARG;
	}

	hwType = pdLibCommonGetHwType();
	pdDbgPrint("%s:%d: debug: hardware info = 0x%08x\n", "prodUsb.c", 59, hwType);
	if ((hwType & PD_HW_TYPE_DOLCE_MASK) == 0) {
		pdDbgPrint("%s:%d: error: 4810 command is not supported.\n", "prodUsb.c", 65);
		*prmLen = 0;
		return PRODUSB_ERR_UNSUPPORTED;
	}

	ret = vshSysconGetUsbDetStatusWrapper(&detStatus);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSysconGetUsbDetStatus() failed (%08x)\n",
		           "prodUsb.c", 70, ret);
	} else {
		prmBuf[4] = (SceUInt8)(detStatus & 0xFFu);
		outLen = 1;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}
