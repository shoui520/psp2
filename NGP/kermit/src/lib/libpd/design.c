/*
 * NGP/kermit/src/lib/libpd/design.c
 *
 * Jig commands for reading and writing hardware device counts and
 * 61-byte manufacturing configuration info in IDStorage for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define DESIGN_ERR_INVALID_ARG  ((int)0x80EE7001)
#define DESIGN_ERR_COMPARE      ((int)0x80EE7060)

int pdLibJigCmdSetComNum(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 78);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 85, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetComNum(prmBuf[0]);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetComNum : 0x%08x\n", "design.c", 94, ret);
	} else {
		SceUInt8 v = prmBuf[0];
		ret = pdLibIdStorageWriteLoadedDeviceData(&v, 1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageWriteLoadedDeviceData : 0x%08x\n", "design.c", 101, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetComNum(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 val = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 128);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 135, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetComNum(&val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetComNum : 0x%08x\n", "design.c", 142, ret);
	} else {
		prmBuf[4] = val;
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

#define DEFINE_DESIGN_SET_U8(fnName, lineNull, lineLen, lineErr, idFn, idFnName) \
int fnName(SceUInt8 *prmBuf, SceUInt32 *prmLen) \
{ \
	int ret; \
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) { \
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", (lineNull)); \
		return DESIGN_ERR_INVALID_ARG; \
	} \
	if (*prmLen != 1u) { \
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n", \
		           "design.c", (lineLen), DESIGN_ERR_INVALID_ARG, (long)*prmLen); \
		*prmLen = 0; \
		return DESIGN_ERR_INVALID_ARG; \
	} \
	ret = idFn(prmBuf[0]); \
	if (ret < 0) \
		pdDbgPrint("%s:%d: error: %s : 0x%08x\n", "design.c", (lineErr), (idFnName), ret); \
	*prmLen = 0; \
	return ret; \
}

#define DEFINE_DESIGN_GET_U8(fnName, lineNull, lineLen, lineErr, idFn, idFnName) \
int fnName(SceUInt8 *prmBuf, SceUInt32 *prmLen) \
{ \
	SceUInt8 val = 0; \
	SceUInt32 outLen = 0; \
	int ret; \
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) { \
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", (lineNull)); \
		return DESIGN_ERR_INVALID_ARG; \
	} \
	if (*prmLen != 0u) { \
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n", \
		           "design.c", (lineLen), DESIGN_ERR_INVALID_ARG, (long)*prmLen); \
		*prmLen = 0; \
		return DESIGN_ERR_INVALID_ARG; \
	} \
	ret = idFn(&val); \
	if (ret < 0) { \
		pdDbgPrint("%s:%d: error: %s : 0x%08x\n", "design.c", (lineErr), (idFnName), ret); \
	} else { \
		prmBuf[4] = val; \
		outLen = 1; \
	} \
	*prmLen = outLen; \
	return ret; \
}

DEFINE_DESIGN_SET_U8(pdLibJigCmdSetCpNum,      173, 180, 189, pdLibIdStorageSetCpNum,      "pdLibIdStorageSetCpNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetCpNum,      216, 223, 230, pdLibIdStorageGetCpNum,      "pdLibIdStorageGetCpNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetWlanNum,    260, 267, 276, pdLibIdStorageSetWlanNum,    "pdLibIdStorageSetWlanNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetWlanNum,    303, 310, 317, pdLibIdStorageGetWlanNum,    "pdLibIdStorageGetWlanNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetBtNum,      348, 355, 364, pdLibIdStorageSetBtNum,      "pdLibIdStorageSetBtNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetBtNum,      391, 398, 406, pdLibIdStorageGetBtNum,      "pdLibIdStorageGetBtNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetBatteryNum, 436, 443, 452, pdLibIdStorageSetBatteryNum, "pdLibIdStorageSetBatteryNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetBatteryNum, 479, 486, 493, pdLibIdStorageGetBatteryNum, "pdLibIdStorageGetBatteryNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetHdmiNum,    523, 530, 539, pdLibIdStorageSetHdmiNum,    "pdLibIdStorageSetHdmiNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetHdmiNum,    566, 573, 580, pdLibIdStorageGetHdmiNum,    "pdLibIdStorageGetHdmiNum")

int pdLibJigCmdSetCameraNum(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 611);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 618, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		ret = DESIGN_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x port=%d\n",
		           "design.c", 625, ret, (int)(SceInt8)prmBuf[0]);
	} else {
		ret = pdLibIdStorageSetCameraNum(prmBuf[0], prmBuf[1]);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageSetCameraNum : 0x%08x\n", "design.c", 634, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetCameraNum(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 val = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 662);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 669, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		ret = DESIGN_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x port=%d\n",
		           "design.c", 676, ret, (int)(SceInt8)prmBuf[0]);
	} else {
		ret = pdLibIdStorageGetCameraNum(prmBuf[0], &val);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetCameraNum : 0x%08x\n", "design.c", 683, ret);
		} else {
			prmBuf[4] = val;
			outLen = 1;
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdSetTouchNum(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 714);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 721, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		ret = DESIGN_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x port=%d\n",
		           "design.c", 728, ret, (int)(SceInt8)prmBuf[0]);
	} else {
		ret = pdLibIdStorageSetTouchNum(prmBuf[0], prmBuf[1]);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageSetTouchNum : 0x%08x\n", "design.c", 737, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetTouchNum(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 val = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 765);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 772, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}
	if ((prmBuf[0] & 0xFEu) != 0u) {
		ret = DESIGN_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x port=%d\n",
		           "design.c", 780, ret, (int)(SceInt8)prmBuf[0]);
	} else {
		ret = pdLibIdStorageGetTouchNum(prmBuf[0], &val);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetTouchNum : 0x%08x\n", "design.c", 787, ret);
		} else {
			prmBuf[4] = val;
			outLen = 1;
		}
	}
	*prmLen = outLen;
	return ret;
}

DEFINE_DESIGN_SET_U8(pdLibJigCmdSetSixSenseNum, 818,  825,  834,  pdLibIdStorageSetSixSenseNum, "pdLibIdStorageSetSixSenseNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetSixSenseNum, 861,  868,  875,  pdLibIdStorageGetSixSenseNum, "pdLibIdStorageGetSixSenseNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetEmagNum,     906,  913,  922,  pdLibIdStorageSetEmagNum,     "pdLibIdStorageSetEMagNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetEmagNum,     949,  956,  963,  pdLibIdStorageGetEmagNum,     "pdLibIdStorageGetEmagNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetGpsNum,      994,  1001, 1010, pdLibIdStorageSetGpsNum,      "pdLibIdStorageSetGpsNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetGpsNum,      1037, 1044, 1051, pdLibIdStorageGetGpsNum,      "pdLibIdStorageGetGpsNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetAnadevNum,   1082, 1089, 1098, pdLibIdStorageSetAnadevNum,   "pdLibIdStorageSetAnadevNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetAnadevNum,   1125, 1132, 1139, pdLibIdStorageGetAnadevNum,   "pdLibIdStorageGetAnadevNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetDisplayNum,  1170, 1177, 1186, pdLibIdStorageSetDisplayNum,  "pdLibIdStorageSetDisplayNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetDisplayNum,  1213, 1220, 1227, pdLibIdStorageGetDisplayNum,  "pdLibIdStorageGetDisplayNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetSimNum,      1257, 1264, 1273, pdLibIdStorageSetSimNum,      "pdLibIdStorageSetSimNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetSimNum,      1301, 1308, 1315, pdLibIdStorageGetSimNum,      "pdLibIdStorageGetSimNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetSimPackNum,  1345, 1352, 1361, pdLibIdStorageSetSimPackNum,  "pdLibIdStorageSetSimPackNum")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetSimPackNum,  1388, 1395, 1402, pdLibIdStorageGetSimPackNum,  "pdLibIdStorageGetSimPackNum")
DEFINE_DESIGN_SET_U8(pdLibJigCmdSetComType,     1433, 1440, 1449, pdLibIdStorageSetComType,     "pdLibIdStorageSetComType")
DEFINE_DESIGN_GET_U8(pdLibJigCmdGetComType,     1476, 1483, 1490, pdLibIdStorageGetComType,     "pdLibIdStorageGetSimPackNum")

int pdLibJigCmdGetConfigurationInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 devNums[20];
	SceUInt8 colorVar[8];
	SceUInt8 tempThresh[8];
	SceUInt8 webParam = 0, shutterParam = 0, ledParam = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 1676);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 1683, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetDeviceNum(devNums);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetDeviceNum : 0x%08x\n", "design.c", 1691, ret);
		goto done;
	}
	memcpy(prmBuf + 4, devNums, 17);
	outLen = 17;

	ret = pdLibIdStorageGetAudioParam(prmBuf + 21, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAudioParam : 0x%08x\n", "design.c", 1703, ret);
		goto done;
	}
	outLen = 18;

	memset(colorVar, 0, sizeof(colorVar));
	ret = pdLibIdStorageGetColorVariation(colorVar);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetColorVariation : 0x%08x\n", "design.c", 1713, ret);
		goto done;
	}
	prmBuf[22] = colorVar[0];
	prmBuf[23] = colorVar[2];
	prmBuf[24] = colorVar[3];
	prmBuf[25] = colorVar[4];
	outLen = 22;

	memset(tempThresh, 0, sizeof(tempThresh));
	ret = pdLibIdStorageGetTemperatureThreshold(tempThresh);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetTemperatureThreashold : 0x%08x\n", "design.c", 1727, ret);
		goto done;
	}
	memcpy(prmBuf + 26, tempThresh, 4);
	outLen = 26;

	ret = pdLibIdStorageGetBatteryLotInfo(prmBuf + 30, 32);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetBatteryLotInfo : 0x%08x\n", "design.c", 1740, ret);
		goto done;
	}
	outLen = 58;

	ret = pdLibIdStorageGetWebBrowserParam(&webParam, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetWebBrowserParam() : 0x%08x\n", "design.c", 1749, ret);
		goto done;
	}
	prmBuf[62] = webParam;
	outLen = 59;

	ret = pdLibIdStorageGetShutterParam(&shutterParam, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetShutterParam() : 0x%08x\n", "design.c", 1758, ret);
		goto done;
	}
	prmBuf[63] = shutterParam;
	outLen = 60;

	ret = pdLibIdStorageGetLedInfoParam(&ledParam, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetLedInfoParam() : 0x%08x\n", "design.c", 1767, ret);
		goto done;
	}
	prmBuf[64] = ledParam;
	outLen = 61;

done:
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdSetConfigurationInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 devNums[20];
	SceUInt8 colorVar[8];
	SceUInt8 tempThresh[8];
	SceUInt8 verifyBuf[68];
	SceUInt32 verifyLen = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "design.c", 1526);
		return DESIGN_ERR_INVALID_ARG;
	}
	if (*prmLen != 61u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "design.c", 1533, DESIGN_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return DESIGN_ERR_INVALID_ARG;
	}

	memset(devNums, 0, sizeof(devNums));
	memcpy(devNums, prmBuf, 17);
	ret = pdLibIdStorageSetDeviceNum(devNums);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetDeviceNum : 0x%08x\n", "design.c", 1545, ret);
		goto done;
	}

	{
		SceUInt8 comNum = prmBuf[0];
		ret = pdLibIdStorageWriteLoadedDeviceData(&comNum, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageWriteLoadedDeviceData : 0x%08x\n", "design.c", 1553, ret);
			goto done;
		}
	}

	ret = pdLibIdStorageSetAudioParam(prmBuf[17], 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetAudioParam : 0x%08x\n", "design.c", 1562, ret);
		goto done;
	}

	memset(colorVar, 0, sizeof(colorVar));
	colorVar[0] = prmBuf[18];
	colorVar[2] = prmBuf[19];
	colorVar[3] = prmBuf[20];
	colorVar[4] = prmBuf[21];
	ret = pdLibIdStorageSetColorVariation(colorVar);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetColorVariation : 0x%08x\n", "design.c", 1578, ret);
		goto done;
	}

	memset(tempThresh, 0, sizeof(tempThresh));
	memcpy(tempThresh, prmBuf + 22, 4);
	ret = pdLibIdStorageSetTemperatureThreshold(tempThresh);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetColorVariation : 0x%08x\n", "design.c", 1593, ret);
		goto done;
	}

	ret = pdLibIdStorageSetBatteryLotInfo(prmBuf + 26, 32);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%08x\n", "design.c", 1600, ret);
		goto done;
	}

	ret = pdLibIdStorageWriteData(0x011Au, 0, prmBuf + 58, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteData() : 0x%08x\n", "design.c", 1608, ret);
		goto done;
	}

	ret = pdLibIdStorageWriteData(0x011Bu, 0, prmBuf + 59, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteData() : 0x%08x\n", "design.c", 1616, ret);
		goto done;
	}

	ret = pdLibIdStorageWriteData(0x011Cu, 0, prmBuf + 60, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteData() : 0x%08x\n", "design.c", 1623, ret);
		goto done;
	}

	memset(verifyBuf, 0, sizeof(verifyBuf));
	verifyLen = 0;
	ret = pdLibJigCmdGetConfigurationInfo(verifyBuf, &verifyLen);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibJigCmdGetConfigurationInfo() : 0x%08x\n", "design.c", 1631, ret);
		goto done;
	}
	if (memcmp(prmBuf, verifyBuf + 4, 61) != 0) {
		ret = DESIGN_ERR_COMPARE;
		pdDbgPrint("%s:%d: error: Compare Error\n", "design.c", 1639);
		goto done;
	}
	memcpy(prmBuf + 4, verifyBuf + 4, 61);
	outLen = 61;

done:
	*prmLen = outLen;
	return ret;
}
