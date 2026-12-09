/*
 * NGP/kermit/src/lib/libpd/id.c
 *
 * IDPS certificate read/write, ConsoleId/VisibleId/OpenPsId/PSCode queries,
 * RTC secure/unity tick commands, safe/update mode checks, and full 19-leaf
 * IDStorage shipment verification for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define ID_ERR_INVALID_ARG      ((int)0x80EE7001)
#define ID_ERR_IDPS_CHECK       ((int)0x80EE7003)
#define ID_ERR_IDPS_VERIFY      ((int)0x80EE7004)
#define ID_ERR_PSCODE_FAIL      ((int)0x80EE7007)
#define ID_ERR_PSCODE_INVALID   ((int)0x80EE700A)
#define ID_ERR_RTC_COMP         ((int)0x80EE7062)
#define ID_ERR_NOMEM            ((int)0x8001000C)

typedef struct ShipmentCheckSpec {
	SceUInt16 leafId;
	SceUInt8  checkInitial;
	SceUInt8  pad;
	SceUInt32 offset;
	SceUInt32 size;
	SceInt32  errCode;
} ShipmentCheckSpec;

static const ShipmentCheckSpec s_shipmentTable[19] = {
	{ 0x0100, 0, 0,   0, 512, (SceInt32)0x00000000 },
	{ 0x0102, 0, 0,   0, 512, (SceInt32)0x00000000 },
	{ 0x0103, 0, 0,   0, 512, (SceInt32)0x00000000 },
	{ 0x0104, 0, 0,   0, 512, (SceInt32)0x00000000 },
	{ 0x0110, 1, 0,   0,   3, (SceInt32)0x80EE70A0 },
	{ 0x0111, 1, 0,   0,   6, (SceInt32)0x80EE70A1 },
	{ 0x0112, 1, 0,   0,  64, (SceInt32)0x80EE70A2 },
	{ 0x0113, 0, 0,   0,  56, (SceInt32)0x80EE70A3 },
	{ 0x0113, 0, 0, 128,  20, (SceInt32)0x80EE70A3 },
	{ 0x0113, 0, 0, 192,  32, (SceInt32)0x80EE70A3 },
	{ 0x0114, 0, 0,   0,  64, (SceInt32)0x80EE70A4 },
	{ 0x0115, 1, 0,   0,  16, (SceInt32)0x80EE70A5 },
	{ 0x0116, 1, 0,   0,   4, (SceInt32)0x80EE70A6 },
	{ 0x0117, 1, 0,   0,   4, (SceInt32)0x80EE70A7 },
	{ 0x0118, 1, 0,   0,   1, (SceInt32)0x80EE70A8 },
	{ 0x0119, 0, 0,   0,   6, (SceInt32)0x80EE70A9 },
	{ 0x011A, 1, 0,   0,   1, (SceInt32)0x80EE70AA },
	{ 0x011B, 1, 0,   0,   1, (SceInt32)0x80EE70AB },
	{ 0x011C, 1, 0,   0,   1, (SceInt32)0x80EE70AC }
};

static int _writeIdpsCert(const SceUInt8 *certData)
{
	void *wrBuf, *rdBuf;
	int i, ret;

	if (certData == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "id.c", 1151);
		return ID_ERR_INVALID_ARG;
	}
	wrBuf = malloc(0x200u);
	if (wrBuf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "id.c", 1159);
		return ID_ERR_NOMEM;
	}
	rdBuf = malloc(0x200u);
	if (rdBuf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "id.c", 1165);
		free(wrBuf);
		return ID_ERR_NOMEM;
	}

	memset(wrBuf, 0, 0x200u);
	memset(rdBuf, 0, 0x200u);

	ret = sceIdpsCheck(certData);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceIdpsCheck : 0x%08x\n", "id.c", 1176, ret);
		ret = ID_ERR_IDPS_CHECK;
	} else {
		for (i = 0; i < 128; ++i) {
			memcpy(wrBuf, certData + i * 512, 0x200u);
			ret = pdLibIdStorageSetAreaData((SceUInt16)i, wrBuf);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData : 0x%08x\n", "id.c", 1192, ret);
				break;
			}
			ret = pdLibIdStorageGetAreaData((SceUInt16)i, rdBuf);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "id.c", 1199, ret);
				break;
			}
			if (memcmp(wrBuf, rdBuf, 0x200u) != 0) {
				ret = ID_ERR_IDPS_VERIFY;
				break;
			}
		}
	}

	free(wrBuf);
	free(rdBuf);
	return ret;
}

int pdLibJigCmdWriteIdpsCert(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "id.c", 129);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen == 0x10000u) {
		ret = _writeIdpsCert(prmBuf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: _writeIdpsCert(), ret=0x%08x\n", "id.c", 144, ret);
	} else {
		ret = ID_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: Parameter Error : *prmLen=%ld ret=0x%08x\n",
		           "id.c", 137, (long)*prmLen, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdReadIdpsCert(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 outLen = 0;
	int i, ret = 0;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "id.c", 173);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "id.c", 180, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	for (i = 0; i < 128; ++i) {
		memset(leaf, 0, sizeof(leaf));
		ret = pdLibIdStorageGetAreaData((SceUInt16)i, leaf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData[%d] : 0x%08x\n", "id.c", 191, i, ret);
			*prmLen = 0;
			return ret;
		}
		memcpy(prmBuf + 4 + i * 512, leaf, 0x200u);
	}
	outLen = 0x10000u;
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdWriteIdpsCertAndWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "id.c", 229);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen == 0x10000u) {
		ret = _writeIdpsCert(prmBuf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _writeIdpsCert(), ret=0x%08x\n", "id.c", 244, ret);
		} else {
			ret = pdLibJigCmdWriteWlanRegion(prmBuf, prmLen);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: jigCmdWriteWlanRegion(), ret=0x%08x\n", "id.c", 251, ret);
		}
	} else {
		ret = ID_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: Parameter Error : *prmLen=%ld ret=0x%08x\n",
		           "id.c", 237, (long)*prmLen, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetVisibleId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 visId[32];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "id.c", 278);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "id.c", 285, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = vshSblAimgrGetVisibleIdWrapper(visId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSblAimgrGetVisibleId : 0x%08x\n", "id.c", 293, ret);
	} else {
		memcpy(prmBuf + 4, visId, 32);
		outLen = 32;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdGetConsoleId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 cid[16];
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 326, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld ret=0x%08x\n",
		           "id.c", 333, (long)*prmLen, ID_ERR_INVALID_ARG);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = vshSblAimgrGetConsoleIdWrapper(cid);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSblAimgrGetConsoleId : 0x%08x\n", "id.c", 340, ret);
	} else {
		memcpy(prmBuf + 4, cid, 16);
		outLen = 16;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdGetOpenPsId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceKernelOpenPsId psid;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 375, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 382, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = sceKernelGetOpenPsId(&psid);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetOpenPsId : 0x%08x\n", "id.c", 389, ret);
	} else {
		memcpy(prmBuf + 4, psid.id, 16);
		outLen = 16;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdSetCurrentTick(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceDateTime dt;
	SceRtcTick tick;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 421, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 12u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 428, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	memset(&dt, 0, sizeof(dt));
	dt.year   = (SceUInt16)((SceUInt16)prmBuf[0]  | ((SceUInt16)prmBuf[1]  << 8));
	dt.month  = (SceUInt16)((SceUInt16)prmBuf[2]  | ((SceUInt16)prmBuf[3]  << 8));
	dt.day    = (SceUInt16)((SceUInt16)prmBuf[4]  | ((SceUInt16)prmBuf[5]  << 8));
	dt.hour   = (SceUInt16)((SceUInt16)prmBuf[6]  | ((SceUInt16)prmBuf[7]  << 8));
	dt.minute = (SceUInt16)((SceUInt16)prmBuf[8]  | ((SceUInt16)prmBuf[9]  << 8));
	dt.second = (SceUInt16)((SceUInt16)prmBuf[10] | ((SceUInt16)prmBuf[11] << 8));
	tick.tick = 0;

	ret = sceRtcGetTick(&dt, &tick);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceRtcConvertDateTimeToTick : 0x%08x\n", "id.c", 446, ret);
	} else {
		ret = vshRtcSetCurrentTickWrapper(&tick);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: vshRtcGetCurrentSecureTick : 0x%08x\n", "id.c", 453, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetCurrentTick(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceRtcTick tick;
	SceDateTime dt;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 479, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 486, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = sceRtcGetCurrentTick(&tick);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceRtcGetCurrentTick : 0x%08x\n", "id.c", 493, ret);
	} else {
		ret = sceRtcSetTick(&dt, &tick);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceRtcConvertTickToDateTime : 0x%08x\n", "id.c", 499, ret);
		} else {
			prmBuf[4]  = (SceUInt8)(dt.year & 0xFFu);
			prmBuf[5]  = (SceUInt8)(dt.year >> 8);
			prmBuf[6]  = (SceUInt8)(dt.month & 0xFFu);
			prmBuf[7]  = (SceUInt8)(dt.month >> 8);
			prmBuf[8]  = (SceUInt8)(dt.day & 0xFFu);
			prmBuf[9]  = (SceUInt8)(dt.day >> 8);
			prmBuf[10] = (SceUInt8)(dt.hour & 0xFFu);
			prmBuf[11] = (SceUInt8)(dt.hour >> 8);
			prmBuf[12] = (SceUInt8)(dt.minute & 0xFFu);
			prmBuf[13] = (SceUInt8)(dt.minute >> 8);
			prmBuf[14] = (SceUInt8)(dt.second & 0xFFu);
			prmBuf[15] = (SceUInt8)(dt.second >> 8);
			outLen = 12;
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdIsSafeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 nvsFlag = 0xFFu;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument (NULL)\n", "id.c", 539);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 546, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = vshSblSsGetNvsDataWrapper(4, &nvsFlag, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSblSsSetNvsData(), ret=0x%08x\n", "id.c", 552, ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = nvsFlag;
	*prmLen = 1;
	return ret;
}

int pdLibJigCmdIsUpdateMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 mode = 0xFFu;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument (NULL)\n", "id.c", 578);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 585, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = sceSblUsGetUpdateModeWrapper(&mode);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceSblUsGetUpdateMode(), ret=0x%08x\n", "id.c", 591, ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = mode;
	*prmLen = 1;
	return ret;
}

int pdLibJigCmdGetPscode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 pscode[8];
	SceUInt32 outLen = 0;
	int ret;

	memset(pscode, 0, sizeof(pscode));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 620, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 627, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	ret = vshSblAimgrGetPscode2Wrapper(pscode);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelGetOpenPsId : 0x%08x\n", "id.c", 634, ret);
	} else {
		prmBuf[4] = pscode[2];
		prmBuf[5] = pscode[3];
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdIdStorageShipmentCheck(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 pscode[8];
	SceUInt16 regionCode, subCode;
	SceUInt32 hwType, isVte, isFat, isSlim;
	int i, ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "id.c", 658, "pdLibJigCmdIdStorageShipmentCheck");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 663, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 670, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	hwType = (SceUInt32)pdLibCommonGetHwType();
	isVte  = hwType & 0x30000u;
	isFat  = hwType & 0x06u;
	isSlim = hwType & 0x18u;

	ret = pdLibNetWlanInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibWlanInit() : 0x%08x\n", "id.c", 750, ret);
		goto err_log;
	}

	memset(pscode, 0, sizeof(pscode));
	ret = vshSblAimgrGetPscode2Wrapper(pscode);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshSblAimgrGetPscode2() : 0x%08x\n", "id.c", 757, ret);
		ret = ID_ERR_PSCODE_FAIL;
		goto err_log;
	}
	regionCode = (SceUInt16)((SceUInt16)pscode[2] | ((SceUInt16)pscode[3] << 8));
	subCode    = (SceUInt16)((SceUInt16)pscode[6] | ((SceUInt16)pscode[7] << 8));
	if (subCode == 36u) {
		ret = ID_ERR_PSCODE_INVALID;
		pdDbgPrint("%s:%d: error: ret = 0x%08x\n", "id.c", 765, ret);
		goto err_log;
	}

	for (i = 0; i < 19; ++i) {
		const ShipmentCheckSpec *sp = &s_shipmentTable[i];
		if (sp->checkInitial == 1u) {
			int initRes = pdLibIdStorageIsInitial(sp->leafId, sp->offset, sp->size);
			if (initRes <= 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageIsInitial(0x%04x) : 0x%08x\n",
				           "id.c", 774, (unsigned int)sp->leafId, initRes);
				ret = sp->errCode;
				goto done_check;
			}
		}

		switch (sp->leafId) {
		case 0x0110: {
			SceUInt8 expected[4] = {0, 0, 0, 0}, stored[4] = {0, 0, 0, 0};
			ret = pdLibCommonGetLeafPermission(regionCode, expected);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibCommonGetWlanRegion() : 0x%08x\n", "id.c", 786, ret);
				goto err_log;
			}
			ret = pdLibIdStorageGetWlanRegion(stored);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageGetWlanRegion() : 0x%08x\n", "id.c", 792, ret);
				goto err_log;
			}
			if (memcmp(expected, stored, 4) != 0) {
				ret = sp->errCode;
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x\n", "id.c", 797, (unsigned int)sp->leafId);
				goto done_check;
			}
			break;
		}
		case 0x0111: {
			char macStr[20];
			SceUInt8 parsed[6], stored[6];
			int k, pIdx = 0;
			memset(macStr, 0, sizeof(macStr));
			memset(parsed, 0, sizeof(parsed));
			memset(stored, 0, sizeof(stored));
			pdDbgPrint("%s:%d: debug: size : %d\n", "id.c", 804, 18);
			ret = pdLibNetWlanGetMacAddress(macStr, 18);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibNetWlanGetMacAddress() : 0x%08x\n", "id.c", 807, ret);
				goto err_log;
			}
			for (k = 0; k < 18 && pIdx < 6; ++k) {
				if (macStr[k] != ':') {
					int hi = pdInternalHexCharToVal(macStr[k]);
					int lo = pdInternalHexCharToVal(macStr[++k]);
					parsed[pIdx++] = (SceUInt8)((hi << 4) | lo);
				}
			}
			ret = pdLibIdStorageReadMacAddress(stored);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageReadMacAddress() : 0x%08x\n", "id.c", 822, ret);
				goto err_log;
			}
			if (memcmp(parsed, stored, 6) != 0) {
				ret = sp->errCode;
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x\n", "id.c", 828, (unsigned int)sp->leafId);
				goto done_check;
			}
			break;
		}
		case 0x0112:
		case 0x0115:
		case 0x0116:
		case 0x0117:
			break;
		case 0x0113: {
			SceUInt8 comNum = 0;
			ret = pdLibIdStorageGetComNum(&comNum);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageGetComNum() : 0x%08x\n", "id.c", 836, ret);
				goto err_log;
			}
			if (comNum == 1u) {
				ret = pdLibIdStorageIsInitial(sp->leafId, sp->offset, sp->size);
				if (ret == 0) {
					ret = sp->errCode;
					pdDbgPrint("%s:%d: error: LeafId : 0x%04x\n", "id.c", 843, (unsigned int)sp->leafId);
					goto done_check;
				}
			}
			break;
		}
		case 0x0114:
			if (isVte == 0u) {
				ret = pdLibIdStorageIsInitial(0x0114u, sp->offset, sp->size);
				if (ret == 0) {
					ret = sp->errCode;
					pdDbgPrint("%s:%d: error: LeafId : 0x%04x\n", "id.c", 854, (unsigned int)sp->leafId);
					goto done_check;
				}
			}
			break;
		case 0x0118: {
			SceUInt8 audioVal = 0;
			SceUInt8 expected = (isVte != 0u) ? 0u :
				(((regionCode & 0xFFFDu) == 0x105u || regionCode == 265u) ? 1u : 0u);
			ret = pdLibIdStorageGetAudioParam(&audioVal, 1);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageGetAudioParam() : 0x%08x\n", "id.c", 877, ret);
				goto err_log;
			}
			if (audioVal != expected) {
				ret = sp->errCode;
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x, read : 0x%02x\n",
				           "id.c", 883, (unsigned int)sp->leafId, (unsigned int)audioVal);
				goto done_check;
			}
			break;
		}
		case 0x0119:
			if (isVte != 0u) {
				char macStr[20];
				SceUInt8 parsed[6], stored[6];
				int k, pIdx = 0;
				memset(macStr, 0, sizeof(macStr));
				memset(parsed, 0, sizeof(parsed));
				memset(stored, 0, sizeof(stored));
				ret = pdLibNetEtherGetMacAddress(macStr, 18);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: pdLibNetEtherGetMacAddress() : 0x%08x\n", "id.c", 897, ret);
					goto err_log;
				}
				for (k = 0; k < 18 && pIdx < 6; ++k) {
					if (macStr[k] != ':') {
						int hi = pdInternalHexCharToVal(macStr[k]);
						int lo = pdInternalHexCharToVal(macStr[++k]);
						parsed[pIdx++] = (SceUInt8)((hi << 4) | lo);
					}
				}
				ret = pdLibIdStorageReadEtherMacAddress(stored);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: pdLibIdStorageReadEtherMacAddress() : 0x%08x\n", "id.c", 913, ret);
					goto err_log;
				}
				if (memcmp(parsed, stored, 6) != 0) {
					ret = sp->errCode;
					pdDbgPrint("%s:%d: error: LeafId : 0x%04x\n", "id.c", 920, (unsigned int)sp->leafId);
					goto done_check;
				}
			}
			break;
		case 0x011A: {
			SceUInt8 webVal = 0;
			SceUInt8 expected = (isFat != 0u) ? 1u : ((isSlim != 0u) ? 2u : ((isVte != 0u) ? 17u : 0u));
			ret = pdLibIdStorageGetWebBrowserParam(&webVal, 1);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageGetWebBrowserParam() : 0x%08x\n", "id.c", 928, ret);
				goto err_log;
			}
			if (webVal != expected) {
				ret = sp->errCode;
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x, read : 0x%02x\n",
				           "id.c", 948, (unsigned int)sp->leafId, (unsigned int)webVal);
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x, cmpData : 0x%02x\n",
				           "id.c", 949, (unsigned int)sp->leafId, (unsigned int)expected);
				goto done_check;
			}
			break;
		}
		case 0x011B: {
			SceUInt8 shutterVal = 0;
			SceUInt8 expected = (isSlim != 0u) ? 1u : 0u;
			ret = pdLibIdStorageGetShutterParam(&shutterVal, 1);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageGetShutterParam() : 0x%08x\n", "id.c", 957, ret);
				goto err_log;
			}
			if (shutterVal != expected) {
				ret = sp->errCode;
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x, read : 0x%02x\n",
				           "id.c", 970, (unsigned int)sp->leafId, (unsigned int)shutterVal);
				goto done_check;
			}
			break;
		}
		case 0x011C: {
			SceUInt8 ledVal = 0;
			SceUInt8 expected = (isSlim != 0u) ? 1u : 0u;
			ret = pdLibIdStorageGetLedInfoParam(&ledVal, 1);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageSetLedInfoParam() : 0x%08x\n", "id.c", 977, ret);
				goto err_log;
			}
			if (ledVal != expected) {
				ret = sp->errCode;
				pdDbgPrint("%s:%d: error: LeafId : 0x%04x, read : 0x%02x\n",
				           "id.c", 991, (unsigned int)sp->leafId, (unsigned int)ledVal);
				goto done_check;
			}
			break;
		}
		default:
			ret = ID_ERR_INVALID_ARG;
			break;
		}
	}

done_check:
	if (ret >= 0) {
		*prmLen = 0;
		return ret;
	}
err_log:
	pdDbgPrint("%s:%d: error: pdLibJigCmdIdStorageCheck() : 0x%08x\n", "id.c", 677, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdSetCurrentTickUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceDateTime dt;
	SceRtcTick reqTick, curTick;
	SceUInt32 outLen = 0;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "id.c", 1041, "pdLibJigCmdSetCurrentTickUnity");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "id.c", 1046, ID_ERR_INVALID_ARG);
		return ID_ERR_INVALID_ARG;
	}
	if (*prmLen != 12u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "id.c", 1053, ID_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return ID_ERR_INVALID_ARG;
	}

	memset(&dt, 0, sizeof(dt));
	dt.year   = (SceUInt16)((SceUInt16)prmBuf[0]  | ((SceUInt16)prmBuf[1]  << 8));
	dt.month  = (SceUInt16)((SceUInt16)prmBuf[2]  | ((SceUInt16)prmBuf[3]  << 8));
	dt.day    = (SceUInt16)((SceUInt16)prmBuf[4]  | ((SceUInt16)prmBuf[5]  << 8));
	dt.hour   = (SceUInt16)((SceUInt16)prmBuf[6]  | ((SceUInt16)prmBuf[7]  << 8));
	dt.minute = (SceUInt16)((SceUInt16)prmBuf[8]  | ((SceUInt16)prmBuf[9]  << 8));
	dt.second = (SceUInt16)((SceUInt16)prmBuf[10] | ((SceUInt16)prmBuf[11] << 8));
	reqTick.tick = 0;
	curTick.tick = 0;

	ret = sceRtcCheckValid(&dt);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceRtcCheckValid() : 0x%08x\n", "id.c", 1073, ret);
		goto done;
	}
	ret = sceRtcGetTick(&dt, &reqTick);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceRtcConvertDateTimeToTick() : 0x%08x\n", "id.c", 1080, ret);
		goto done;
	}
	ret = vshRtcSetCurrentTickWrapper(&reqTick);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshRtcSetCurrentTick() : 0x%08x\n", "id.c", 1087, ret);
		goto done;
	}
	ret = sceRtcGetCurrentTick(&curTick);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceRtcGetCurrentTick() : 0x%08x\n", "id.c", 1094, ret);
		goto done;
	}

	{
		SceUInt32 res = sceRtcGetTickResolution();
		SceInt64 diff = (SceInt64)(curTick.tick - reqTick.tick);
		SceUInt64 absDiff = (diff < 0) ? (SceUInt64)(-diff) : (SceUInt64)diff;

		pdDbgPrint("%s:%d: debug: comp time : %lld: %u\n", "id.c", 1101, (long long)absDiff, (unsigned int)res);
		if (absDiff > (SceUInt64)res) {
			ret = ID_ERR_RTC_COMP;
			pdDbgPrint("%s:%d: error: comp error : %lld: %u\n", "id.c", 1103, (long long)absDiff, (unsigned int)res);
			goto done;
		}
	}

	memset(&dt, 0, sizeof(dt));
	ret = sceRtcSetTick(&dt, &curTick);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceRtcConvertTickToDateTime() : 0x%08x\n", "id.c", 1111, ret);
		goto done;
	}

	prmBuf[4]  = (SceUInt8)(dt.year & 0xFFu);
	prmBuf[5]  = (SceUInt8)(dt.year >> 8);
	prmBuf[6]  = (SceUInt8)(dt.month & 0xFFu);
	prmBuf[7]  = (SceUInt8)(dt.month >> 8);
	prmBuf[8]  = (SceUInt8)(dt.day & 0xFFu);
	prmBuf[9]  = (SceUInt8)(dt.day >> 8);
	prmBuf[10] = (SceUInt8)(dt.hour & 0xFFu);
	prmBuf[11] = (SceUInt8)(dt.hour >> 8);
	prmBuf[12] = (SceUInt8)(dt.minute & 0xFFu);
	prmBuf[13] = (SceUInt8)(dt.minute >> 8);
	prmBuf[14] = (SceUInt8)(dt.second & 0xFFu);
	prmBuf[15] = (SceUInt8)(dt.second >> 8);
	outLen = 12;

done:
	*prmLen = outLen;
	return ret;
}
