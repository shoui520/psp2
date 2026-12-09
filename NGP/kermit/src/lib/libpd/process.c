/*
 * NGP/kermit/src/lib/libpd/process.c
 *
 * Manufacturing process Jig commands (0x20xx, 0x21xx, 0x22xx, 0x23xx,
 * 0x2Fxx, 0xF0xx, 0x1018..0x101A): process ID tracking, version/lot/IDStorage
 * R/W & verify-unity commands, shipment formatting, product/SD mode disable,
 * Syscon configstorage/log, and Utoken R/W.
 */

#include "libpd.h"

#define PROC_ERR_INVALID_ARG         ((int)0x80EE7001)
#define PROC_ERR_UNSUPPORTED         ((int)0x80EE7002)
#define PROC_ERR_PSCODE_FAIL         ((int)0x80EE7007)
#define PROC_ERR_PSCODE_INVALID      ((int)0x80EE700A)
#define PROC_ERR_COMPARE             ((int)0x80EE7060)
#define PROC_ERR_NO_MEMORY           ((int)0x8001000C)
#define PROC_ERR_LEAF_EXISTS         ((int)0x80EE7C04)
#define PROC_ERR_UTOKEN_EMPTY        ((int)0x80010002)

typedef struct SpkgVersionInfo {
	SceUInt32 field0;
	SceUInt32 version;
	SceUInt8  status[4];
	SceUInt32 fieldC;
} SpkgVersionInfo;

typedef struct TouchDeviceInfoAll {
	SceUInt16 frontVendorId;
	SceUInt16 frontFwVersion;
	SceUInt16 frontConfigVer;
	SceUInt16 frontReserved;
	SceUInt16 pad8;
	SceUInt16 backVendorId;
	SceUInt16 backFwVersion;
	SceUInt16 backConfigVer;
	SceUInt16 backReserved;
} TouchDeviceInfoAll;

static const SceUInt16 s_initLeafIds[] = {
	0x0102, 0x0103, 0x0104, 0x0100,
	0x0110, 0x0111, 0x0112, 0x0113,
	0x0114, 0x0115, 0x0116, 0x0117,
	0x0118, 0x0119, 0x011A, 0x011B,
	0x011C
};

static SceUInt16 read_le16(const SceUInt8 *p)
{
	return (SceUInt16)((SceUInt16)p[0] | ((SceUInt16)p[1] << 8));
}

static SceUInt32 read_le32(const SceUInt8 *p)
{
	return (SceUInt32)p[0] |
	       ((SceUInt32)p[1] << 8) |
	       ((SceUInt32)p[2] << 16) |
	       ((SceUInt32)p[3] << 24);
}

static void write_le16(SceUInt8 *p, SceUInt16 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
}

static void write_le32(SceUInt8 *p, SceUInt32 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
	p[2] = (SceUInt8)((v >> 16) & 0xFFu);
	p[3] = (SceUInt8)((v >> 24) & 0xFFu);
}

