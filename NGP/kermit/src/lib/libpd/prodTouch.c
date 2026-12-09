/*
 * NGP/kermit/src/lib/libpd/prodTouch.c
 *
 * Production jig Cypress touch panel scan, calibration, and self-test commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODTOUCH_ERR_INVALID_ARG ((int)0x80EE7001)

int pdLibJigCmdTpCypStopTouchDataScan(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 57, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 64, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		ret = pdLibTouchDevCypStopTouchDataScan(1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypStopTouchDataScan(), ret=0x%08x\n",
			           "prodTouch.c", 70, ret);
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypStopTouchDataScan(), ret=0x%08x\n",
	           "prodTouch.c", 75, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdTpCypRestartTouchDataScan(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 91, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 98, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		ret = pdLibTouchDevCypRestartTouchDataScan(1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypRestartTouchDataScan(), ret=0x%08x\n",
			           "prodTouch.c", 104, ret);
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypRestartTouchDataScan(), ret=0x%08x\n",
	           "prodTouch.c", 109, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdTpCypExecCalibration(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int mode, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 126, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 133, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else if (prmBuf[0] == 0u) {
		mode = 0;
		ret = pdLibTouchDevCypExecCalibration(1, mode);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypExecCalibration(), ret=0x%08x\n",
			           "prodTouch.c", 151, ret);
	} else if (prmBuf[0] == 1u) {
		mode = 2;
		ret = pdLibTouchDevCypExecCalibration(1, mode);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypExecCalibration(), ret=0x%08x\n",
			           "prodTouch.c", 151, ret);
	} else {
		pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
		           "prodTouch.c", 144, prmBuf[0]);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypExecCalibration(), ret=0x%08x\n",
	           "prodTouch.c", 156, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdTpCypGetCalibrationData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 req[6];
	SceUInt8 resp[18];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 175, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 182, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		memset(req, 0, sizeof(req));
		memset(resp, 0, sizeof(resp));
		req[0] = 1;
		req[4] = 10;
		ret = pdLibTouchDevCypGetCalibrationData(req, resp);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypGetCalibrationData(), ret=0x%08x\n",
			           "prodTouch.c", 194, ret);
		} else {
			memcpy(prmBuf + 4, resp + 2, 10u);
			outLen = 10;
		}
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypGetCalibrationData(), ret=0x%08x\n",
	           "prodTouch.c", 206, ret);
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdTpCypInitPanelScan(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 223, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 230, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		ret = pdLibTouchDevCypInitPanelScan(1, 0);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypInitPanelScan(), ret=0x%08x\n",
			           "prodTouch.c", 236, ret);
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypInitPanelScan(), ret=0x%08x\n",
	           "prodTouch.c", 241, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdTpCypExecPanelScan(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 258, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 265, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		ret = pdLibTouchDevCypExecPanelScan(1, 0);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypExecPanelScan(), ret=0x%08x\n",
			           "prodTouch.c", 271, ret);
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypExecPanelScan(), ret=0x%08x\n",
	           "prodTouch.c", 276, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdTpCypGetPanelScanData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt16 scanBuf[180];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 297, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 304, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		memset(scanBuf, 0, sizeof(scanBuf));
		ret = pdLibTouchDevCypGetPanelScanData(scanBuf, 180, 1, 2);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypGetPanelScanData(), ret=0x%08x\n",
			           "prodTouch.c", 313, ret);
		} else {
			int i;
			for (i = 0; i < 180; ++i) {
				prmBuf[4 + 2 * i] = (SceUInt8)(scanBuf[i] & 0xFF);
				prmBuf[5 + 2 * i] = (SceUInt8)((scanBuf[i] >> 8) & 0xFF);
			}
			outLen = 360;
		}
	}
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypGetPanelScanData(), ret=0x%08x\n",
	           "prodTouch.c", 326, ret);
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdTpCypExecSelfTest(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 testResult = 0;
	SceUInt32 outLen = 0;
	int testType, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n",
		           "prodTouch.c", 344, PRODTOUCH_ERR_INVALID_ARG);
		return PRODTOUCH_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld) ret=0x%08x\n",
		           "prodTouch.c", 351, (long)*prmLen, PRODTOUCH_ERR_INVALID_ARG);
		ret = PRODTOUCH_ERR_INVALID_ARG;
	} else {
		if (prmBuf[0] == 0u)
			testType = 1;
		else if (prmBuf[0] == 1u)
			testType = 3;
		else if (prmBuf[0] == 2u)
			testType = 4;
		else {
			pdDbgPrint("%s:%d: error: Parameter Error, param=0x%02x\n",
			           "prodTouch.c", 362, prmBuf[0]);
			ret = PRODTOUCH_ERR_INVALID_ARG;
			goto done;
		}

		ret = pdLibTouchDevCypExecSelfTest(&testResult, 1, testType);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibTouchDevCypExecSelfTest(), ret=0x%08x\n",
			           "prodTouch.c", 369, ret);
		} else {
			prmBuf[4] = (SceUInt8)(testResult & 0xFFu);
			outLen = 1;
		}
	}

done:
	pdDbgPrint("%s:%d: debug: pdLibJigCmdTpCypExecSelfTest(), ret=0x%08x\n",
	           "prodTouch.c", 378, ret);
	*prmLen = outLen;
	return ret;
}
