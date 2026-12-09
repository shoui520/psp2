/*
 * NGP/kermit/src/lib/libpd/libpdmmcdev.c
 *
 * eMMC / MMC device access layer wrapping ScePdSdif:
 * card info, CID/CSD/EXT_CSD, sector R/W, erase, device health,
 * and Toshiba / Samsung / SanDisk vendor SMART, FW version, and FW update.
 */

#include "libpd.h"

#define MMC_CARD_INFO_SIZE       0x398u
#define MMC_MAX_SLOTS            4
#define MMC_ERR_INVALID_ARG      ((int)0x80010016)
#define MMC_ERR_TSB_MISMATCH     ((int)0x80320013)
#define MMC_ERR_UNKNOWN_VENDOR   ((int)0x80EE6001)

static SceUInt8 s_mmcCardCache[MMC_MAX_SLOTS][MMC_CARD_INFO_SIZE];

static const SceUInt8 s_tsbFwUpdateCmd[512] = {
	[0] = 0x01,
	[4] = 0xCA, [5] = 0xDC, [6] = 0x6C, [7] = 0xEA,
	[32] = 0x01, [33] = 0xB4, [34] = 0x01, [35] = 0x01
};

static SceUInt8 s_tsbInfoCmd[512] = {
	[0] = 0x06,
	[4] = 0x56, [5] = 0x1C, [6] = 0xDB, [7] = 0xA0,
	[8] = 0x01, [9] = 0x01, [10] = 0x01
};

static const SceUInt8 s_tsbSmartCmd[512] = {
	[4] = 0xF9, [5] = 0x04, [6] = 0x86, [7] = 0xCF
};

static const SceUInt8 s_tsbVerCmd[512] = {
	[0] = 0x09,
	[4] = 0x7B, [5] = 0x66, [6] = 0x2B, [7] = 0xF5
};

static SceUInt8 s_sanVerCmd[512] = {
	[0] = 0x10, [1] = 0x06, [2] = 0x01,
	[11] = 0xAA, [12] = 0xA9, [13] = 0x87, [14] = 0x74,
	[15] = 0x3C, [16] = 0x71, [17] = 0xFB, [18] = 0xD4
};

int pdLibSdifDevInit(int slot);

int pdLibMmcDevGetCard(int slot, void *outCardInfo)
{
	SceUInt8 *cache = s_mmcCardCache[slot & 3];
	int ret = ScePdSdif_56C48847(slot, cache);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 225, "ret = 0x%08X\n", ret);
	else if (outCardInfo != SCE_NULL)
		memcpy(outCardInfo, cache, MMC_CARD_INFO_SIZE);
	return ret;
}

int pdLibMmcDevGetInfo(int slot, void *outInfo)
{
	return pdLibMmcDevGetCard(slot, outInfo);
}

int pdLibMmcDevGetVendorID(int slot, SceUInt8 *outVid)
{
	SceUInt8 *cache = s_mmcCardCache[slot & 3];
	int ret = ScePdSdif_56C48847(slot, cache);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 245, "ret = 0x%08X\n", ret);
	else if (outVid != SCE_NULL)
		*outVid = cache[31];
	return ret;
}

int pdLibMmcDevGetManufacturerId(int slot, SceUInt8 *outMid)
{
	return pdLibMmcDevGetVendorID(slot, outMid);
}

