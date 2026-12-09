/*
 * NGP/kermit/src/lib/libpd/prodMulti.c
 *
 * Production jig Multi-Connector (accessory port) commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODMULTI_ERR_INVALID_ARG ((int)0x80EE7001)
#define PRODMULTI_ERR_NO_CONNECT  ((int)0x80EE7030)
#define PRODMULTI_ERR_BAD_TYPE    ((int)0x80EE7031)

int pdLibJigCmdMultiCheckConnect(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 info = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodMulti.c", 64);
		return PRODMULTI_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodMulti.c", 71, (long)*prmLen);
		*prmLen = 0;
		return PRODMULTI_ERR_INVALID_ARG;
	}

	ret = ScePdUart_7DD853FC(&info);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdUartGetMultiCnInfo(), ret=0x%08x\n",
		           "prodMulti.c", 79, ret);
	} else {
		pdDbgPrint("%s:%d: debug: scePdUartGetMultiCnInfo(), info=0x%08x\n",
		           "prodMulti.c", 82, info);
		if ((info & 0x80u) == 0u)
			ret = PRODMULTI_ERR_NO_CONNECT;
		else if ((info & 0xFF00u) == 0x500u)
			ret = 0;
		else
			ret = PRODMULTI_ERR_BAD_TYPE;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdMultiGetWakeupRequest(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 req = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodMulti.c", 119);
		return PRODMULTI_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodMulti.c", 126, (long)*prmLen);
		*prmLen = 0;
		return PRODMULTI_ERR_INVALID_ARG;
	}

	ret = ScePdPower_6F214E15(&req);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdPowerGetWakeupRequest(), ret=0x%08x\n",
		           "prodMulti.c", 134, ret);
	} else {
		pdDbgPrint("%s:%d: debug: scePdPowerGetWakeupRequest(), req=0x%08x\n",
		           "prodMulti.c", 137, req);
		prmBuf[4] = (SceUInt8)(((req ^ 8u) & 8u) != 0u);
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdMultiCtrlPower(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodMulti.c", 159);
		return PRODMULTI_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodMulti.c", 166, (long)*prmLen);
		*prmLen = 0;
		return PRODMULTI_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 1u) {
		pdDbgPrint("%s:%d: error: Param Error, param=%d\n", "prodMulti.c", 176, prmBuf[0]);
		*prmLen = 0;
		return PRODMULTI_ERR_INVALID_ARG;
	}

	ret = ScePdPower_E0ECB6EE(prmBuf[0]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePdPowerCtrlMultiCnPower(), ret=0x%08x\n",
		           "prodMulti.c", 184, ret);
	*prmLen = 0;
	return ret;
}
