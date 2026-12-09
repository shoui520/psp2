/*
 * NGP/kermit/src/lib/libpd/prodCom.c
 *
 * Production jig 3G modem (BBMC/F5521gw), SIM, IMEI/SKU/NV, and GPS commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODCOM_ERR_INVALID_ARG   ((int)0x80EE7001)
#define PRODCOM_ERR_NO_MEMORY     ((int)0x8001000C)
#define PRODCOM_ERR_SKU_OPERATOR  ((int)0x80EE7011)
#define PRODCOM_ERR_SKU_SIMLOCK   ((int)0x80EE7012)
#define PRODCOM_ERR_SKU_CHIPSET   ((int)0x80EE7013)
#define PRODCOM_ERR_SKU_MCP       ((int)0x80EE7014)
#define PRODCOM_ERR_SKU_BAND      ((int)0x80EE7015)
#define PRODCOM_ERR_SKU_BOOTSLOT  ((int)0x80EE7016)
#define PRODCOM_ERR_SKU_PA        ((int)0x80EE7017)
#define PRODCOM_ERR_SKU_SWVER     ((int)0x80EE7018)

static const SceInt32 s_rfModeWcdma[4] = { 9, 15, 22, 29 };
static const SceInt32 s_rfModeGsm[4]   = { 18, 10, 11, 12 };

int pdLibJigCmdComStartFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 127);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 133, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComInit(), ret=0x%08x\n", "prodCom.c", 141, ret);
	} else {
		ret = pdLibComCtrlMode(1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 148, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComInit(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 173);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 179, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComInit();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComInit(), ret=0x%08x\n", "prodCom.c", 187, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComStopFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 212);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 218, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComCtrlMode(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 226, ret);
	} else {
		ret = pdLibComTerm();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComTerm(), ret=0x%08x\n", "prodCom.c", 233, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComTerm(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 258);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 264, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComTerm();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComTerm(), ret=0x%08x\n", "prodCom.c", 272, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComResetTerm(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 297);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 303, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComCtrlMode(11);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 311, ret);
	} else {
		ret = pdLibComTerm();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComTerm(), ret=0x%08x\n", "prodCom.c", 318, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComStartFtm(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 ftmParam[4];
	int comMode, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 345);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 5u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 351, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	if (prmBuf[0] <= 3u) {
		comMode = 7;
		ftmParam[0] = s_rfModeWcdma[prmBuf[0]];
	} else if (prmBuf[0] <= 7u) {
		comMode = 8;
		ftmParam[0] = s_rfModeGsm[prmBuf[0] - 4u];
	} else {
		pdDbgPrint("%s:%d: error: invalid rf_mode = %d\n", "prodCom.c", 374, prmBuf[0]);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ftmParam[1] = (SceInt32)((SceUInt32)prmBuf[1] | ((SceUInt32)prmBuf[2] << 8));
	ftmParam[2] = prmBuf[4]; /* pa_slot */
	ftmParam[3] = prmBuf[3]; /* pdm_rgi */
	pdDbgPrint("%s:%d: debug: rf_mode: %d, channel: %d, pdm_rgi: %d, pa_slot: %d\n",
	           "prodCom.c", 384, ftmParam[0], ftmParam[1], ftmParam[3], ftmParam[2]);

	ret = pdLibComStartFtm(comMode, ftmParam);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComStartFtm(), ret=0x%08x\n", "prodCom.c", 389, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComStopFtm(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 413);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 419, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComStopFtm();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComStopFtm(), ret=0x%08x\n", "prodCom.c", 427, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComGetRssi(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 rssiParam[4];
	SceUInt32 outLen = 0;
	int ret;

	memset(rssiParam, 0, sizeof(rssiParam));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 455);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 461, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	if (prmBuf[0] > 3u) {
		pdDbgPrint("%s:%d: error: invalid rf_mode = %d\n", "prodCom.c", 477, prmBuf[0]);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (prmBuf[3] != 0u && prmBuf[3] != 1u) {
		pdDbgPrint("%s:%d: error: invalid antenna = %d\n", "prodCom.c", 492, prmBuf[3]);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	rssiParam[0] = s_rfModeWcdma[prmBuf[0]];
	rssiParam[1] = prmBuf[3];
	rssiParam[2] = (SceInt32)((SceUInt32)prmBuf[1] | ((SceUInt32)prmBuf[2] << 8));
	pdDbgPrint("%s:%d: debug: rf_mode: %d, channel: %d, antenna: %d\n",
	           "prodCom.c", 498, rssiParam[0], rssiParam[2], rssiParam[1]);

	ret = pdLibComGetRssi(7, rssiParam);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetRssi(), ret=0x%08x\n", "prodCom.c", 503, ret);
	} else {
		SceInt16 agc = (SceInt16)rssiParam[3];
		pdDbgPrint("%s:%d: debug: agc_val: %d\n", "prodCom.c", 507, agc);
		prmBuf[4] = (SceUInt8)(agc & 0xFF);
		prmBuf[5] = (SceUInt8)((agc >> 8) & 0xFF);
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGetRevId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 534);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 540, (long)*prmLen);
		*prmLen = 100;
		return PRODCOM_ERR_INVALID_ARG;
	}

	memset(prmBuf + 4, 0, 100);
	ret = pdLibComGetRevId(prmBuf + 4, 100);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComGetRevId(), ret=0x%08x\n", "prodCom.c", 548, ret);
	*prmLen = 100;
	return ret;
}

int pdLibJigCmdComReadImeiIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 575);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 581, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x0113u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
		           "prodCom.c", 589, ret);
	} else {
		memcpy(prmBuf + 4, leaf, 32);
		outLen = 32;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComCheckSku(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 *idLeaf = SCE_NULL;
	SceUInt32 *modSku = SCE_NULL;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 620);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 626, (long)*prmLen);
		*prmLen = 0;
		pdDbgPrint("%s:%d: debug: pdLibJigCmdComCheckSku(), ret=0x%08x\n",
		           "prodCom.c", 680, PRODCOM_ERR_INVALID_ARG);
		return PRODCOM_ERR_INVALID_ARG;
	}

	idLeaf = (SceUInt32 *)malloc(512u);
	if (idLeaf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "prodCom.c", 634);
		ret = PRODCOM_ERR_NO_MEMORY;
		goto done;
	}
	modSku = (SceUInt32 *)malloc(512u);
	if (modSku == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "prodCom.c", 641);
		free(idLeaf);
		ret = PRODCOM_ERR_NO_MEMORY;
		goto done;
	}

	memset(idLeaf, 0, 512u);
	ret = pdLibIdStorageGetAreaData(0x0113u, idLeaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
		           "prodCom.c", 650, ret);
		goto cleanup;
	}

	memset(modSku, 0, 512u);
	ret = pdLibComGetSku(modSku);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetSku(), ret=0x%08x\n", "prodCom.c", 658, ret);
		goto cleanup;
	}

	if (idLeaf[34] != modSku[34]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), OperatorType Error, id=%d, mod=%d\n",
		           "prodCom.c", 2117, idLeaf[34], modSku[34]);
		ret = PRODCOM_ERR_SKU_OPERATOR;
	} else if (idLeaf[35] != modSku[35]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), SimLocked Error, id=%d, mod=%d\n",
		           "prodCom.c", 2125, idLeaf[35], modSku[35]);
		ret = PRODCOM_ERR_SKU_SIMLOCK;
	} else if (idLeaf[48] != modSku[48]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), ChipsetType Error, id=%d, mod=%d\n",
		           "prodCom.c", 2134, idLeaf[48], modSku[48]);
		ret = PRODCOM_ERR_SKU_CHIPSET;
	} else if (idLeaf[49] != modSku[49]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), McpType Error, id=%d, mod=%d\n",
		           "prodCom.c", 2143, idLeaf[49], modSku[49]);
		ret = PRODCOM_ERR_SKU_MCP;
	} else if (idLeaf[50] != modSku[50]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), BandType Error, id=%d, mod=%d\n",
		           "prodCom.c", 2152, idLeaf[50], modSku[50]);
		ret = PRODCOM_ERR_SKU_BAND;
	} else if (idLeaf[51] != modSku[51]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), BootSlotNumber Error, id=%d, mod=%d\n",
		           "prodCom.c", 2161, idLeaf[51], modSku[51]);
		ret = PRODCOM_ERR_SKU_BOOTSLOT;
	} else if (idLeaf[52] != modSku[52]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), PaType Error, id=%d, mod=%d\n",
		           "prodCom.c", 2170, idLeaf[52], modSku[52]);
		ret = PRODCOM_ERR_SKU_PA;
	} else if (idLeaf[55] != modSku[55]) {
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), SoftwareVersion Error, id=%d, mod=%d\n",
		           "prodCom.c", 2179, idLeaf[55], modSku[55]);
		ret = PRODCOM_ERR_SKU_SWVER;
	} else {
		ret = 0;
	}

	if (ret < 0)
		pdDbgPrint("%s:%d: error: _checkSkuInfo(), ret=0x%08x\n", "prodCom.c", 665, ret);

cleanup:
	free(idLeaf);
	free(modSku);