int pdLibMmcDevOpen(int slot)
{
	int ret = ScePdSdif_52369B35(slot, s_mmcCardCache[slot & 3]);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 328, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevGetStatus(int slot, void *status)
{
	int ret = ScePdSdif_0E8AF752(slot, status);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 346, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevReadSector(int slot, SceUInt32 sector, void *buf, SceSize size)
{
	int ret = ScePdSdif_AFC6971F(slot, sector, buf, (int)(size / 512u));
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 365, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevReadBytes(int slot, SceUInt32 sector, void *buf, SceUInt32 byteLen)
{
	return pdLibMmcDevReadSector(slot, sector, buf, byteLen);
}

int pdLibMmcDevWriteSector(int slot, SceUInt32 sector, const void *buf, SceSize size)
{
	int ret = ScePdSdif_04589B93(slot, sector, buf, (int)(size / 512u));
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 384, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevWriteBytes(int slot, SceUInt32 sector, const void *buf, SceUInt32 byteLen)
{
	return pdLibMmcDevWriteSector(slot, sector, buf, byteLen);
}

int pdLibMmcDevInitAndGetInfo(int slot, int flags, void *outInfo)
{
	int ret;
	(void)flags;

	ret = pdLibSdifDevInit(slot);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 403, "ret = 0x%08X\n", ret);
		return ret;
	}
	ret = pdLibMmcDevGetCard(slot, outInfo);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 410, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevClose(int slot)
{
	int ret = ScePdSdif_2F3B53F5(slot);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 431, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevIdentify(int slot)
{
	SceUInt8 cid[20];
	int ret;

	ret = ScePdSdif_47DBC4A1(slot);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 450, "ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_D97F609F(slot, cid);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 456, "ret=0x%x\n", ret);
		return ret;
	}
	PD_LOG_DBG("libpdmmcdev.c", 465,
	           "CID: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n",
	           cid[15], cid[14], cid[13], cid[12], cid[11], cid[10], cid[9], cid[8],
	           cid[7],  cid[6],  cid[5],  cid[4],  cid[3],  cid[2],  cid[1], cid[0]);
	ret = ScePdSdif_09894FB6(slot);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 469, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevSetBusWidth(int slot, int width)
{
	int ret = ScePdSdif_DE3EC647(slot, width);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 487, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevSelectCard(int slot, int select)
{
	int ret = ScePdSdif_73769427(slot, select);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 505, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevSwitchBus(int slot, int mode)
{
	int ret = ScePdSdif_BE4642EF(slot, mode);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 523, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevGetExtCsd(int slot, void *extCsd)
{
	SceUInt8 *cache = s_mmcCardCache[slot & 3];
	int ret;

	if (extCsd == SCE_NULL) {
		PD_LOG_ERR("libpdmmcdev.c", 540, "ext_csd is NULL\n");
		return MMC_ERR_INVALID_ARG;
	}
	memset(extCsd, 0, 512);
	ret = pdLibMmcDevGetCard(slot, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 549, "ret = 0x%08X\n", ret);
		return ret;
	}
	memcpy(extCsd, cache + 48, 512);
	return ret;
}

int pdLibMmcDevGetDeviceHealth(void *outHealth, int slot)
{
	SceUInt8 *dst = (SceUInt8 *)outHealth;
	SceUInt8 *cache = s_mmcCardCache[slot & 3];
	int ret;

	ret = pdLibMmcDevGetCard(slot, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 576, "ret = 0x%08X\n", ret);
		return ret;
	}
	dst[0] = cache[135];
	dst[1] = cache[142];
	dst[2] = cache[315];
	dst[3] = cache[316];
	dst[4] = cache[317];
	return ret;
}

int pdLibMmcDevSanGetSmart(int slot, void *outBuf)
{
	int ret = ScePdSdif_73C95E51(slot, outBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 599, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevTsbGetVersionRaw(int slot, void *outBuf)
{
	int ret = ScePdSdif_10DABA22(slot, s_tsbVerCmd, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 618, "ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_10DABA22(slot, outBuf, 1);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 625, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevTsbFirmUpdate(int slot, const void *fwBuf, SceSize size)
{
	int blocks = (int)(size / 512u);
	int ret;

	ret = ScePdSdif_56C48847(slot, s_mmcCardCache[slot & 3]);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 644, "ret = 0x%08X\n", ret);
		return ret;
	}
	ret = ScePdSdif_AA236063(slot, blocks);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 651, "[Error] %s:%d %08x\n", "pdLibMmcDevTsbFirmUpdate", 651, ret);
		return ret;
	}
	ret = ScePdSdif_10DABA22(slot, s_tsbFwUpdateCmd, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 658, "ret=0x%x\n", ret);
		return ret;
	}
	ret = pdLibMmcDevWriteSector(slot, 0, fwBuf, size);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 665, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevTsbGetVersion(int slot, SceUInt8 *outVer)
{
	SceUInt8 *buf = (SceUInt8 *)malloc(512);
	int ret;

	if (buf == SCE_NULL)
		return MMC_ERR_INVALID_ARG;
	ret = pdLibMmcDevTsbGetVersionRaw(slot, buf);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 688, "ret=0x%x\n", ret);
	else
		*outVer = buf[8];
	free(buf);
	return ret;
}

int pdLibMmcDevTsbGetSmart(int slot, void *outBuf)
{
	int ret = ScePdSdif_10DABA22(slot, s_tsbSmartCmd, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 712, "ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_10DABA22(slot, outBuf, 1);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 719, "ret=0x%x\n", ret);
	return ret;
}

int pdLibMmcDevTsbGetInfo(int slot, int type, void *outBuf)
{
	int ret;

	if (type < 1 || type > 3) {
		PD_LOG_ERR("libpdmmcdev.c", 739, "ret=0x%x\n", MMC_ERR_INVALID_ARG);
		return MMC_ERR_INVALID_ARG;
	}
	if (outBuf == SCE_NULL) {
		PD_LOG_ERR("libpdmmcdev.c", 743, "ret=0x%x\n", MMC_ERR_INVALID_ARG);
		return MMC_ERR_INVALID_ARG;
	}
	s_tsbInfoCmd[9] = (SceUInt8)type;
	ret = ScePdSdif_10DABA22(slot, s_tsbInfoCmd, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 753, "ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_10DABA22(slot, outBuf, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 760, "ret=0x%x\n", ret);
		return ret;
	}
	if (((const SceUInt8 *)outBuf)[9] != (SceUInt8)type) {
		PD_LOG_ERR("libpdmmcdev.c", 767, "ret=0x%x\n", MMC_ERR_TSB_MISMATCH);
		return MMC_ERR_TSB_MISMATCH;
	}
	return ret;
}

int pdLibMmcDevSamGetCid(int slot, SceUInt8 cid[16])
{
	int ret;

	if ((ret = ScePdSdif_1E050AB0(slot, (int)0xEFAC62ECu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 786, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, 0x10210003)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 793, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_F20B3BBE(slot, 0x0004FFAC)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 800, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_0914C338(slot, 0)) < 0)               { PD_LOG_ERR("libpdmmcdev.c", 807, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_CB487893(slot, 0)) < 0)               { PD_LOG_ERR("libpdmmcdev.c", 814, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_73769427(slot, 0)) < 0)               { PD_LOG_ERR("libpdmmcdev.c", 821, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_E570AE3B(slot, cid)) < 0)             { PD_LOG_ERR("libpdmmcdev.c", 828, "ret=0x%x\n", ret); return ret; }

	PD_LOG_DBG("libpdmmcdev.c", 837,
	           "CID: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n",
	           cid[15], cid[14], cid[13], cid[12], cid[11], cid[10], cid[9], cid[8],
	           cid[7],  cid[6],  cid[5],  cid[4],  cid[3],  cid[2],  cid[1], cid[0]);

	if ((ret = ScePdSdif_73769427(slot, 1)) < 0)               { PD_LOG_ERR("libpdmmcdev.c", 842, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, (int)0xEFAC62ECu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 849, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, 0x00DECCEE)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 856, "ret=0x%x\n", ret); return ret; }
	return ret;
}

int pdLibMmcDevSamGetVersion(int slot, SceUInt8 outVer[4])
{
	SceUInt8 cid[16];
	int ret = pdLibMmcDevSamGetCid(slot, cid);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 878, "ret = 0x%08X\n", ret);
		return ret;
	}
	outVer[0] = cid[7];
	outVer[1] = cid[6];
	outVer[2] = cid[5];
	outVer[3] = cid[4];
	return ret;
}

int pdLibMmcDevSamGetVersion2(int slot, SceUInt8 outVer[6], SceUInt8 *outRev)
{
	SceUInt8 *cache = s_mmcCardCache[slot & 3];
	int ret = ScePdSdif_56C48847(slot, cache);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 914, "ret = 0x%08X\n", ret);
		return ret;
	}
	if (outRev != SCE_NULL)
		*outRev = cache[22];
	outVer[0] = cache[28];
	outVer[1] = cache[27];
	outVer[2] = cache[26];
	outVer[3] = cache[25];
	outVer[4] = cache[24];
	outVer[5] = cache[23];
	return ret;
}