static int write_wlan_region_from_pscode(void)
{
	SceUInt16 pscode[4];
	SceUInt8 leaf[512];
	SceUInt8 reg1, reg2;
	int ret;

	memset(pscode, 0, sizeof(pscode));
	if (vshSblAimgrGetPscode2Wrapper((SceUInt8 *)pscode) < 0) {
		PD_LOG_ERR("process.c", 734, "nResult=0x%08x\n", PROC_ERR_PSCODE_FAIL);
		return PROC_ERR_PSCODE_FAIL;
	}
	if (pscode[3] == 0x24u) {
		PD_LOG_ERR("process.c", 741, "nResult=0x%08x\n", PROC_ERR_PSCODE_INVALID);
		return PROC_ERR_PSCODE_INVALID;
	}

	PD_LOG_DBG("process.c", 745, "pscode.product_code = 0x%08x\n", pscode[1]);
	switch (pscode[1]) {
	case 0x100: case 0x101: case 0x102: case 0x104:
	case 0x10B: case 0x10F: case 0x110: case 0x111:
		reg1 = 0x07u;
		reg2 = 0x00u;
		break;
	case 0x103: case 0x106: case 0x108: case 0x10A:
	case 0x10D: case 0x10E:
		reg1 = 0x1Fu;
		reg2 = 0x00u;
		break;
	case 0x105: case 0x107: case 0x109: case 0x10C:
		reg1 = 0x1Fu;
		reg2 = 0x01u;
		break;
	default:
		PD_LOG_ERR("process.c", 789, "nResult=0x%08x\n", PROC_ERR_PSCODE_FAIL);
		return PROC_ERR_PSCODE_FAIL;
	}

	ret = pdLibIdStorageGetAreaData(0x0110, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 796, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		return ret;
	}
	leaf[0] = 0xFFu;
	leaf[1] = reg1;
	leaf[2] = reg2;
	ret = pdLibIdStorageSetAreaData(0x0110, leaf);
	if (ret < 0)
		PD_LOG_ERR("process.c", 807, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	return ret;
}

/* 0x2000 */
int pdLibJigCmdWriteProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 164, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 171, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageWriteProcessId(prmBuf[0], prmBuf[1]);
	if (ret < 0)
		PD_LOG_ERR("process.c", 184, "pdLibIdStorageWriteProcessId : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2001 */
int pdLibJigCmdReadProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 pair[2];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 211, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("process.c", 218, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	PD_LOG_DBG("process.c", 223, "id : 0x%08x\n", (int)(SceInt8)prmBuf[0]);
	pair[0] = prmBuf[0];
	pair[1] = 0;
	ret = pdLibIdStorageReadProcessId(pair);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 229, "pdLibIdStorageReadProcessId : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = pair[1];
	*prmLen = 1u;
	return ret;
}

/* 0x2002 */
int pdLibJigCmdWriteAllProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 265, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 64u) {
		PD_LOG_ERR("process.c", 272, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 280, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
	} else {
		int i;
		for (i = 0; i < 32; ++i) {
			leaf[8 + i * 2]     = prmBuf[i * 2];
			leaf[8 + i * 2 + 1] = prmBuf[i * 2 + 1];
			PD_LOG_DBG("process.c", 291, "id\t: 0x%02x\n", leaf[8 + i * 2]);
			PD_LOG_DBG("process.c", 292, "state : 0x%02x\n", leaf[8 + i * 2 + 1]);
		}
		ret = pdLibIdStorageSetAreaData(0x0102, leaf);
		if (ret < 0)
			PD_LOG_ERR("process.c", 298, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x2003 */
int pdLibJigCmdReadAllProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 330, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 337, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 345, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, leaf + 8, 64);
	*prmLen = 64u;
	return ret;
}

/* 0x2004 */
int pdLibJigCmdReadSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 ver = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 400, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 407, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	jigCmdGetSoftVer(&ver);
	write_le32(prmBuf + 4, ver);
	*prmLen = 4u;
	return SCE_OK;
}

/* 0x2005 */
int pdLibJigCmdReadVshVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SpkgVersionInfo info;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 449, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 456, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	memset(&info, 0, sizeof(info));
	ret = sceSblUsGetSpkgInfoWrapper(1, &info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 475, "ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 479, "VSH version=0x%08x\n", info.version);
	write_le32(prmBuf + 4, info.version);
	*prmLen = 4u;
	return ret;
}

/* 0x2006 */
int pdLibJigCmdWriteColorVariation(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 cfg[6];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 511, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 518, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(cfg, 0, sizeof(cfg));
	cfg[0] = prmBuf[0];
	cfg[2] = prmBuf[1];
	cfg[3] = prmBuf[2];
	cfg[4] = prmBuf[3];
	ret = pdLibIdStorageSetColorVariation(cfg);
	if (ret < 0)
		PD_LOG_ERR("process.c", 532, "pdLibIdStorageSetColorVariation : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2007 */
int pdLibJigCmdReadColorVariation(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 cfg[6];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 559, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 566, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(cfg, 0, sizeof(cfg));
	ret = pdLibIdStorageGetColorVariation(cfg);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 574, "pdLibIdStorageSetColorVariation : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = cfg[0];
	prmBuf[5] = cfg[2];
	prmBuf[6] = cfg[3];
	prmBuf[7] = cfg[4];
	*prmLen = 4u;
	return ret;
}

/* 0x2008 */
int pdLibJigCmdWriteAudioParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 606, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("process.c", 613, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetAudioParam(prmBuf[0], 1);
	if (ret < 0)
		PD_LOG_ERR("process.c", 621, "pdLibIdStorageSetAudioParam : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2009 */
int pdLibJigCmdReadAudioParam(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 647, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 654, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAudioParam(prmBuf + 4, 1);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 662, "pdLibIdStorageGetAudioParam : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 665, "audioParam : 0x%02x\n", (int)(SceInt8)prmBuf[4]);
	*prmLen = 1u;
	return ret;
}

/* 0x200A */
int pdLibJigCmdWriteWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 691, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 698, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = write_wlan_region_from_pscode();
	if (ret < 0)
		PD_LOG_ERR("process.c", 706, "jigCmdWriteWlanRegion(), ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x200B */
int pdLibJigCmdReadWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 837, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 844, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0110, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 852, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 858, "WlanRegion[%d] : 0x%02x\n", 0, (int)(SceInt8)leaf[0]);
	PD_LOG_DBG("process.c", 858, "WlanRegion[%d] : 0x%02x\n", 1, (int)(SceInt8)leaf[1]);
	prmBuf[4] = leaf[0];
	prmBuf[5] = leaf[1];
	prmBuf[6] = leaf[2];
	*prmLen = 3u;
	return ret;
}

/* 0x200C */
int pdLibJigCmdInitProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 894, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 901, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 909, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
	} else {
		int i;
		for (i = 0; i < 32; ++i) {
			leaf[8 + i * 2]     = (SceUInt8)i;
			leaf[8 + i * 2 + 1] = 0xFFu;
		}
		ret = pdLibIdStorageSetAreaData(0x0102, leaf);
		if (ret < 0)
			PD_LOG_ERR("process.c", 928, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x200D */
int pdLibJigCmdWriteAnadevCalib(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 data[16];
	int ret;

	memset(data, 0, sizeof(data));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 956, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		PD_LOG_ERR("process.c", 962, "Parameter Size Error, size=0x%lx\n\n", (unsigned long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(data, prmBuf, 16);
	ret = pdLibIdStorageWriteAnadevCalibData(data, 16);
	if (ret < 0)
		PD_LOG_ERR("process.c", 974, "pdLibIdStorageWriteAnadevCalibData(), ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x200E */
int pdLibJigCmdReadAnadevCalib(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 data[16];
	int ret;

	memset(data, 0, sizeof(data));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1006, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1012, "Parameter Size Error, size=0x%lx\n\n", (unsigned long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageReadAnadevCalibData(data, 16);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1020, "pdLibIdStorageReadAnadevCalibData(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, data, 16);
	*prmLen = 16u;
	return ret;
}

/* 0x200F */
int pdLibJigCmdGetNvsManufactureFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 val = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1059, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1065, "Parameter Size Error, size=0x%lx\n\n", (unsigned long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdIdStorage_B5DE290E(0x484, &val, 0);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1073, "scePdIdStorageNvsReadData(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = val;
	*prmLen = 1u;
	return ret;
}

/* 0x2010 */
int pdLibJigCmdGetErnieVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 ver = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1110, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1116, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_72A6E756(&ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1124, "Get Ernie Version ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 1127, "Ernie Version=0x%08x\n", ver);
	write_le32(prmBuf + 4, ver);
	*prmLen = 4u;
	return ret;
}

/* 0x2011 */
int pdLibJigCmdGetEmmcVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 vid = 0;
	SceUInt8 ver[6];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1161, "invalid argument\n");
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1167, "invalid argument length(%ld) ret=0x%08x\n", (long)*prmLen, 0);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibMmcDevGetVendorID(0, &vid);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1175, "pdLibMmcDevGetVendorID ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(ver, 0, sizeof(ver));
	ret = pdLibMmcDevGetVersion(0, ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1184, "pdLibMmcDevGetVersion ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4]  = vid;
	prmBuf[5]  = ver[5];
	prmBuf[6]  = ver[4];
	prmBuf[7]  = ver[3];
	prmBuf[8]  = ver[2];
	prmBuf[9]  = ver[1];
	prmBuf[10] = ver[0];
	*prmLen = 7u;
	return ret;
}

/* 0x2012 */
int pdLibJigCmdGetElmoVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 ver = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1223, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1229, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_D35E7D68(&ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1236, "Get Elmo Version ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 1239, "Elmo Version=0x%04x\n", ver);
	write_le16(prmBuf + 4, (SceUInt16)(ver & 0xFFFFu));
	*prmLen = 2u;
	return ret;
}

/* 0x2013 */
int pdLibJigCmdGetCookieVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 ver = 0;
	int ret;

	PD_LOG_DBG("process.c", 1267, "%s() called\n", "pdLibJigCmdGetCookieVersion");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1271, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_8152065A(&ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1277, "Get Cookie Version ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 1280, "Cookie Version=0x%08x\n", ver);
	write_le16(prmBuf + 4, (SceUInt16)(ver & 0xFFFFu));
	*prmLen = 2u;
	return ret;
}

/* 0x2014 */
int pdLibJigCmdTouchGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 info[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1309, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibTouchDevGetDeviceInfo(info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1315, "pdLibTouchGetDeviceInfo ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 1318, "FrontVendorID =0x%04x\n", info[0]);
	PD_LOG_DBG("process.c", 1319, "FrontFwVersion=0x%04x\n", info[1]);
	PD_LOG_DBG("process.c", 1320, "BackVendorID = 0x%04x\n", info[2]);
	PD_LOG_DBG("process.c", 1321, "BackFwVersion= 0x%04x\n", info[3]);
	write_le16(prmBuf + 4,  info[0]);
	write_le16(prmBuf + 6,  info[1]);
	write_le16(prmBuf + 8,  info[2]);
	write_le16(prmBuf + 10, info[3]);
	*prmLen = 8u;
	return ret;
}

/* 0x2015 */
int pdLibJigCmdGetBarkleyVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 info[11];
	int ret;

	memset(info, 0xFF, sizeof(info));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1359, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1366, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdInternalGetMotionDeviceInfo(info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1372, "Get Barkley Version ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 1376, "FwVersion = 0x%04x\n", info[0] & 0xFFFFu);
	PD_LOG_DBG("process.c", 1377, "HwInfo = 0x%04x\n", (info[0] >> 16) & 0xFFFFu);
	write_le32(prmBuf + 4, info[0]);
	*prmLen = 4u;
	return ret;
}

/* 0x2016 */
int pdLibJigCmdGetAbbyVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 hwVer = 0, fwVer = 0, dfVer = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1409, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1416, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_FD3CD024(&hwVer, &fwVer, &dfVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1422, "Get Abby Version ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 1426, "Abby Version HW=0x%04X FW=0x%04X DF=0x%04X\n", hwVer, fwVer, dfVer);
	write_le16(prmBuf + 4, (SceUInt16)(hwVer & 0xFFFFu));
	write_le16(prmBuf + 6, (SceUInt16)(fwVer & 0xFFFFu));
	write_le16(prmBuf + 8, (SceUInt16)(dfVer & 0xFFFFu));
	*prmLen = 6u;
	return ret;
}

/* 0x2017 */
int pdLibJigCmdGetErnieHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 hwInfo;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1461, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1468, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
	prmBuf[4] = 0;
	prmBuf[5] = (SceUInt8)((hwInfo >> 8) & 0xFFu);
	prmBuf[6] = (SceUInt8)((hwInfo >> 16) & 0xFFu);
	prmBuf[7] = (SceUInt8)((hwInfo >> 24) & 0xFFu);
	*prmLen = 4u;
	return SCE_OK;
}

int pdLibJigCmdGetVshHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 hwInfo = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1505, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1512, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSysconGetHardwareInfoWrapper(&hwInfo);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1518, "vshSysconGetHardwareInfo(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = 0;
	prmBuf[5] = (SceUInt8)((hwInfo >> 8) & 0xFFu);
	prmBuf[6] = (SceUInt8)((hwInfo >> 16) & 0xFFu);
	prmBuf[7] = (SceUInt8)((hwInfo >> 24) & 0xFFu);
	*prmLen = 4u;
	return SCE_OK;
}

/* 0x2018 */
int pdLibJigCmdGetErnieDLVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 dlVer = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1553, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1560, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_4F97DD38(&dlVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1566, "scePdPowerGetErnieDLVersion : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le32(prmBuf + 4, dlVer);
	*prmLen = 4u;
	return SCE_OK;
}

/* 0x2019 */
int pdLibJigCmdGetConfigstorageVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 info[6];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1602, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1609, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(info, 0, sizeof(info));
	ret = ScePdPower_D7A704BE(info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1615, "scePdPowerGetConfigStorageInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = (SceUInt8)((info[0] >> 8) & 0xFFu);
	prmBuf[5] = (SceUInt8)(info[0] & 0xFFu);
	*prmLen = 2u;
	return ret;
}

/* 0x201B */
int pdLibJigCmdTouchGetConfigVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 frontCfg = 0, backCfg = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1648, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1655, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibTouchDevGetConfigVersion(0, &frontCfg);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1661, "pdLibTouchDevGetConfigVersion ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibTouchDevGetConfigVersion(1, &backCfg);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1666, "pdLibTouchDevGetConfigVersion ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(prmBuf + 4, (SceUInt16)(frontCfg & 0xFFFFu));
	write_le16(prmBuf + 6, (SceUInt16)(backCfg & 0xFFFFu));
	*prmLen = 4u;
	return ret;
}

/* 0x201C */
int pdLibJigCmdTouchGetLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 frontId[8], backId[8];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1703, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1710, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibTouchDevGetUniqueId(0, frontId, 8);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1716, "pdLibTouchDevGetUniqueId ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibTouchDevGetUniqueId(1, backId, 8);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1721, "pdLibTouchDevGetUniqueId ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4,  frontId, 8);
	memcpy(prmBuf + 12, backId,  8);
	*prmLen = 16u;
	return ret;
}

/* 0x201D */
int pdLibJigCmdTouchGetDeviceInfoAll(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	TouchDeviceInfoAll info;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1755, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1762, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		return PROC_ERR_INVALID_ARG;
	}
	memset(&info, 0, sizeof(info));
	ret = pdLibTouchDevGetDeviceInfoAll(&info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1767, "pdLibTouchDevGetDeviceInfoAll ERROR! ret=0x%08x\n", ret);
		return ret;
	}
	write_le16(prmBuf + 4,  info.frontVendorId);
	write_le16(prmBuf + 6,  info.frontFwVersion);
	write_le16(prmBuf + 8,  info.frontConfigVer);
	write_le16(prmBuf + 10, info.frontReserved);
	write_le16(prmBuf + 12, info.backVendorId);
	write_le16(prmBuf + 14, info.backFwVersion);
	write_le16(prmBuf + 16, info.backConfigVer);
	write_le16(prmBuf + 18, info.backReserved);
	*prmLen = 16u;
	return ret;
}

/* 0x201E */
int pdLibJigCmdSaveBatteryCalibration(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 vRam = 0, vCal = 0, cRam = 0, cCal = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1815, "invalid argument\n");
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1822, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_39C43C0A(&vRam, &vCal, &cRam, &cCal);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1831, "scePdPowerGetBatteryCalibData() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageSetBatteryCalibVerify(vCal, cCal);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1838, "pdLibIdStorageSetBatteryCalibVerify() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(prmBuf + 4, vCal);
	write_le16(prmBuf + 6, cCal);
	*prmLen = 4u;
	return ret;
}

/* 0x201F */
int pdLibJigCmdGetBatteryCalibration(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 vCal = 0, cCal = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1873, "invalid argument\n");
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1880, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetBatteryCalibration(&vCal, &cCal);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1888, "pdLibIdStorageGetBatteryCalibration() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(prmBuf + 4, vCal);
	write_le16(prmBuf + 6, cCal);
	*prmLen = 4u;
	return ret;
}

