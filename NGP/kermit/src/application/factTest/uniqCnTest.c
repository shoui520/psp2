/*
 * NGP/kermit/src/application/factTest/uniqCnTest.c
 *
 * Unique connector / USBD Jig accessory communication test commands for
 * SDK 4.00 factTest.
 */

#include "factTest.h"

#define UNIQ_CN_ERR_SEND_ZERO   ((int)0x80EE84B1)
#define UNIQ_CN_ERR_NOT_INIT    ((int)0x80EE6F04)
#define UNIQ_CN_ERR_STATE       ((int)0x80EE6F05)

static SceInt32 s_usbdJigAccActive;

int pdTestUniqCnCmdSend(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int status = 0;
	int ret;
	int i;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "uniqCnTest.c", 62);
		return FACT_ERR_INVALID_ARG;
	}
	if (s_usbdJigAccActive == 0) {
		*prmLen = 0;
		return UNIQ_CN_ERR_NOT_INIT;
	}

	for (i = 60; i != 0; i--) {
		ret = pdLibUsbdJigAccGetStatus(&status);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibUsbdJigAccGetStatus() failed: 0x%08x\n", "uniqCnTest.c", 181, ret);
			*prmLen = 0;
			return ret;
		}
		if (status != 0)
			break;
		sceKernelDelayThread(500000);
	}

	ret = pdLibUsbdJigAccSend(prmBuf, *prmLen);
	if (ret == (int)*prmLen)
		ret = 0;
	else if (ret == 0)
		ret = UNIQ_CN_ERR_SEND_ZERO;

	*prmLen = 0;
	return ret;
}

int pdTestUniqCnCmdInit(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "uniqCnTest.c", 98);
		return FACT_ERR_INVALID_ARG;
	}
	if (s_usbdJigAccActive == 1) {
		ret = UNIQ_CN_ERR_STATE;
	} else {
		ret = pdLibUsbdJigAccInit();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibUsbdJigAccInit() failed: 0x%08x\n", "uniqCnTest.c", 110, ret);
		else
			s_usbdJigAccActive = 1;
	}
	*prmLen = 0;
	return ret;
}

int pdTestUniqCnCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "uniqCnTest.c", 136);
		return FACT_ERR_INVALID_ARG;
	}
	if (s_usbdJigAccActive == 0) {
		ret = UNIQ_CN_ERR_STATE;
	} else {
		ret = pdLibUsbdJigAccEnd();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibUsbdJigAccEnd() failed: 0x%08x\n", "uniqCnTest.c", 148, ret);
		else
			s_usbdJigAccActive = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdTestUniqCnRun(void)
{
	SceUInt8 dummy[8];
	SceUInt32 len = 0;
	int ret;

	ret = pdTestUniqCnCmdInit(dummy, &len);
	if (ret < 0)
		return ret;
	len = 0;
	return pdTestUniqCnCmdEnd(dummy, &len);
}