int pdLibMmcDevSamGetSmart(int slot, void *outBuf)
{
	int ret;

	if ((ret = ScePdSdif_1E050AB0(slot, (int)0xEFAC62ECu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 944, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, 0x006205E7)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 951, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, (int)0xEFAC62ECu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 961, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, 0x0000CCEE)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 968, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_10DABA22(slot, outBuf, 1)) < 0)       { PD_LOG_ERR("libpdmmcdev.c", 975, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, (int)0xEFAC62ECu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 985, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_1E050AB0(slot, 0x00DECCEE)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 992, "ret=0x%x\n", ret); return ret; }
	return ret;
}

int pdLibMmcDevSamFirmUpdate(int slot, const void *fwBuf, SceSize size)
{
	int ret;

	if ((ret = ScePdSdif_B3FBAD27(slot, (int)0xEFAC60FCu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 1011, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_B3FBAD27(slot, (int)0xCBAC1160u)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 1018, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_F20B3BBE(slot, 0)) < 0)                { PD_LOG_ERR("libpdmmcdev.c", 1025, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_0914C338(slot, 0)) < 0)                { PD_LOG_ERR("libpdmmcdev.c", 1032, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_CB487893(slot, 0)) < 0)                { PD_LOG_ERR("libpdmmcdev.c", 1039, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_AA236063(slot, 256)) < 0)              { PD_LOG_ERR("libpdmmcdev.c", 1046, "ret=0x%x\n", ret); return ret; }
	if ((ret = pdLibMmcDevWriteSector(slot, 0, fwBuf, size)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 1053, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_3171D492(slot, 250)) < 0)              { PD_LOG_ERR("libpdmmcdev.c", 1060, "ret=0x%x\n", ret); return ret; }
	if ((ret = pdLibMmcDevOpen(slot)) < 0)                      { PD_LOG_ERR("libpdmmcdev.c", 1067, "ret=0x%x\n", ret); return ret; }
	return ret;
}

int pdLibMmcDevEraseRange(int slot, SceUInt32 startSector, SceUInt32 endSector, SceUInt32 flags)
{
	int ret;

	ret = ScePdSdif_F20B3BBE(slot, startSector);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 1085, "scePdMmcEraseGroupStart(), ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_0914C338(slot, endSector);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 1092, "scePdMmcEraseGroupEnd(), ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_CB487893(slot, flags);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 1099, "scePdMmcEraseGroupEnd(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibMmcDevSanFirmUpdate(int slot, const void *fwBuf, SceSize size)
{
	int ret;

	if ((ret = ScePdSdif_B3FBAD27(slot, (int)0xEFAC60FCu)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 1118, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_B3FBAD27(slot, 0x1BFC4860)) < 0)      { PD_LOG_ERR("libpdmmcdev.c", 1125, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_AA236063(slot, 256)) < 0)             { PD_LOG_ERR("libpdmmcdev.c", 1132, "ret=0x%x\n", ret); return ret; }
	if ((ret = pdLibMmcDevWriteSector(slot, 0, fwBuf, size)) < 0) { PD_LOG_ERR("libpdmmcdev.c", 1139, "ret=0x%x\n", ret); return ret; }
	if ((ret = ScePdSdif_3171D492(slot, 250)) < 0)             { PD_LOG_ERR("libpdmmcdev.c", 1146, "ret=0x%x\n", ret); return ret; }
	if ((ret = pdLibMmcDevOpen(slot)) < 0)                     { PD_LOG_ERR("libpdmmcdev.c", 1153, "ret=0x%x\n", ret); return ret; }
	return ret;
}

int pdLibMmcDevSanGetVersion(int slot, SceUInt8 outVer[6])
{
	int ret;

	if (outVer == SCE_NULL)
		return MMC_ERR_INVALID_ARG;

	if (((SceUInt32)ScePdPower_0C1BD4E1() & 0x00FD0000u) == 0x00800000u) {
		SceUInt8 cardInfo[MMC_CARD_INFO_SIZE];
		ret = pdLibMmcDevInitAndGetInfo(slot, 0, cardInfo);
		if (ret < 0) {
			PD_LOG_ERR("libpdmmcdev.c", 1185, "[Error] %s:%d %08x\n", "pdLibMmcDevSanGetVersion", 1185, ret);
			return ret;
		}
		memcpy(outVer, cardInfo + 121, 6);
		return ret;
	}

	{
		SceUInt8 *buf = (SceUInt8 *)malloc(512);
		static const SceUInt8 s_cmds[4] = { 0x80u, 0x40u, 0x20u, 0x10u };
		int step;

		if (buf == SCE_NULL)
			return MMC_ERR_INVALID_ARG;
		for (step = 0; step < 4; ++step) {
			s_sanVerCmd[3] = s_cmds[step];
			ret = ScePdSdif_E025713D(slot, s_sanVerCmd);
			if (ret < 0) {
				PD_LOG_ERR("libpdmmcdev.c", 1208 + step * 20, "[Error] %s:%d %08x\n",
				           "pdLibMmcDevSanGetVersion", 1208 + step * 20, ret);
				break;
			}
			ret = ScePdSdif_E6442E37(slot, buf);
			if (ret < 0) {
				PD_LOG_ERR("libpdmmcdev.c", 1215 + step * 20, "[Error] %s:%d %08x\n",
				           "pdLibMmcDevSanGetVersion", 1215 + step * 20, ret);
				break;
			}
			if (step == 0) { outVer[0] = buf[32]; outVer[1] = buf[33]; }
			else if (step == 1) { outVer[2] = buf[32]; }
			else if (step == 2) { outVer[3] = buf[32]; outVer[4] = buf[33]; }
			else { outVer[5] = buf[32]; }
		}
		free(buf);
		return ret;
	}
}

int pdLibMmcDevGetVersion(int slot, void *outVer6)
{
	SceUInt8 *dst = (SceUInt8 *)outVer6;
	SceUInt8 vid = 0;
	int ret;

	if (dst == SCE_NULL)
		return MMC_ERR_INVALID_ARG;
	memset(dst, 0, 6);
	if (pdLibMmcDevGetVendorID(slot, &vid) < 0)
		return MMC_ERR_UNKNOWN_VENDOR;

	switch (vid) {
	case 0x11: return pdLibMmcDevTsbGetVersion(slot, dst);
	case 0x15: return pdLibMmcDevSamGetVersion(slot, dst);
	case 0x45: return pdLibMmcDevSanGetVersion(slot, dst);
	default:   return MMC_ERR_UNKNOWN_VENDOR;
	}
}

int pdLibMmcDevGetVersion2(int slot, void *outVer6, SceUInt8 *outRev)
{
	SceUInt8 *dst = (SceUInt8 *)outVer6;
	SceUInt8 vid = 0;

	if (dst == SCE_NULL)
		return MMC_ERR_INVALID_ARG;
	memset(dst, 0, 6);
	if (pdLibMmcDevGetVendorID(slot, &vid) < 0)
		return MMC_ERR_UNKNOWN_VENDOR;

	switch (vid) {
	case 0x11: return pdLibMmcDevTsbGetVersion(slot, dst);
	case 0x15: return pdLibMmcDevSamGetVersion2(slot, dst, outRev);
	case 0x45: return pdLibMmcDevSanGetVersion(slot, dst);
	default:   return MMC_ERR_UNKNOWN_VENDOR;
	}
}

int pdLibMmcDevGetExtCsdDirect(int slot, void *outExtCsd)
{
	SceUInt8 *cache = s_mmcCardCache[slot & 3];
	int ret;

	if (outExtCsd == SCE_NULL)
		return MMC_ERR_INVALID_ARG;
	ret = pdLibMmcDevGetCard(slot, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 1303, "ret = 0x%08X\n", ret);
		return ret;
	}
	memcpy(outExtCsd, cache + 48, 512);
	return ret;
}

int pdLibMmcDevWaitReady(int slot)
{
	SceUInt8 status[4];
	int ret = ScePdSdif_15D39D8C(slot);
	if (ret >= 0)
		ret = pdLibMmcDevGetStatus(slot, status);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 1330, "[Error] %s:%d %08x\n", "pdLibMmcDevWaitReady", 1330, ret);
	return ret;
}

