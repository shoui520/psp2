/*
 * NGP/kermit/src/lib/libpd/prodMotion.c
 *
 * Production jig motion sensor (Barkley STM32 + Eva info) commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODMOTION_ERR_INVALID_ARG ((int)0x80EE7001)

int pdLibJigCmdMotionGetBarkleyVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 devInfo[11];
	SceUInt32 outLen = 0;
	int ret;

	memset(devInfo, 0xFF, sizeof(devInfo));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodMotion.c", 54, PRODMOTION_ERR_INVALID_ARG);
		return PRODMOTION_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodMotion.c", 61, (long)*prmLen, PRODMOTION_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODMOTION_ERR_INVALID_ARG;
	}

	ret = pdInternalGetMotionDeviceInfo(devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Get Barkley Version ERROR! ret=0x%08x\n",
		           "prodMotion.c", 67, ret);
	} else {
		SceUInt8 *p = (SceUInt8 *)devInfo;
		pdDbgPrint("%s:%d: debug: FwVersion = 0x%04x\n", "prodMotion.c", 71,
		           (unsigned)(devInfo[0] & 0xFFFFu));
		pdDbgPrint("%s:%d: debug: HwInfo = 0x%04x\n", "prodMotion.c", 72,
		           (unsigned)(devInfo[0] >> 16));
		pdDbgPrint("%s:%d: debug: Serial = 0x%08x\n", "prodMotion.c", 73, devInfo[1]);

		/* Pack 36-byte Barkley version payload matching Sony's wire layout */
		memcpy(prmBuf + 4,  p + 0,  4); /* fwVersion + hwInfo */
		memcpy(prmBuf + 8,  p + 8,  2);
		memcpy(prmBuf + 10, p + 4,  4); /* serial */
		memcpy(prmBuf + 14, p + 10, 2);
		memcpy(prmBuf + 16, p + 12, 4);
		memcpy(prmBuf + 20, p + 16, 4);
		memcpy(prmBuf + 24, p + 20, 4);
		memcpy(prmBuf + 28, p + 24, 4);
		memcpy(prmBuf + 32, p + 28, 4);
		prmBuf[36] = p[32];
		prmBuf[37] = 0xFFu;
		prmBuf[38] = 0xFFu;
		prmBuf[39] = 0xFFu;
		outLen = 36;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdMotionGetEvaInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 evaInfo[72];
	SceUInt32 outLen = 0;
	int ret;

	memset(evaInfo, 0xFF, sizeof(evaInfo));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodMotion.c", 135, PRODMOTION_ERR_INVALID_ARG);
		return PRODMOTION_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodMotion.c", 142, (long)*prmLen, PRODMOTION_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODMOTION_ERR_INVALID_ARG;
	}

	ret = sceMotionDevGetEvaInfo(evaInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionDevGetEvaInfo(), ret=0x%08x\n",
		           "prodMotion.c", 149, ret);
	} else {
		pdDbgPrint("%s:%d: debug: sizeof(evaInfo)=%u\n", "prodMotion.c", 153, 72u);
		memset(prmBuf + 4, 0xFF, 128);
		memcpy(prmBuf + 4, evaInfo, 72);
		outLen = 128;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdMotionGetBarkleyVersionEx(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 devInfo[11];
	SceUInt32 outLen = 0;
	int ret;

	memset(devInfo, 0xFF, sizeof(devInfo));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodMotion.c", 183, PRODMOTION_ERR_INVALID_ARG);
		return PRODMOTION_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodMotion.c", 190, (long)*prmLen, PRODMOTION_ERR_INVALID_ARG);
		*prmLen = 0;
		return PRODMOTION_ERR_INVALID_ARG;
	}

	ret = pdInternalGetMotionDeviceInfo(devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Get Barkley Version ERROR! ret=0x%08x\n",
		           "prodMotion.c", 196, ret);
	} else {
		SceUInt8 *p = (SceUInt8 *)devInfo;
		pdDbgPrint("%s:%d: debug: FwVersion = 0x%04x\n", "prodMotion.c", 200,
		           (unsigned)(devInfo[0] & 0xFFFFu));
		pdDbgPrint("%s:%d: debug: HwInfo = 0x%04x\n", "prodMotion.c", 201,
		           (unsigned)(devInfo[0] >> 16));
		pdDbgPrint("%s:%d: debug: Serial = 0x%08x\n", "prodMotion.c", 202, devInfo[1]);

		/* Extended 36-byte Barkley version layout (cmd 0x421d) */
		memcpy(prmBuf + 4,  p + 0,  4);
		memcpy(prmBuf + 8,  p + 8,  2);
		memcpy(prmBuf + 10, p + 4,  4);
		memcpy(prmBuf + 14, p + 10, 2);
		prmBuf[16] = p[12];
		prmBuf[17] = p[13];
		prmBuf[18] = p[18];
		prmBuf[19] = p[19];
		prmBuf[20] = p[21];
		prmBuf[21] = p[22];
		prmBuf[22] = p[23];
		prmBuf[23] = p[20];
		memcpy(prmBuf + 24, p + 24, 4);
		prmBuf[28] = p[28];
		prmBuf[29] = p[29];
		prmBuf[30] = p[14];
		prmBuf[31] = 0;
		prmBuf[32] = 0;
		prmBuf[33] = 0;
		prmBuf[34] = 0;
		prmBuf[35] = 0;
		prmBuf[36] = p[15];
		prmBuf[37] = 0xFFu;
		prmBuf[38] = 0xFFu;
		prmBuf[39] = 0xFFu;
		outLen = 36;
	}
	*prmLen = outLen;
	return ret;
}
