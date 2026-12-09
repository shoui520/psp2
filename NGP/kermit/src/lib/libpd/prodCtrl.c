/*
 * NGP/kermit/src/lib/libpd/prodCtrl.c
 *
 * Production jig controller AP parameter update and D-key read commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODCTRL_ERR_INVALID_ARG ((int)0x80EE7001)

int pdLibJigCmdCtrlApUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "prodCtrl.c", 43, "pdLibJigCmdCtrlApUpdate");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCtrl.c", 46);
		return PRODCTRL_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodCtrl.c", 54, PRODCTRL_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODCTRL_ERR_INVALID_ARG;
	}

	ret = pdLibCtrlDevApInitParam(3);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibCtrlDevApInitParam() : 0x%08x\n",
		           "prodCtrl.c", 61, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetDKey(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceCtrlData pad;
	SceUInt32 outLen = 0;
	int ret;

	memset(&pad, 0, sizeof(pad));
	pdDbgPrint("%s:%d: debug: Called %s\n", "prodCtrl.c", 83, "pdLibJigCmdGetDKey");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCtrl.c", 86);
		return PRODCTRL_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodCtrl.c", 94, PRODCTRL_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODCTRL_ERR_INVALID_ARG;
	}

	ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlGetBuffer() : 0x%08x\n", "prodCtrl.c", 101, ret);
	} else {
		prmBuf[4] = (SceUInt8)(pad.buttons & 0xFFu);
		prmBuf[5] = (SceUInt8)((pad.buttons >> 8) & 0xFFu);
		prmBuf[6] = (SceUInt8)((pad.buttons >> 16) & 0xFFu);
		prmBuf[7] = (SceUInt8)((pad.buttons >> 24) & 0xFFu);
		outLen = 4;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}