int pdLibMmcGpioReset(void)
{
	int ret = ScePdSdif_156D35E1();
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 1351, "scePdMmcGpioReset(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibMmcGetCid(void *cidBuf, SceSize size)
{
	SceUInt8 info[MMC_CARD_INFO_SIZE];
	int ret = pdLibMmcDevGetCard(0, info);
	if (ret < 0)
		return ret;
	memcpy(cidBuf, info + 16, size < 16 ? size : 16);
	return SCE_OK;
}

int pdLibMmcGetCsd(void *csdBuf, SceSize size)
{
	SceUInt8 info[MMC_CARD_INFO_SIZE];
	int ret = pdLibMmcDevGetCard(0, info);
	if (ret < 0)
		return ret;
	memcpy(csdBuf, info + 32, size < 16 ? size : 16);
	return SCE_OK;
}

int pdLibMmcGetExtCsd(void *extCsdBuf, SceSize size)
{
	SceUInt8 ext[512];
	int ret = pdLibMmcDevGetExtCsd(0, ext);
	if (ret < 0)
		return ret;
	memcpy(extCsdBuf, ext, size < 512 ? size : 512);
	return SCE_OK;
}

int pdLibMmcReadSector(SceUInt32 sector, SceUInt32 count, void *buf)
{
	return pdLibMmcDevReadSector(0, sector, buf, count * 512u);
}

int pdLibMmcWriteSector(SceUInt32 sector, SceUInt32 count, const void *buf)
{
	return pdLibMmcDevWriteSector(0, sector, buf, count * 512u);
}