done:
	*prmLen = 0;
	pdDbgPrint("%s:%d: debug: pdLibJigCmdComCheckSku(), ret=0x%08x\n", "prodCom.c", 680, ret);
	return ret;
}

int pdLibJigCmdComWriteLeaf0113(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 700);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 512u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=0x%ld\n\n",
		           "prodCom.c", 706, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageSetAreaData(0x0113u, prmBuf);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData : 0x%08x\n",
		           "prodCom.c", 714, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComReadLeaf0113(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 outLen = 0;
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 745);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=0x%ld\n\n",
		           "prodCom.c", 751, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x0113u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n",
		           "prodCom.c", 759, ret);
	} else {
		memcpy(prmBuf + 4, leaf, 512u);
		outLen = 512u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComWriteImeiBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 buf[32];
	int ret;

	memset(buf, 0, sizeof(buf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 787);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodCom.c", 794, PRODCOM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	memcpy(buf, prmBuf, 32u);
	ret = pdLibIdStorageSetImeiBarcode(buf);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetImeiBarcode : 0x%08x\n",
		           "prodCom.c", 802, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComReadImeiBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 buf[32];
	SceUInt32 outLen = 0;
	int ret;

	memset(buf, 0, sizeof(buf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 826);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=0x%ld\n\n",
		           "prodCom.c", 832, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetImeiBarcode(buf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetImeiBarcode : 0x%08x\n",
		           "prodCom.c", 840, ret);
	} else {
		memcpy(prmBuf + 4, buf, 32u);
		outLen = 32u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComWritePartsNoBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 buf[16];
	int ret;

	memset(buf, 0, sizeof(buf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 868);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "prodCom.c", 875, PRODCOM_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	memcpy(buf, prmBuf, 16u);
	ret = pdLibIdStorageSetPartsNoBarcode(buf, 16u);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetPartsNoBarcode : 0x%08x\n",
		           "prodCom.c", 884, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComReadPartsNoBarcode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 buf[16];
	SceUInt8 len = 16;
	SceUInt32 outLen = 0;
	int ret;

	memset(buf, 0, sizeof(buf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 909);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=0x%ld\n\n",
		           "prodCom.c", 915, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetPartsNoBarcode(buf, &len);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetImeiBarcode : 0x%08x\n",
		           "prodCom.c", 923, ret);
	} else {
		if (len > 16u)
			len = 16u;
		memcpy(prmBuf + 4, buf, len);
		outLen = len;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComCtrlMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 953);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 959, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	switch (prmBuf[0]) {
	case 0:
		ret = pdLibComCtrlMode(2);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 969, ret);
		break;
	case 1:
		ret = pdLibComCtrlMode(4);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 977, ret);
		break;
	case 2:
		ret = pdLibComCtrlMode(1);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 985, ret);
		break;
	case 3:
		ret = pdLibComCtrlMode(5);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComCtrlMode(), ret=0x%08x\n", "prodCom.c", 993, ret);
		break;
	default:
		pdDbgPrint("%s:%d: error: Mode Param Error, mode=%d\n", "prodCom.c", 998, prmBuf[0]);
		ret = PRODCOM_ERR_INVALID_ARG;
		break;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComWriteImeiFromModem(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *idLeaf = SCE_NULL;
	SceUInt8 *modSku = SCE_NULL;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1026);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1032, (long)*prmLen);
		ret = PRODCOM_ERR_INVALID_ARG;
		goto done;
	}

	idLeaf = (SceUInt8 *)malloc(512u);
	if (idLeaf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "prodCom.c", 1040);
		ret = PRODCOM_ERR_NO_MEMORY;
		goto done;
	}
	modSku = (SceUInt8 *)malloc(512u);
	if (modSku == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "prodCom.c", 1047);
		free(idLeaf);
		ret = PRODCOM_ERR_NO_MEMORY;
		goto done;
	}

	memset(modSku, 0, 512u);
	ret = pdLibComGetSku(modSku);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetSku(), ret=0x%08x\n", "prodCom.c", 1056, ret);
	} else {
		memset(idLeaf, 0, 512u);
		ret = pdLibIdStorageGetAreaData(0x0113u, idLeaf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
			           "prodCom.c", 1064, ret);
		} else {
			memcpy(idLeaf, modSku, 32u);
			ret = pdLibIdStorageSetAreaData(0x0113u, idLeaf);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData(), ret=0x%08x\n",
				           "prodCom.c", 1072, ret);
		}
	}
	free(idLeaf);
	free(modSku);

done:
	*prmLen = 0;
	pdDbgPrint("%s:%d: debug: pdLibJigCmdComCheckSku(), ret=0x%08x\n", "prodCom.c", 1087, ret);
	return ret;
}