/* 0x2020 */
int pdLibJigCmdWriteKibanId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 data[32];
	int ret;

	memset(data, 0, sizeof(data));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1923, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 1930, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(data, prmBuf, 32);
	ret = vshSblSsSetNvsDataWrapper(3, data, 32);
	if (ret < 0)
		PD_LOG_ERR("process.c", 1939, "vshSblSsSetNvsData : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2021 */
int pdLibJigCmdReadKibanId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 data[32];
	int ret;

	memset(data, 0, sizeof(data));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 1969, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 1976, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSblSsGetNvsDataWrapper(3, data, 32);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 1983, "vshSblSsGetNvsData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, data, 32);
	*prmLen = 32u;
	return ret;
}

/* 0x2022 */
int pdLibJigCmdWriteProductId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *leaf;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2020, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 2027, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	leaf = (SceUInt8 *)malloc(512);
	if (leaf == SCE_NULL) {
		PD_LOG_ERR("process.c", 2035, "Can't allocate memory\n");
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2043, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
	} else {
		int i;
		for (i = 0; i < 32; ++i) {
			leaf[104 + i] = prmBuf[i];
			PD_LOG_DBG("process.c", 2049, "product_code[%d] : 0x%02x\n", i, (int)(SceInt8)prmBuf[i]);
		}
		ret = pdLibIdStorageSetAreaData(0x0102, leaf);
		if (ret < 0)
			PD_LOG_ERR("process.c", 2055, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	}
	free(leaf);
	*prmLen = 0;
	return ret;
}

/* 0x2023 */
int pdLibJigCmdReadProductId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *leaf;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2090, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2097, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	leaf = (SceUInt8 *)malloc(512);
	if (leaf == SCE_NULL) {
		PD_LOG_ERR("process.c", 2104, "Can't allocate memory\n");
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2112, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
	} else {
		memcpy(prmBuf + 4, leaf + 104, 32);
		*prmLen = 32u;
	}
	free(leaf);
	return ret;
}

