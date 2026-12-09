/*
 * NGP/kermit/src/application/factTest/anadevCalib.c
 *
 * Analog device calibration Jig command handlers for SDK 4.00 factTest.
 */

#include "factTest.h"

int pdTestAnadevCalibCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "anadevCalib.c", 33, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=0x%08lx\n",
		           "anadevCalib.c", 40, FACT_ERR_INVALID_ARG, (unsigned long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	ret = pdLibCtrlDevApInitParam(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlDevApInitParam(), ret=0x%08x\n", "anadevCalib.c", 47, ret);
	} else {
		ret = pdLibCtrlSetSamplingMode(1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode(), ret=0x%08x\n", "anadevCalib.c", 54, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdTestAnadevCalibCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "anadevCalib.c", 76, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=0x%08lx\n",
		           "anadevCalib.c", 83, FACT_ERR_INVALID_ARG, (unsigned long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	ret = pdLibCtrlSetSamplingMode(0);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode(), ret=0x%08x\n", "anadevCalib.c", 90, ret);
	*prmLen = 0;
	return ret;
}

int pdTestAnadevCalibCmdWriteApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 param[16];
	int ret;

	memset(param, 0, sizeof(param));
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "anadevCalib.c", 116, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 16) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "anadevCalib.c", 123, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	memcpy(param, prmBuf, 16);
	ret = pdLibCtrlDevWriteApParam(param);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibCtrlDevWriteApParam(), ret=0x%08x\n", "anadevCalib.c", 134, ret);
	*prmLen = 0;
	return ret;
}

int pdTestAnadevCalibCmdReadApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 param[16];
	int ret;

	memset(param, 0, sizeof(param));
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "anadevCalib.c", 160, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "anadevCalib.c", 167, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	ret = pdLibCtrlDevReadApParam(param);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlReadApParam(), ret=0x%08x\n", "anadevCalib.c", 174, ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(&prmBuf[4], param, 16);
	*prmLen = 16;
	return ret;
}

int pdTestAnadevCalibCmdGetApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 param[16];
	int ret;

	memset(param, 0, sizeof(param));
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "anadevCalib.c", 206, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "anadevCalib.c", 213, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	ret = pdLibCtrlDevApGetParam(param, sizeof(param));
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlDevApGetParam(), ret=0x%08x\n", "anadevCalib.c", 220, ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(&prmBuf[4], param, 16);
	*prmLen = 16;
	return ret;
}

int pdTestAnadevCalibCmdTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "anadevCalib.c", 246);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "anadevCalib.c", 254, FACT_ERR_INVALID_ARG, (long)*prmLen);
		return FACT_ERR_INVALID_ARG;
	}
	g_factJigStopFlag = 1;
	*prmLen = 0;
	return 0;
}

int pdTestAnadevCalibRun(void)
{
	return pdTestCtrlAnadevCalib();
}

int pdTestAnadevCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 buf[32];
	SceUInt32 len = (inLen <= 24u) ? (SceUInt32)inLen : 24u;
	int ret;

	memset(buf, 0, sizeof(buf));
	if (inBuf != NULL && len != 0)
		memcpy(buf, inBuf, len);

	switch (cmd) {
	case 0x01: ret = pdTestAnadevCalibCmdStart(buf, &len); break;
	case 0x02: ret = pdTestAnadevCalibCmdStop(buf, &len); break;
	case 0x03: ret = pdTestAnadevCalibCmdWriteApParam(buf, &len); break;
	case 0x04: ret = pdTestAnadevCalibCmdReadApParam(buf, &len); break;
	case 0x05: ret = pdTestAnadevCalibCmdGetApParam(buf, &len); break;
	case 0x06: ret = pdTestAnadevCalibCmdTestStop(buf, &len); break;
	default:   ret = FACT_ERR_INVALID_CMD; len = 0; break;
	}
	if (outBuf != NULL && outLen != NULL) {
		if (len != 0)
			memcpy(outBuf, &buf[4], len);
		*outLen = len;
	}
	return ret;
}