int pdLibJigCmdComReadAndStoreImsi(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt8 imsi[16];
	SceUInt32 outLen = 0;
	int ret;

	memset(imsi, 0, sizeof(imsi));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1109);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1115, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGetImsi(imsi, 16);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetImsi(), ret=0x%08x\n", "prodCom.c", 1124, ret);
	} else {
		ret = pdLibIdStorageGetAreaData(0x0102u, leaf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
			           "prodCom.c", 1130, ret);
		} else {
			memcpy(&leaf[312], imsi, 16u);
			ret = pdLibIdStorageSetAreaData(0x0102u, leaf);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData(), ret=0x%08x\n",
				           "prodCom.c", 1138, ret);
			} else {
				memcpy(prmBuf + 4, imsi, 16u);
				outLen = 16u;
			}
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComReadImsiIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1170);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1176, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x0102u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
		           "prodCom.c", 1184, ret);
	} else {
		memcpy(prmBuf + 4, &leaf[312], 16u);
		outLen = 16u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComReadAndStoreIccId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt8 iccid[20];
	SceUInt32 outLen = 0;
	int ret;

	memset(iccid, 0, sizeof(iccid));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1217);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1223, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGetIccId(iccid, 20);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetIccId(), ret=0x%08x\n", "prodCom.c", 1232, ret);
	} else {
		ret = pdLibIdStorageGetAreaData(0x0102u, leaf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
			           "prodCom.c", 1238, ret);
		} else {
			memcpy(&leaf[328], iccid, 20u);
			ret = pdLibIdStorageSetAreaData(0x0102u, leaf);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData(), ret=0x%08x\n",
				           "prodCom.c", 1247, ret);
			} else {
				memcpy(prmBuf + 4, iccid, 20u);
				outLen = 20u;
			}
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComReadIccIdIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1279);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1285, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x0102u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData(), ret=0x%08x\n",
		           "prodCom.c", 1293, ret);
	} else {
		memcpy(prmBuf + 4, &leaf[328], 20u);
		outLen = 20u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGetState(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 comState[12];
	SceUInt32 gpsState = 0;
	SceUInt32 outLen = 0;
	int ret = 0;

	memset(comState, 0, sizeof(comState));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1325);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1331, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	pdLibComGetState(comState);
	pdLibComGpsGetState(&gpsState);
	prmBuf[4] = comState[4];
	prmBuf[5] = (SceUInt8)(gpsState & 0xFFu);
	prmBuf[6] = comState[8];
	outLen = 3;
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComReadImeiModem(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 sku[512];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1416);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1422, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	memset(sku, 0, sizeof(sku));
	ret = pdLibComGetSku(sku);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetSku(), ret=0x%08x\n", "prodCom.c", 1431, ret);
	} else {
		memcpy(prmBuf + 4, sku, 32u);
		outLen = 32u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGetHomeNetwork(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 netInfo[72];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1461);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1467, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	memset(netInfo, 0, sizeof(netInfo));
	ret = pdLibComGetHomeNetwork(netInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetHomeNetwork(), ret=0x%08x\n",
		           "prodCom.c", 1476, ret);
	} else {
		memcpy(prmBuf + 4, netInfo, 68u);
		outLen = 68u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGetVoiceNumber(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 numBuf[36];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1510);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1516, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	memset(numBuf, 0, sizeof(numBuf));
	ret = pdLibComGetVoiceNumber(numBuf, 36);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetVoiceNumber(), ret=0x%08x\n",
		           "prodCom.c", 1525, ret);
	} else {
		memcpy(prmBuf + 4, numBuf, 36u);
		outLen = 36u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGpsStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1553);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1559, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGpsStart(0, 1);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComGpsStart(), ret=0x%08x\n", "prodCom.c", 1567, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComGpsStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1591);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1597, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGpsStop();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComGpsStop(), ret=0x%08x\n", "prodCom.c", 1605, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComGpsGetSnr(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 satData[65];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1631);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1637, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGpsGetSatData(satData);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGpsGetSatData(), ret=0x%08x\n",
		           "prodCom.c", 1645, ret);
	} else {
		prmBuf[4] = (SceUInt8)(satData[2] & 0xFFu);
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComReadGpio(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 gpio = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1673);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1679, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = ScePdPower_0625F8F0(&gpio);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdPowerPortReadComGpio(), ret=0x%08x\n",
		           "prodCom.c", 1689, ret);
	} else {
		prmBuf[4] = (SceUInt8)(gpio == 0u);
		outLen = 1;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComWriteNv(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 nvBuf[128];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1717);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 132u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1723, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	{
		SceUInt32 nvId = (SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
		                 ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24);
		pdDbgPrint("%s:%d: debug: WriteNv, nvid = %d\n", "prodCom.c", 1733, (int)nvId);
		memcpy(nvBuf, prmBuf + 4, 128u);
		ret = pdLibComWriteNv(nvId, nvBuf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibComWriteNv(), ret=0x%08x\n",
			           "prodCom.c", 1739, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComReadNv(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 nvBuf[128];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1766);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1772, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	{
		SceUInt32 nvId = (SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
		                 ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24);
		pdDbgPrint("%s:%d: debug: ReadNv, nvid = %d\n", "prodCom.c", 1782, (int)nvId);
		memset(nvBuf, 0, sizeof(nvBuf));
		ret = pdLibComReadNv(nvId, nvBuf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibComReadNv(), ret=0x%08x\n",
			           "prodCom.c", 1788, ret);
		} else {
			memcpy(prmBuf + 4, nvBuf, 128u);
			outLen = 128u;
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComReadSkuFields(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 sku[128];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1818);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1824, (long)*prmLen);
		*prmLen = 0;
		pdDbgPrint("%s:%d: debug: pdLibJigCmdComCheckSku(), ret=0x%08x\n",
		           "prodCom.c", 1850, PRODCOM_ERR_INVALID_ARG);
		return PRODCOM_ERR_INVALID_ARG;
	}

	memset(sku, 0, sizeof(sku));
	ret = pdLibComGetSku(sku);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetSku(), ret=0x%08x\n", "prodCom.c", 1833, ret);
	} else {
		SceUInt32 fields[8];
		fields[0] = sku[34]; /* OperatorType */
		fields[1] = sku[35]; /* SimLocked */
		fields[2] = sku[48]; /* ChipsetType */
		fields[3] = sku[49]; /* McpType */
		fields[4] = sku[50]; /* BandType */
		fields[5] = sku[51]; /* BootSlotNumber */
		fields[6] = sku[52]; /* PaType */
		fields[7] = sku[55]; /* SoftwareVersion */
		memcpy(prmBuf + 4, fields, sizeof(fields));
		outLen = 32u;
	}
	*prmLen = outLen;
	pdDbgPrint("%s:%d: debug: pdLibJigCmdComCheckSku(), ret=0x%08x\n", "prodCom.c", 1850, ret);
	return ret;
}

int pdLibJigCmdComCheckFtmMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1868);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1874, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComCtrlMode(10);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibComCtrlMode() LIBCOM_MODE_FTM_CHECK, ret=0x%08x\n",
		           "prodCom.c", 1882, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdComGpsGetSatSummary(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 satData[260];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1909);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1915, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGpsGetSatData(satData);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGpsGetSatData(), ret=0x%08x\n",
		           "prodCom.c", 1923, ret);
	} else {
		prmBuf[4] = satData[0];
		prmBuf[5] = satData[4];
		prmBuf[6] = satData[8];
		outLen = 3;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGpsGetAllSats(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 satData[260];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 1953);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 1959, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGpsGetSatData(satData);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGpsGetSatData(), ret=0x%08x\n",
		           "prodCom.c", 1967, ret);
	} else {
		SceUInt32 count = satData[0];
		SceUInt32 i;
		memset(prmBuf + 4, 0, 65u);
		prmBuf[4] = (SceUInt8)count;
		if (count > 32u)
			count = 32u;
		for (i = 0; i < count; ++i) {
			prmBuf[5 + 2 * i] = satData[4 + 8 * i];
			prmBuf[6 + 2 * i] = satData[8 + 8 * i];
		}
		outLen = 65u;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdComGetDbgInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 ernieDbg[24];
	SceUInt8 bbmcDbg[20];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodCom.c", 2068);
		return PRODCOM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodCom.c", 2074, (long)*prmLen);
		*prmLen = 0;
		return PRODCOM_ERR_INVALID_ARG;
	}

	ret = pdLibComGetErnieDbgInfo(ernieDbg);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibComGetErnieDbgInfo(), ret=0x%08x\n",
		           "prodCom.c", 2082, ret);
	} else {
		ret = pdLibComGetBbmcDbgInfo(bbmcDbg);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibComGetBbmcDbgInfo(), ret=0x%08x\n",
			           "prodCom.c", 2089, ret);
		} else {
			memcpy(prmBuf + 4,  ernieDbg, 24u);
			memcpy(prmBuf + 28, bbmcDbg,  20u);
			outLen = 44u;
		}
	}
	*prmLen = outLen;
	return ret;
}