/* 0x2024 */
int pdLibJigCmdWriteGcpId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2159, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 2166, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2174, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
	} else {
		int i;
		for (i = 0; i < 32; ++i) {
			leaf[72 + i] = prmBuf[i];
			PD_LOG_DBG("process.c", 2180, "gcpId[%d] : 0x%02x\n", i, (int)(SceInt8)prmBuf[i]);
		}
		ret = pdLibIdStorageSetAreaData(0x0102, leaf);
		if (ret < 0)
			PD_LOG_ERR("process.c", 2186, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x2025 */
int pdLibJigCmdReadGcpId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2216, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2224, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2231, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	{
		int i;
		for (i = 0; i < 32; ++i) {
			prmBuf[4 + i] = leaf[72 + i];
			PD_LOG_DBG("process.c", 2238, "productCode[%d] : 0x%02x\n", i, (int)(SceInt8)leaf[72 + i]);
		}
	}
	*prmLen = 32u;
	return ret;
}

/* 0x2026 */
int pdLibJigCmdWriteIdlog(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2270, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 512u) {
		PD_LOG_ERR("process.c", 2277, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetAreaData(0x0100, prmBuf);
	if (ret < 0)
		PD_LOG_ERR("process.c", 2285, "pdLibIdStorageSetMtpSerial : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2027 */
int pdLibJigCmdReadIdlog(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2317, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2324, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0100, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2332, "pdLibIdStorageSetMtpSerial : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, leaf, 512);
	*prmLen = 512u;
	return ret;
}

/* 0x2028 */
int pdLibJigCmdWriteUsbMtp(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2364, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 64u) {
		PD_LOG_ERR("process.c", 2371, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetMtpSerial(prmBuf, 64);
	if (ret < 0)
		PD_LOG_ERR("process.c", 2378, "pdLibIdStorageSetMtpSerial : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2029 */
int pdLibJigCmdReadUsbMtp(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 buf[64];
	int ret;

	memset(buf, 0, sizeof(buf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2409, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2416, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetMtpSerial(buf, 64);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2423, "pdLibIdStorageSetMtpSerial : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, buf, 64);
	*prmLen = 64u;
	return ret;
}

/* 0x202B */
int pdLibJigCmdWriteDeviceLocation(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2456, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 512u) {
		PD_LOG_ERR("process.c", 2463, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetAreaData(0x0114, prmBuf);
	if (ret < 0)
		PD_LOG_ERR("process.c", 2471, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x202C */
int pdLibJigCmdReadDeviceLocation(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2502, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2509, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0114, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2517, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, leaf, 512);
	*prmLen = 512u;
	return ret;
}

/* 0x202D */
int pdLibJigCmdWriteProductTypeInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2552, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		PD_LOG_ERR("process.c", 2559, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(leaf, 0, sizeof(leaf));
	ret = pdLibIdStorageGetAreaData(0x0115, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2569, "pdLibIdStorageGetAreaData(), ret=0x%08x\n", ret);
	} else {
		memcpy(leaf, prmBuf, 16);
		ret = pdLibIdStorageSetAreaData(0x0115, leaf);
		if (ret < 0)
			PD_LOG_ERR("process.c", 2581, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x202E */
int pdLibJigCmdReadProductTypeInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2614, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2621, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0115, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2629, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, leaf, 16);
	*prmLen = 16u;
	return ret;
}

/* 0x2030 */
int pdLibJigCmdReadPreInsPkgVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SpkgVersionInfo info;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2663, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2670, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(&info, 0, sizeof(info));
	ret = sceSblUsGetSpkgInfoWrapper(24, &info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2689, "ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 2693, "PreInsPkg version=0x%08x\n", info.version);
	write_le32(prmBuf + 4, info.version);
	*prmLen = 4u;
	return ret;
}

/* 0x2031 */
int pdLibJigCmdWriteContentsVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2726, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 2733, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2741, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
	} else {
		int i;
		for (i = 0; i < 4; ++i) {
			leaf[168 + i] = prmBuf[i];
			PD_LOG_DBG("process.c", 2747, "contents_version[%d] : 0x%02x\n", i, (int)(SceInt8)prmBuf[i]);
		}
		ret = pdLibIdStorageSetAreaData(0x0102, leaf);
		if (ret < 0)
			PD_LOG_ERR("process.c", 2753, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	}
	*prmLen = 0;
	return ret;
}

/* 0x2032 */
int pdLibJigCmdReadContentsVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2782, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 2790, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2797, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, leaf + 168, 4);
	*prmLen = 4u;
	return ret;
}

/* 0x2033 */
int pdLibJigCmdWriteFactSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 ver = 0;
	SceUInt8 verBytes[4];
	SceUInt32 offset;
	int ret, i;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2837, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("process.c", 2844, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2852, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	jigCmdGetSoftVer(&ver);
	write_le32(verBytes, ver);
	switch (prmBuf[0]) {
	case 0: offset = 352u; break;
	case 1: offset = 356u; break;
	case 2: offset = 360u; break;
	default:
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	for (i = 0; i < 4; ++i) {
		leaf[offset + (SceUInt32)i] = verBytes[i];
		PD_LOG_DBG("process.c", 2870 + prmBuf[0] * 6, "contents_version[%d] : 0x%02x\n",
		           i, (int)(SceInt8)verBytes[i]);
	}
	ret = pdLibIdStorageSetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2893, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, verBytes, 4);
	*prmLen = 4u;
	return ret;
}

/* 0x2034 */
int pdLibJigCmdReadFactSoftVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt32 offset;
	int ret, i;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 2930, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("process.c", 2938, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 2947, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	switch (prmBuf[0]) {
	case 0: offset = 352u; break;
	case 1: offset = 356u; break;
	case 2: offset = 360u; break;
	default:
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	for (i = 0; i < 4; ++i) {
		prmBuf[4 + i] = leaf[offset + (SceUInt32)i];
		PD_LOG_DBG("process.c", 2958 + prmBuf[0] * 6, "contents_version[%d] : 0x%02x\n",
		           i, prmBuf[4 + i]);
	}
	*prmLen = 4u;
	return ret;
}

/* 0x2035 */
int pdLibJigCmdGetVshAndPreInsVerUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 vshBuf[12], preBuf[12], readBuf[12];
	SceUInt32 tmpLen;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3010, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3017, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	tmpLen = 0;
	ret = pdLibJigCmdReadVshVersion(vshBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3026, "pdLibJigCmdReadVSHVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	tmpLen = 0;
	ret = pdLibJigCmdReadPreInsPkgVersion(preBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3034, "pdLibJigCmdReadPreInsPkgVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}

	tmpLen = 4;
	ret = pdLibJigCmdWriteContentsVer(preBuf + 4, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3043, "pdLibJigCmdWriteContentsVer() : 0x%08x\n", ret);
		*prmLen = tmpLen;
		return ret;
	}

	tmpLen = 0;
	ret = pdLibJigCmdReadContentsVer(readBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3051, "pdLibJigCmdReadContentsVer() : 0x%08x\n", ret);
		*prmLen = tmpLen;
		return ret;
	}
	if (memcmp(preBuf + 4, readBuf + 4, 4) != 0) {
		PD_LOG_ERR("process.c", 3057, "Compare Error : %d\n", 1);
		*prmLen = tmpLen;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, vshBuf + 4, 4);
	memcpy(prmBuf + 8, preBuf + 4, 4);
	*prmLen = 8u;
	return SCE_OK;
}

/* 0x2036 */
int pdLibJigCmdReadCustomDataVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SpkgVersionInfo info;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3096, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3103, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(&info, 0, sizeof(info));
	ret = sceSblUsGetSpkgInfoWrapper(28, &info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3123, "sceSblUsGetSpkgInfo() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 3126, "Custom data version : 0x%08x\n", info.version);
	PD_LOG_DBG("process.c", 3127, "info->status[1] : 0x%02x\n", info.status[1]);
	write_le32(prmBuf + 4, info.version);
	prmBuf[8] = info.status[1];
	*prmLen = 5u;
	return ret;
}

/* 0x2037 */
int pdLibJigCmdGetVshPreInsCustomVerUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 vshBuf[12], preBuf[12], readBuf[12];
	SceUInt8 themeWrite[8], themeRead[8];
	SpkgVersionInfo customInfo;
	SceUInt32 tmpLen;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3175, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3182, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	tmpLen = 0;
	ret = pdLibJigCmdReadVshVersion(vshBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3191, "pdLibJigCmdReadVSHVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	tmpLen = 0;
	ret = pdLibJigCmdReadPreInsPkgVersion(preBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3199, "pdLibJigCmdReadPreInsPkgVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	tmpLen = 4;
	ret = pdLibJigCmdWriteContentsVer(preBuf + 4, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3208, "pdLibJigCmdWriteContentsVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	tmpLen = 0;
	ret = pdLibJigCmdReadContentsVer(readBuf, &tmpLen);
	if (ret < 0) {
		*prmLen = 0;
		return ret;
	}
	if (memcmp(preBuf + 4, readBuf + 4, 4) != 0) {
		PD_LOG_ERR("process.c", 3223, "Compare Error : %d\n", 1);
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}

	memset(&customInfo, 0, sizeof(customInfo));
	ret = sceSblUsGetSpkgInfoWrapper(28, &customInfo);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3232, "sceSblUsGetSpkgInfo() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(themeWrite, 0, sizeof(themeWrite));
	memset(themeRead, 0, sizeof(themeRead));
	write_le32(themeWrite, customInfo.version);
	themeWrite[4] = customInfo.status[1];
	ret = pdLibIdStorageSetCustomThemeVersion(themeWrite);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3242, "pdLibIdStorageSetCustomThemeVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetCustomThemeVersion(themeRead);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3249, "pdLibIdStorageGetCustomThemeVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(themeWrite, themeRead, 8) != 0) {
		PD_LOG_ERR("process.c", 3256, "Compare Error : %d\n", 1);
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}

	memcpy(prmBuf + 4,  vshBuf + 4, 4);
	memcpy(prmBuf + 8,  preBuf + 4, 4);
	memcpy(prmBuf + 12, themeRead,  5);
	*prmLen = 13u;
	return SCE_OK;
}

/* 0x2038 */
int pdLibJigCmdReadCustomThemeVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 ver[8];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3300, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3307, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(ver, 0, sizeof(ver));
	ret = pdLibIdStorageGetCustomThemeVersion(ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3317, "pdLibIdStorageGetCustomThemeVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, ver, 5);
	*prmLen = 5u;
	return ret;
}

/* 0x2039 */
int pdLibJigCmdGetEmmcVersion2(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 vid = 0, rev = 0xFFu;
	SceUInt8 ver[6];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3361, "invalid argument\n");
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3367, "invalid argument length(%ld) ret=0x%08x\n", (long)*prmLen, 0);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibMmcDevGetVendorID(0, &vid);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3375, "pdLibMmcDevGetVendorID ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(ver, 0, sizeof(ver));
	ret = pdLibMmcDevGetVersion2(0, ver, &rev);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3385, "pdLibMmcDevGetVersion ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(prmBuf + 4, 0, 9);
	prmBuf[4]  = vid;
	prmBuf[5]  = ver[5];
	prmBuf[6]  = ver[4];
	prmBuf[7]  = ver[3];
	prmBuf[8]  = ver[2];
	prmBuf[9]  = ver[1];
	prmBuf[10] = ver[0];
	prmBuf[11] = (vid == 0x15u) ? rev : 0;
	*prmLen = 9u;
	return ret;
}

/* 0x2040 */
int pdLibJigCmdReadTouchpanelLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 fLot[8], bLot[8];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3430, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3437, "Param size Error : %ld\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetTouchpanelLotInfo(fLot, 8, bLot, 8);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3449, "pdLibIdStorageGetTouchpanelLotInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4,  fLot, 8);
	memcpy(prmBuf + 12, bLot, 8);
	*prmLen = 16u;
	return ret;
}

/* Unsupported legacy command stub */
int pdLibJigCmdUnsupported2041(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3481, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3488, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	PD_LOG_ERR("process.c", 3497, "unsupported cmd ret=0x%08x\n", PROC_ERR_UNSUPPORTED);
	return PROC_ERR_UNSUPPORTED;
}

/* 0x2042 */
int pdLibJigCmdWriteBatteryLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3523, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 3530, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetBatteryLotInfo(prmBuf, 32);
	if (ret < 0)
		PD_LOG_ERR("process.c", 3537, "ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2043 */
int pdLibJigCmdReadBatteryLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3563, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3570, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetBatteryLotInfo(prmBuf + 4, 32);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3579, "pdLibIdStorageGetBatteryLotInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 32u;
	return ret;
}

/* 0x2044 */
int pdLibJigCmdWriteOledLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3606, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		PD_LOG_ERR("process.c", 3613, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetOledLotInfo(prmBuf, 16);
	if (ret < 0)
		PD_LOG_ERR("process.c", 3620, "ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2045 */
int pdLibJigCmdReadOledLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3646, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3653, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetOledLotInfo(prmBuf + 4, 16);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3662, "pdLibIdStorageGetOLEDLotInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 16u;
	return ret;
}

/* 0x2046 */
int pdLibJigCmdWriteSubLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3689, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		PD_LOG_ERR("process.c", 3696, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetSubLotInfo(prmBuf, 16);
	if (ret < 0)
		PD_LOG_ERR("process.c", 3704, "ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2047 */
int pdLibJigCmdReadSubLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3730, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3737, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetSubLotInfo(prmBuf + 4, 16);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3747, "pdLibIdStorageGetBatteryLotInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 16u;
	return ret;
}

/* 0x2048 */
int pdLibJigCmdWriteLcdModLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3774, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 3781, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetLcdModLotInfo(prmBuf, 32);
	if (ret < 0)
		PD_LOG_ERR("process.c", 3789, "ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2049 */
int pdLibJigCmdReadLcdModLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3815, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3822, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetLcdModLotInfo(prmBuf + 4, 32);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3832, "pdLibIdStorageGetLcdModLotInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 32u;
	return ret;
}

/* 0x2060 */
int pdLibJigCmdWriteLaunchOptionData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3859, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 3866, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageWriteLaunchOptionData(prmBuf, 2);
	if (ret < 0)
		PD_LOG_ERR("process.c", 3874, "pdLibIdStorageWriteLaunchOptionData 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2061 */
int pdLibJigCmdReadLaunchOptionData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 opt = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3901, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3908, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageReadLaunchOptionData(&opt, 2);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3916, "pdLibIdStorageWriteLaunchOptionData 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(prmBuf + 4, opt);
	*prmLen = 2u;
	return ret;
}

/* 0x2062 */
int pdLibJigCmdReadLaunchOptionFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 flag = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3949, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 3956, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageReadLaunchOptionFlag(&flag, 1);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 3964, "pdLibIdStorageWriteLaunchOptionData 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = flag;
	*prmLen = 1u;
	return ret;
}

/* 0x2063 */
int pdLibJigCmdWriteTemperatureThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 data[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 3994, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 4001, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(data, prmBuf, 4);
	ret = pdLibIdStorageSetTemperatureThreshold(data);
	if (ret < 0)
		PD_LOG_ERR("process.c", 4013, "pdLibIdStorageSetColorVariation : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2064 */
int pdLibJigCmdReadTemperatureThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 data[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4040, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4048, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(data, 0, sizeof(data));
	ret = pdLibIdStorageGetTemperatureThreshold(data);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4055, "pdLibIdStorageGetTemperatureThreashold : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, data, 4);
	*prmLen = 4u;
	return ret;
}

/* 0x2070 */
int pdLibJigCmdGetErnieVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 fwVer = 0, hwRaw = 0, dlVer = 0;
	SceUInt16 cfgRaw[6];
	SceUInt8 hwBytes[4], fwBytes[4], dlBytes[4], cfgBytes[2];
	SceUInt8 rHw[4], rFw[4], rDl[4], rCfg[2];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4109, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4115, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	ret = ScePdPower_72A6E756(&fwVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4124, "pdLibJigCmdGetErnieVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le32(fwBytes, fwVer);

	hwRaw = (SceUInt32)ScePdPower_0C1BD4E1();
	hwBytes[0] = 0;
	hwBytes[1] = (SceUInt8)((hwRaw >> 8) & 0xFFu);
	hwBytes[2] = (SceUInt8)((hwRaw >> 16) & 0xFFu);
	hwBytes[3] = (SceUInt8)((hwRaw >> 24) & 0xFFu);

	ret = ScePdPower_4F97DD38(&dlVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4140, "pdLibJigCmdGetErnieDLVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le32(dlBytes, dlVer);

	memset(cfgRaw, 0, sizeof(cfgRaw));
	ret = ScePdPower_D7A704BE(cfgRaw);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4148, "pdLibJigCmdGetConfigstorageVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	cfgBytes[0] = (SceUInt8)((cfgRaw[0] >> 8) & 0xFFu);
	cfgBytes[1] = (SceUInt8)(cfgRaw[0] & 0xFFu);

	ret = pdLibIdStorageSetErnieFwVersion(read_le32(fwBytes));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4157, "pdLibJigCmdWriteErnieFWVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageSetErnieHwInfo(read_le32(hwBytes));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4166, "pdLibJigCmdWriteErnieHwInfo() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageSetErnieDlVersion(read_le32(dlBytes));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4175, "pdLibJigCmdWriteErnieDlVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageSetErnieCfgVersion(read_le16(cfgBytes));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4184, "pdLibJigCmdWriteErnieCfgVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}

	ret = pdLibIdStorageGetErnieHwInfo(rHw);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4191, "pdLibIdStorageGetErnieHwInfo() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetErnieFwVersion(rFw);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4196, "pdLibIdStorageGetErnieFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetErnieDlVersion(rDl);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4201, "pdLibIdStorageGetErnieDlVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetErnieCfgVersion(rCfg);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4206, "pdLibIdStorageGetErnieCfgVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(hwBytes, rHw, 4) != 0 || memcmp(fwBytes, rFw, 4) != 0 ||
	    memcmp(dlBytes, rDl, 4) != 0 || memcmp(cfgBytes, rCfg, 2) != 0) {
		PD_LOG_ERR("process.c", 4214, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4,  hwBytes,  4);
	memcpy(prmBuf + 8,  fwBytes,  4);
	memcpy(prmBuf + 12, dlBytes,  4);
	memcpy(prmBuf + 16, cfgBytes, 2);
	*prmLen = 14u;
	return SCE_OK;
}

/* 0x2071 */
int pdLibJigCmdGetEmmcVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 verBuf[16];
	SceUInt8 rVid = 0, rVer[6];
	SceUInt8 *smartBuf;
	SceUInt32 tmpLen = 0;
	int ret, i;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4264, "invalid argument\n");
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4270, "invalid argument length(%ld)\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	memset(verBuf, 0, sizeof(verBuf));
	ret = pdLibJigCmdGetEmmcVersion(verBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4279, "pdLibJigCmdGetEmmcVersion() : 0x%08x\n", ret);
		*prmLen = tmpLen;
		return ret;
	}
	ret = pdLibIdStorageSetEmmcFwVersion(verBuf[4], verBuf + 5, 6);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4288, "pdLibJigCmdWriteEmmcFWVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(rVer, 0, sizeof(rVer));
	ret = pdLibIdStorageGetEmmcFwVersion(&rVid, rVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4295, "pdLibIdStorageGetEmmcFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	for (i = 0; i < 6; ++i)
		PD_LOG_DBG("process.c", 4300, "fwversion[%d] : 0x%02x\n", i, rVer[i]);
	if (verBuf[4] != rVid || memcmp(verBuf + 5, rVer, 6) != 0) {
		PD_LOG_ERR("process.c", 4310, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}

	smartBuf = (SceUInt8 *)malloc(516);
	if (smartBuf == SCE_NULL) {
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	memset(smartBuf, 0, 516);
	tmpLen = 0;
	ret = pdLibJigCmdMmcGetSmart(smartBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4327, "pdLibJigCmdMmcGetSmart() : 0x%08x\n", ret);
		*prmLen = tmpLen;
	} else {
		memcpy(prmBuf + 4,  verBuf + 4,   7);
		memcpy(prmBuf + 11, smartBuf + 4, 512);
		*prmLen = 519u;
	}
	free(smartBuf);
	return ret;
}

/* 0x2072 */
int pdLibJigCmdGetElmoVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 ver = 0;
	SceUInt8 wVer[2], rVer[2];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4377, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4383, "Parameter Size Error, size=0x%ld\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_D35E7D68(&ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4392, "pdLibJigCmdGetElmoVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(wVer, (SceUInt16)(ver & 0xFFFFu));
	ret = pdLibIdStorageSetElmoFwVersion(read_le16(wVer));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4402, "pdLibJigCmdWriteElmoFWVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetElmoFwVersion(rVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4409, "pdLibIdStorageGetElmoFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(wVer, rVer, 2) != 0) {
		PD_LOG_ERR("process.c", 4415, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, wVer, 2);
	*prmLen = 2u;
	return SCE_OK;
}

/* 0x2073 */
int pdLibJigCmdGetCookieVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 ver = 0;
	SceUInt8 wVer[2], rVer[2];
	int ret;

	PD_LOG_DBG("process.c", 4453, "%s() called\n", "pdLibJigCmdGetCookieVersionUnity");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4457, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4464, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_8152065A(&ver);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4472, "pdLibJigCmdGetCookieVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(wVer, (SceUInt16)(ver & 0xFFFFu));
	ret = pdLibIdStorageSetCookieFwVersion(read_le16(wVer));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4481, "pdLibJigCmdWriteCookieFWVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetCookieFwVersion(rVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4488, "pdLibIdStorageGetCookieFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(wVer, rVer, 2) != 0) {
		PD_LOG_ERR("process.c", 4494, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, wVer, 2);
	*prmLen = 2u;
	return SCE_OK;
}

/* 0x2074 */
int pdLibJigCmdGetTouchInfoUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	TouchDeviceInfoAll info;
	SceUInt8 fLot[8], bLot[8];
	SceUInt16 rFVid = 0, rFFw = 0, rBVid = 0, rBFw = 0;
	SceUInt16 rFCfg = 0, rBCfg = 0;
	SceUInt8 rFLot[8], rBLot[8];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4541, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4548, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           PROC_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	memset(&info, 0, sizeof(info));
	ret = pdLibTouchDevGetDeviceInfoAll(&info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4556, "pdLibJigCmdTouchGetDeviceInfoAll() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibTouchDevGetUniqueId(0, fLot, 8);
	if (ret < 0 || (ret = pdLibTouchDevGetUniqueId(1, bLot, 8)) < 0) {
		PD_LOG_ERR("process.c", 4564, "pdLibJigCmdTouchGetLotInfo() ; 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}

	ret = pdLibIdStorageSetTouchpanelFwVersion(info.frontVendorId, info.frontFwVersion,
	                                           info.backVendorId, info.backFwVersion);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4580, "pdLibJigCmdWriteTouchPanelFWVer() ; 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageSetTouchpanelConfigVersion(info.frontConfigVer, info.backConfigVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4592, "pdLibJigCmdWriteTouchConfigVersion() ; 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageSetTouchpanelLotInfo(fLot, 8, bLot, 8);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4601, "pdLibJigCmdWriteTouchLotInfo() ; 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}

	ret = pdLibIdStorageGetTouchpanelFwVersion(&rFVid, &rFFw, &rBVid, &rBFw);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4608, "pdLibIdStorageGetTouchpanelFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (rFVid != info.frontVendorId || rFFw != info.frontFwVersion ||
	    rBVid != info.backVendorId  || rBFw != info.backFwVersion) {
		PD_LOG_ERR("process.c", 4615, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}

	ret = pdLibIdStorageGetTouchpanelConfigVersion(&rFCfg, &rBCfg);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4623, "pdLibIdStorageGetTouchpanelConfigVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (rFCfg != info.frontConfigVer || rBCfg != info.backConfigVer) {
		PD_LOG_ERR("process.c", 4628, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}

	memset(rFLot, 0, sizeof(rFLot));
	memset(rBLot, 0, sizeof(rBLot));
	ret = pdLibIdStorageGetTouchpanelLotInfo(rFLot, 8, rBLot, 8);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4636, "pdLibIdStorageGetTouchpanelLotInfo() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(fLot, rFLot, 8) != 0 || memcmp(bLot, rBLot, 8) != 0) {
		PD_LOG_ERR("process.c", 4641, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}

	write_le16(prmBuf + 4,  info.frontVendorId);
	write_le16(prmBuf + 6,  info.frontFwVersion);
	write_le16(prmBuf + 8,  info.frontConfigVer);
	write_le16(prmBuf + 10, info.frontReserved);
	write_le16(prmBuf + 12, info.backVendorId);
	write_le16(prmBuf + 14, info.backFwVersion);
	write_le16(prmBuf + 16, info.backConfigVer);
	write_le16(prmBuf + 18, info.backReserved);
	memcpy(prmBuf + 20, fLot, 8);
	memcpy(prmBuf + 28, bLot, 8);
	*prmLen = 32u;
	return SCE_OK;
}

/* 0x2075 */
int pdLibJigCmdGetBarkleyVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 info[11];
	SceUInt8 wData[4], rFw[2], rHw[2];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4684, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4691, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(info, 0xFF, sizeof(info));
	ret = pdInternalGetMotionDeviceInfo(info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4699, "pdLibJigCmdGetBarkleyVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le32(wData, info[0]);
	ret = pdLibIdStorageSetBarkleyFwVersion(read_le16(wData), read_le16(wData + 2));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4708, "pdLibJigCmdWriteBarkleyFWVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetBarkleyFwVersion(rFw, rHw);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4715, "pdLibIdStorageGetBarkleyFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(wData, rFw, 2) != 0 || memcmp(wData + 2, rHw, 2) != 0) {
		PD_LOG_ERR("process.c", 4722, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, wData, 4);
	*prmLen = 4u;
	return SCE_OK;
}

/* 0x2076 */
int pdLibJigCmdGetAbbyVersionUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 hwVer = 0, fwVer = 0, dfVer = 0;
	SceUInt8 wData[6], rHw[2], rFw[2], rDf[2];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4761, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 4768, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = ScePdPower_FD3CD024(&hwVer, &fwVer, &dfVer);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4776, "pdLibJigCmdGetAbbyVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	write_le16(wData + 0, (SceUInt16)(hwVer & 0xFFFFu));
	write_le16(wData + 2, (SceUInt16)(fwVer & 0xFFFFu));
	write_le16(wData + 4, (SceUInt16)(dfVer & 0xFFFFu));
	ret = pdLibIdStorageSetAbbyFwVersion(read_le16(wData), read_le16(wData + 2), read_le16(wData + 4));
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4785, "pdLibJigCmdWriteAbbyFWVer() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = pdLibIdStorageGetAbbyFwVersion(rHw, rFw, rDf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4792, "pdLibIdStorageGetAbbyFwVersion() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(wData, rHw, 2) != 0 || memcmp(wData + 2, rFw, 2) != 0 || memcmp(wData + 4, rDf, 2) != 0) {
		PD_LOG_ERR("process.c", 4800, "Compare Error\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, wData, 6);
	*prmLen = 6u;
	return SCE_OK;
}

/* 0x2077 */
int pdLibJigCmdWriteKibanIdUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 orig[32], readBack[32];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4839, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 4846, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(orig, prmBuf, 32);
	ret = vshSblSsSetNvsDataWrapper(3, orig, 32);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4857, "pdLibJigCmdWriteKibanId() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(readBack, 0, sizeof(readBack));
	ret = vshSblSsGetNvsDataWrapper(3, readBack, 32);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4865, "pdLibJigCmdReadKibanId() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(orig, readBack, 32) != 0) {
		PD_LOG_ERR("process.c", 4872, "Compare Error : %d\n", 1);
		*prmLen = 32u;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, readBack, 32);
	*prmLen = 32u;
	return SCE_OK;
}

/* 0x2078 */
int pdLibJigCmdWriteProductIdUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 orig[32], readBack[32];
	SceUInt8 *leaf;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4912, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 32u) {
		PD_LOG_ERR("process.c", 4919, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(orig, prmBuf, 32);
	ret = pdLibJigCmdWriteProductId(prmBuf, prmLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4930, "pdLibJigCmdWriteProductId() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	leaf = (SceUInt8 *)malloc(512);
	if (leaf == SCE_NULL) {
		PD_LOG_ERR("process.c", 2104, "Can't allocate memory\n");
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	ret = pdLibIdStorageGetAreaData(0x0102, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 4938, "pdLibIdStorageReadData() : 0x%08x\n", ret);
		free(leaf);
		*prmLen = 0;
		return ret;
	}
	memcpy(readBack, leaf + 104, 32);
	free(leaf);
	if (memcmp(orig, readBack, 32) != 0) {
		PD_LOG_ERR("process.c", 4945, "Compare Error : %d\n", 1);
		*prmLen = 32u;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, readBack, 32);
	*prmLen = 32u;
	return SCE_OK;
}

/* 0x2079 */
int pdLibJigCmdWriteProductTypeInfoUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 orig[16], readBuf[24];
	SceUInt32 tmpLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 4985, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		PD_LOG_ERR("process.c", 4992, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(orig, prmBuf, 16);
	ret = pdLibJigCmdWriteProductTypeInfo(prmBuf, prmLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5003, "pdLibJigCmdWriteProductTypeInfo() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(readBuf, 0, sizeof(readBuf));
	ret = pdLibJigCmdReadProductTypeInfo(readBuf, &tmpLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5011, "pdLibIdStorageReadData() : 0x%08x\n", ret);
		*prmLen = tmpLen;
		return ret;
	}
	if (memcmp(orig, readBuf + 4, 16) != 0) {
		PD_LOG_ERR("process.c", 5018, "Compare Error : %d\n", 1);
		*prmLen = tmpLen;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, readBuf + 4, 16);
	*prmLen = 16u;
	return SCE_OK;
}

/* 0x207A */
int pdLibJigCmdWriteIdlogUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *orig, *readBuf;
	SceUInt32 tmpLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5056, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 512u) {
		PD_LOG_ERR("process.c", 5063, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	orig = (SceUInt8 *)malloc(512);
	if (orig == SCE_NULL) {
		PD_LOG_ERR("process.c", 5071, "Can't allocate memory\n");
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	readBuf = (SceUInt8 *)malloc(516);
	if (readBuf == SCE_NULL) {
		PD_LOG_ERR("process.c", 5077, "Can't allocate memory\n");
		free(orig);
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	memcpy(orig, prmBuf, 512);
	memset(readBuf, 0, 516);

	ret = pdLibIdStorageSetAreaData(0x0100, prmBuf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5091, "pdLibJigCmdWriteIdlog() : 0x%08x\n", ret);
	} else {
		ret = pdLibJigCmdReadIdlog(readBuf, &tmpLen);
		if (ret < 0) {
			PD_LOG_ERR("process.c", 5099, "pdLibIdStorageReadData() : 0x%08x\n", ret);
		} else if (memcmp(orig, readBuf + 4, 512) != 0) {
			PD_LOG_ERR("process.c", 5106, "Compare Error : %d\n", 1);
			ret = PROC_ERR_COMPARE;
		} else {
			memcpy(prmBuf + 4, readBuf + 4, 512);
			tmpLen = 512u;
		}
	}
	free(orig);
	free(readBuf);
	*prmLen = tmpLen;
	return ret;
}

/* 0x207B */
int pdLibJigCmdWriteUsbMtpUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 orig[64], readBack[64];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5155, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 64u) {
		PD_LOG_ERR("process.c", 5162, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memcpy(orig, prmBuf, 64);
	ret = pdLibIdStorageSetMtpSerial(prmBuf, 64);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5173, "pdLibJigCmdWriteUsbMtp() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(readBack, 0, sizeof(readBack));
	ret = pdLibIdStorageGetMtpSerial(readBack, 64);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5181, "pdLibIdStorageReadData() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (memcmp(orig, readBack, 64) != 0) {
		PD_LOG_ERR("process.c", 5188, "Compare Error : %d\n", 1);
		*prmLen = 64u;
		return PROC_ERR_COMPARE;
	}
	memcpy(prmBuf + 4, readBack, 64);
	*prmLen = 64u;
	return SCE_OK;
}

/* 0x207C */
int pdLibJigCmdWriteDeviceLocationUnity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *orig, *readBuf;
	SceUInt32 tmpLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5226, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 512u) {
		PD_LOG_ERR("process.c", 5233, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	orig = (SceUInt8 *)malloc(512);
	if (orig == SCE_NULL) {
		PD_LOG_ERR("process.c", 5241, "Can't allocate memory\n");
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	readBuf = (SceUInt8 *)malloc(516);
	if (readBuf == SCE_NULL) {
		PD_LOG_ERR("process.c", 5247, "Can't allocate memory\n");
		free(orig);
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	memcpy(orig, prmBuf, 512);
	memset(readBuf, 0, 516);

	ret = pdLibIdStorageSetAreaData(0x0114, prmBuf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5261, "pdLibJigCmdWriteDeviceLocation() : 0x%08x\n", ret);
	} else {
		ret = pdLibJigCmdReadDeviceLocation(readBuf, &tmpLen);
		if (ret < 0) {
			PD_LOG_ERR("process.c", 5269, "pdLibJigCmdReadDeviceLocation() : 0x%08x\n", ret);
		} else if (memcmp(orig, readBuf + 4, 512) != 0) {
			PD_LOG_ERR("process.c", 5276, "Compare Error : %d\n", 1);
			ret = PROC_ERR_COMPARE;
		} else {
			memcpy(prmBuf + 4, readBuf + 4, 512);
			tmpLen = 512u;
		}
	}
	free(orig);
	free(readBuf);
	*prmLen = tmpLen;
	return ret;
}

/* 0x207D */
int pdLibJigCmdGetEmmcVersion2Unity(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 vid = 0, rev = 0, rVid = 0xFFu, rRev = 0xFFu;
	SceUInt8 ver[6], wVer[6], rVer[6];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5323, "invalid argument\n");
		if (prmLen != SCE_NULL)
			*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 5329, "invalid argument length(%ld) ret=0x%08x\n", (long)*prmLen, 0);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibMmcDevGetVendorID(0, &vid);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5337, "pdLibMmcDevGetVendorID ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(ver, 0, sizeof(ver));
	ret = pdLibMmcDevGetVersion2(0, ver, &rev);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5349, "pdLibMmcDevGetVersion ERROR! ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	wVer[0] = ver[5];
	wVer[1] = ver[4];
	wVer[2] = ver[3];
	wVer[3] = ver[2];
	wVer[4] = ver[1];
	wVer[5] = ver[0];
	ret = pdLibIdStorageSetEmmcFwVersion2(vid, wVer, 6, rev);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5374, "pdLibIdStorageSetEmmcFwVersion2(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(rVer, 0, sizeof(rVer));
	ret = pdLibIdStorageGetEmmcFwVersion2(&rVid, rVer, &rRev);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5381, "pdLibIdStorageSetEmmcFwVersion2(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (rVid != vid || rRev != rev || memcmp(wVer, rVer, 6) != 0) {
		PD_LOG_ERR("process.c", 5388, "CompareError!\n");
		*prmLen = 0;
		return PROC_ERR_COMPARE;
	}
	memset(prmBuf + 4, 0, 9);
	prmBuf[4]  = vid;
	memcpy(prmBuf + 5, wVer, 6);
	prmBuf[11] = (vid == 0x15u) ? rev : 0;
	*prmLen = 9u;
	return SCE_OK;
}

/* Shared packer for leaf 0x0103 device-version summary commands 0x2100/0x2101 */
static void pack_leaf0103_summary_v1(SceUInt8 *dst, const SceUInt8 *leaf)
{
	memcpy(dst + 0,  leaf + 232, 6);  /* WLAN MAC */
	memcpy(dst + 6,  leaf + 240, 6);  /* BT MAC */
	memcpy(dst + 12, leaf + 224, 4);  /* WLAN/BT HW rev */
	memcpy(dst + 16, leaf + 0,   14); /* Ernie HW/FW/DL/Cfg */
	dst[30] = leaf[32];               /* eMMC VID */
	memcpy(dst + 31, leaf + 34,  6);  /* eMMC FW */
	memcpy(dst + 37, leaf + 64,  2);  /* Elmo FW */
	memcpy(dst + 39, leaf + 96,  2);  /* Cookie FW */
	memcpy(dst + 41, leaf + 192, 12); /* Touch Front/Back VID/FW/Cfg */
	memcpy(dst + 53, leaf + 208, 16); /* Touch Front/Back Lot */
	memcpy(dst + 69, leaf + 128, 4);  /* Barkley FW/HW */
	memcpy(dst + 73, leaf + 160, 6);  /* Abby HW/FW/DF */
}

/* 0x2100 */
int pdLibJigCmdGetDeviceVersionList(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5436, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 5443, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(leaf, 0, sizeof(leaf));
	ret = pdLibIdStorageGetAreaData(0x0103, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5454, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	pack_leaf0103_summary_v1(prmBuf + 4, leaf);
	*prmLen = 79u;
	return ret;
}

/* 0x2101 */
int pdLibJigCmdGetDeviceVersionList2(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5575, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 5582, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(leaf, 0, sizeof(leaf));
	ret = pdLibIdStorageGetAreaData(0x0103, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5593, "pdLibIdStorageGetAreaData() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	pack_leaf0103_summary_v1(prmBuf + 4, leaf);
	memcpy(prmBuf + 4 + 79, leaf + 168, 4); /* Battery Calib V/C */
	*prmLen = 83u;
	return ret;
}

/* 0x2102 */
int pdLibJigCmdGetDeviceVersionList3(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt8 *dst;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5714, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 5721, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(leaf, 0, sizeof(leaf));
	ret = pdLibIdStorageGetAreaData(0x0103, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 5732, "pdLibIdStorageGetAreaData() : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	dst = prmBuf + 4;
	memcpy(dst + 0,  leaf + 232, 6);  /* WLAN MAC */
	memcpy(dst + 6,  leaf + 240, 6);  /* BT MAC */
	memcpy(dst + 12, leaf + 224, 4);  /* WLAN/BT HW rev */
	memcpy(dst + 16, leaf + 0,   14); /* Ernie HW/FW/DL/Cfg */
	memcpy(dst + 30, leaf + 48,  8);  /* eMMC v2 (VID + 6B FW + rev) */
	memcpy(dst + 38, leaf + 64,  2);  /* Elmo FW */
	memcpy(dst + 40, leaf + 96,  2);  /* Cookie FW */
	memcpy(dst + 42, leaf + 192, 12); /* Touch Front/Back VID/FW/Cfg */
	memcpy(dst + 54, leaf + 208, 16); /* Touch Front/Back Lot */
	memcpy(dst + 70, leaf + 128, 4);  /* Barkley FW/HW */
	memcpy(dst + 74, leaf + 160, 6);  /* Abby HW/FW/DF */
	memcpy(dst + 80, leaf + 168, 4);  /* Battery Calib V/C */
	*prmLen = 84u;
	return ret;
}

/* 0x2110 */
int pdLibJigCmdWriteErnieFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5852, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 5859, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetErnieFwVersion(read_le32(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 5873, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2111 */
int pdLibJigCmdWriteEmmcFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5898, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 7u) {
		PD_LOG_ERR("process.c", 5905, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetEmmcFwVersion(prmBuf[0], prmBuf + 1, 6);
	if (ret < 0)
		PD_LOG_ERR("process.c", 5913, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2112 */
int pdLibJigCmdWriteElmoFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5940, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 5947, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetElmoFwVersion(read_le16(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 5959, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2113 */
int pdLibJigCmdWriteCookieFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 5986, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 5993, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetCookieFwVersion(read_le16(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6005, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2114 */
int pdLibJigCmdWriteTouchPanelFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6036, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 8u) {
		PD_LOG_ERR("process.c", 6043, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetTouchpanelFwVersion(read_le16(prmBuf + 0), read_le16(prmBuf + 2),
	                                           read_le16(prmBuf + 4), read_le16(prmBuf + 6));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6065, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2115 */
int pdLibJigCmdWriteBarkleyFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6093, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 6100, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetBarkleyFwVersion(read_le16(prmBuf), read_le16(prmBuf + 2));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6114, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2116 */
int pdLibJigCmdWriteAbbyFWVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6143, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 6u) {
		PD_LOG_ERR("process.c", 6150, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetAbbyFwVersion(read_le16(prmBuf), read_le16(prmBuf + 2), read_le16(prmBuf + 4));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6166, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2117 */
int pdLibJigCmdWriteErnieHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6192, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 6199, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetErnieHwInfo(read_le32(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6213, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2118 */
int pdLibJigCmdWriteErnieDlVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6239, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 6246, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetErnieDlVersion(read_le32(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6260, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2119 */
int pdLibJigCmdWriteErnieCfgVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6286, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 6293, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetErnieCfgVersion(read_le16(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6305, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x211A */
int pdLibJigCmdWriteComHwInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6331, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 6338, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetComHwInfo(read_le32(prmBuf));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6352, " 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x211B */
int pdLibJigCmdWriteComFwVer(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6377, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 100u) {
		PD_LOG_ERR("process.c", 6384, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetComFwVersion(prmBuf, 100);
	if (ret < 0)
		PD_LOG_ERR("process.c", 6392, "pdLibIdStorageSetComFwVersion : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x211C */
int pdLibJigCmdWriteTouchConfigVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6423, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		PD_LOG_ERR("process.c", 6430, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetTouchpanelConfigVersion(read_le16(prmBuf), read_le16(prmBuf + 2));
	if (ret < 0)
		PD_LOG_ERR("process.c", 6443, "pdLibIdStorageSetTouchpanelConfigVersion ERROR nResult=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x211D */
int pdLibJigCmdWriteTouchLotInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6471, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		PD_LOG_ERR("process.c", 6478, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetTouchpanelLotInfo(prmBuf, 8, prmBuf + 8, 8);
	if (ret < 0)
		PD_LOG_ERR("process.c", 6487, "pdLibIdStorageSetTouchpanelLotInfo ERROR nResult=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2300 */
int pdLibJigCmdSetConfigProcessJumpFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6515, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		PD_LOG_ERR("process.c", 6522, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	if (prmBuf[0] != 0u && prmBuf[0] != 0xFFu) {
		PD_LOG_ERR("process.c", 6532, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageSetConfigProcessJumpFlag(prmBuf[0]);
	if (ret < 0)
		PD_LOG_ERR("process.c", 6539, "pdLibIdStorageSetConfigProcessJumpFlag(), ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2301 */
int pdLibJigCmdGetConfigProcessJumpFlag(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 flag = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6565, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 6572, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetConfigProcessJumpFlag(&flag);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 6579, "pdLibIdStorageGetConfigProcessJumpFlag(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = flag;
	*prmLen = 1u;
	return ret;
}

int pdLibJigCmdUnsupported2F01(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	(void)prmBuf;
	PD_LOG_ERR("process.c", 6610, "unsupported cmd ret=0x%08x\n", PROC_ERR_UNSUPPORTED);
	if (prmLen != SCE_NULL)
		*prmLen = 0;
	return PROC_ERR_UNSUPPORTED;
}

/* 0x2F02 */
int pdLibJigCmdSetProductModeOff(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6632, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 6639, "Param size Error : %ld\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = sceSblPmMgrSetProductModeOffForUser();
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdFormatForShipmentOnly(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret, mcEmu;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6671, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 6678, "Param size Error : %ld\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibCommonFormatForShipment(1);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 6685, "pdLibCommonFormatForShipment() : 0x%08x\n", ret);
	} else {
		mcEmu = vshSysconIsMCEmuCapable();
		ret = mcEmu;
		if (mcEmu < 0) {
			PD_LOG_ERR("process.c", 6692, "vshSysconIsMCEmuCapable() : 0x%08x\n", mcEmu);
		} else if (mcEmu != 0) {
			ret = pdLibCommonFormatMCEmu();
			if (ret < 0) {
				PD_LOG_ERR("process.c", 6702, "pdLibCommonFormatMCEmu() : 0x%08x\n", ret);
			} else {
				ret = pdLibCommonValidationMCEmu(1);
				if (ret < 0)
					PD_LOG_ERR("process.c", 6708, "pdLibCommonValidationMCEmu() : 0x%08x\n", ret);
			}
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x2F04 */
int pdLibJigCmdSetSdModeOff(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6846, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 6853, "Param size Error : %ld\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSblPmMgrSetSdModeOff();
	*prmLen = 0;
	return ret;
}

/* 0x2F05 */
int pdLibJigCmdFormatForShipmentAndProductOff(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret, mcEmu;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6885, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 6892, "Param size Error : %ld\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibCommonFormatForShipment(1);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 6899, "pdLibCommonFormatForShipment() : 0x%08x\n", ret);
	} else {
		mcEmu = vshSysconIsMCEmuCapable();
		ret = mcEmu;
		if (mcEmu < 0) {
			PD_LOG_ERR("process.c", 6906, "vshSysconIsMCEmuCapable() : 0x%08x\n", mcEmu);
		} else {
			if (mcEmu != 0) {
				ret = pdLibCommonFormatMCEmu();
				if (ret < 0) {
					PD_LOG_ERR("process.c", 6916, "pdLibCommonFormatMCEmu() : 0x%08x\n", ret);
					*prmLen = 0;
					return ret;
				}
				ret = pdLibCommonValidationMCEmu(1);
				if (ret < 0) {
					PD_LOG_ERR("process.c", 6922, "pdLibCommonValidationMCEmu() : 0x%08x\n", ret);
					*prmLen = 0;
					return ret;
				}
			}
			ret = sceSblPmMgrSetProductModeOffForUser();
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x1018 */
int pdLibJigCmdReadIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt16 leafId;
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 6958, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 6965, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	leafId = read_le16(prmBuf);
	PD_LOG_DBG("process.c", 6973, "leafId : %04x\n", leafId);
	ret = pdLibIdStorageGetAreaData(leafId, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 6978, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, leaf, 512);
	*prmLen = 512u;
	return ret;
}

/* 0x202A */
int pdLibJigCmdInitIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	size_t i;
	int ret = SCE_OK;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7025, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7032, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	for (i = 0; i < sizeof(s_initLeafIds) / sizeof(s_initLeafIds[0]); ++i) {
		ret = pdLibIdStorageCreateLeaf(s_initLeafIds[i]);
		if (ret == PROC_ERR_LEAF_EXISTS) {
			ret = SCE_OK;
			continue;
		}
		if (ret < 0) {
			PD_LOG_ERR("process.c", 7046, "pdLibIdStorageCreateLeaf() : 0x%08x\n", ret);
			break;
		}
	}
	*prmLen = 0;
	return ret;
}

/* 0x2200 */
int pdLibJigCmdSysconLogStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7074, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7081, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSysconLogStart();
	if (ret < 0)
		PD_LOG_ERR("process.c", 7088, "vshSysconLogStart : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2201 */
int pdLibJigCmdSysconGetLogInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 info[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7115, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7122, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	memset(info, 0, sizeof(info));
	ret = vshSysconGetLogInfo(info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7129, "vshSysconGetLogInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, info, 4);
	*prmLen = 4u;
	return ret;
}

/* 0x2202 */
int pdLibJigCmdSysconLogStartWaiting(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 info[4];
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7163, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7170, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSysconLogStartWaiting();
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7177, "vshSysconLogStart : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memset(info, 0, sizeof(info));
	ret = vshSysconGetLogInfo(info);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7184, "vshSysconGetLogInfo : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	memcpy(prmBuf + 4, info, 4);
	*prmLen = 4u;
	return ret;
}

/* 0x2210 */
int pdLibJigCmdConfigstorageWrite(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 offset = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7217, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen > 0x400u) {
		PD_LOG_ERR("process.c", 7224, "invalid argument ret=0x%08x, len=%lu\n",
		           PROC_ERR_INVALID_ARG, (unsigned long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSysconBeginConfigstorageTransaction();
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7231, "vshSysconBeginConfigstorageTransaction : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	while (*prmLen != 0u) {
		SceUInt32 chunk = (*prmLen > 32u) ? 32u : *prmLen;
		ret = vshSysconLoadConfigstorageScript(offset, prmBuf + offset, chunk);
		if (ret < 0) {
			PD_LOG_ERR("process.c", 7244, "vshSysconLoadConfigstorageScript : 0x%08x\n", ret);
			*prmLen = 0;
			return ret;
		}
		offset += chunk;
		*prmLen -= chunk;
	}
	ret = vshSysconCommitConfigstorageTransaction();
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7255, "vshSysconCommitConfigstorageTransaction : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	ret = vshSysconEndConfigstorageTransaction();
	if (ret < 0)
		PD_LOG_ERR("process.c", 7262, "vshSysconEndConfigstorageTransaction : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x2211 */
int pdLibJigCmdConfigstorageVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 offset = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7288, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen > 0x400u || *prmLen == 0u) {
		if (*prmLen > 0x400u)
			PD_LOG_ERR("process.c", 7295, "invalid argument ret=0x%08x, len=%lu\n",
			           PROC_ERR_INVALID_ARG, (unsigned long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	while (*prmLen != 0u) {
		SceUInt32 chunk = (*prmLen > 32u) ? 32u : *prmLen;
		ret = vshSysconVerifyConfigstorageScript(offset, prmBuf + offset, chunk);
		if (ret < 0) {
			PD_LOG_ERR("process.c", 7308, "vshSysconVerifyConfigstorageScript : 0x%08x\n", ret);
			*prmLen = 0;
			return ret;
		}
		offset += chunk;
		*prmLen -= chunk;
	}
	*prmLen = 0;
	return SCE_OK;
}

/* 0x2212 */
int pdLibJigCmdConfigstorageWriteVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *copy;
	SceUInt32 len;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7339, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen > 0x400u) {
		PD_LOG_ERR("process.c", 7346, "invalid argument ret=0x%08x, len=%lu\n",
		           PROC_ERR_INVALID_ARG, (unsigned long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	copy = (SceUInt8 *)malloc(0x400u);
	if (copy == SCE_NULL) {
		PD_LOG_ERR("process.c", 7353, "Can't allocate memory\n");
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	memset(copy, 0, 0x400u);
	len = *prmLen;
	memcpy(copy, prmBuf, len);

	ret = pdLibJigCmdConfigstorageWrite(prmBuf, prmLen);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7365, "pdLibJigCmdConfigstorageWrite : 0x%08x\n", ret);
	} else {
		SceUInt32 vLen = len;
		ret = pdLibJigCmdConfigstorageVerify(copy, &vLen);
		if (ret < 0)
			PD_LOG_ERR("process.c", 7372, "pdLibJigCmdConfigstorageVerify() : 0x%08x\n", ret);
	}
	free(copy);
	*prmLen = 0;
	return ret;
}

/* 0x2220 */
int pdLibJigCmdGetManufacturesStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 status = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7405, "invalid argument ret=0x%08x\n", PROC_ERR_INVALID_ARG);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7412, "invalid argument\n");
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshSysconGetManufacturesStatusWrapper(&status);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7419, "vshSysconLogStart : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	PD_LOG_DBG("process.c", 7422, "ManuStatus : 0x%08x\n", status);
	write_le32(prmBuf + 4, status);
	*prmLen = 4u;
	return ret;
}

/* 0xF009 */
int pdLibJigCmdWriteIdStoragePartial(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	SceUInt16 leafId, offset, dataSize;
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7458, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen > 0x206u) {
		PD_LOG_ERR("process.c", 7466, "Parameter Size Error, size=%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	leafId   = read_le16(prmBuf + 0);
	offset   = read_le16(prmBuf + 2);
	dataSize = read_le16(prmBuf + 4);
	PD_LOG_DBG("process.c", 7474, "leafId : %04x\n", leafId);
	PD_LOG_DBG("process.c", 7479, "address : %04x\n", offset);
	PD_LOG_DBG("process.c", 7484, "data size : %04x\n", dataSize);

	if ((SceUInt32)offset + (SceUInt32)dataSize > 512u) {
		PD_LOG_ERR("process.c", 7487, "Parameter Size Error, size=0x%d\n\n", offset + dataSize);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetAreaData(leafId, leaf);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7495, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	if (dataSize != 0u)
		memcpy(leaf + offset, prmBuf + 6, dataSize);
	ret = pdLibIdStorageSetAreaData(leafId, leaf);
	if (ret < 0)
		PD_LOG_ERR("process.c", 7506, "pdLibIdStorageSetAreaData : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0xF00A */
int pdLibJigCmdCreateIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 leafId;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7532, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 7539, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	leafId = read_le16(prmBuf);
	PD_LOG_DBG("process.c", 7547, "leafId : %04x\n", leafId);
	ret = pdLibIdStorageCreateLeaf(leafId);
	if (ret == PROC_ERR_LEAF_EXISTS) {
		PD_LOG_DBG("process.c", 7553, "pdLibIdStorageCreateLeaf : 0x%08x\n", PROC_ERR_LEAF_EXISTS);
		ret = SCE_OK;
	}
	*prmLen = 0;
	return ret;
}

/* 0xF00B */
int pdLibJigCmdGetUpdaterErrorInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7582, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7589, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetUpdaterErrorInfo(prmBuf + 4, 64);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7597, "pdLibIdStorageGetUpdaterErrorInfo(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 64u;
	return ret;
}

/* 0xF00C */
int pdLibJigCmdGetUpdaterLogInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7623, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7630, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetUpdaterLogInfo(prmBuf + 4, 256);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7638, "pdLibIdStorageGetUpdaterErrorInfo(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 256u;
	return ret;
}

/* 0xF00F */
int pdLibJigCmdGetUpdaterDetailError(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7664, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7671, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibIdStorageGetUpdaterDetailError(prmBuf + 4, 64);
	if (ret < 0) {
		PD_LOG_ERR("process.c", 7679, "pdLibIdStorageGetUpdaterDetailError(), ret=0x%08x\n", ret);
		*prmLen = 0;
		return ret;
	}
	*prmLen = 64u;
	return ret;
}

/* 0xF010 */
int pdLibJigCmdDeleteIdStorageLeaf(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 leafId;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7706, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2u) {
		PD_LOG_ERR("process.c", 7713, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	leafId = read_le16(prmBuf);
	PD_LOG_DBG("process.c", 7721, "leafId : 0x%04x\n", leafId);
	if (leafId < 0x0100u || leafId > 0x011Cu) {
		PD_LOG_ERR("process.c", 7726, "Parameter is out of range! : 0x%04x\n", leafId);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = vshIdStorageDeleteLeaf(leafId);
	if (ret >= 0)
		ret = vshIdStorageFlush();
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdInvalidateMCEmu(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7763, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7770, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = pdLibCommonValidationMCEmu(0);
	if (ret < 0)
		PD_LOG_ERR("process.c", 7778, "pdLibCommonValidationMCEmu() : 0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

/* 0x1019 */
int pdLibJigCmdReadUtoken(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *buf;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7805, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("process.c", 7812, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	buf = (SceUInt8 *)malloc(2048);
	if (buf == SCE_NULL) {
		*prmLen = 0;
		return PROC_ERR_NO_MEMORY;
	}
	memset(buf, 0, 2048);
	ret = sceSblUtMgrReadUtoken(buf, 2048);
	if (ret == PROC_ERR_UTOKEN_EMPTY) {
		ret = SCE_OK;
	} else if (ret < 0) {
		PD_LOG_ERR("process.c", 7832, "get user token: %08x\n", ret);
		*prmLen = 0;
		free(buf);
		return ret;
	}
	memcpy(prmBuf + 4, buf, 2048);
	*prmLen = 2048u;
	free(buf);
	return ret;
}

/* 0x101A */
int pdLibJigCmdUpdateUtoken(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("process.c", 7867, "invalid argument\n");
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 2048u) {
		PD_LOG_ERR("process.c", 7874, "Parameter Size Error, size=0x%ld\n\n", (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}
	ret = sceSblUtMgrUpdateUtoken(prmBuf, 2048);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdGetKervResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return pdLibJigCmdGetNvsManufactureFlag(prmBuf, prmLen);
}
