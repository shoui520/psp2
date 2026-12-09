/*
 * NGP/kermit/src/lib/libpd/libpdmmcdev.c
 *
 * Factory eMMC / MMC device access library wrapping ScePdSdif syscalls:
 *   - CID/CSD/EXT_CSD readout, sector R/W, erase, GPIO reset
 *   - Toshiba / Samsung / SanDisk eMMC vendor health & firmware update cmds
 */

#include "libpd.h"

#define PD_MMC_INFO_SIZE       0x398u
#define PD_MMC_ERR_UNSUPPORTED ((int)0x80EE6001)
#define PD_MMC_ERR_VENDOR_CHK  ((int)0x80320013)

int pdLibSdifDevInit(int slot);

static SceUInt8 s_mmcInfoBuf[2][PD_MMC_INFO_SIZE];

int pdLibMmcDevGetInfo(int slot, void *outInfo)
{
	SceUInt8 *slotBuf = s_mmcInfoBuf[slot & 1];
	int ret = ScePdSdif_56C48847(slot, slotBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 225, "ret = 0x%08X\n", ret);
	else if (outInfo != SCE_NULL)
		memcpy(outInfo, slotBuf, PD_MMC_INFO_SIZE);
	return ret;
}

int pdLibMmcDevGetManufacturerId(int slot, SceUInt8 *outMid)
{
	SceUInt8 *slotBuf = s_mmcInfoBuf[slot & 1];
	int ret = ScePdSdif_56C48847(slot, slotBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 245, "ret = 0x%08X\n", ret);
	else if (outMid != SCE_NULL)
		*outMid = slotBuf[31];
	return ret;
}

int pdLibMmcDevOpen(int slot)
{
	int ret = ScePdSdif_52369B35(slot, s_mmcInfoBuf[slot & 1]);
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

int pdLibMmcDevReadBytes(int slot, SceUInt32 sector, void *buf, SceUInt32 byteLen)
{
	int ret = ScePdSdif_AFC6971F(slot, sector, buf, byteLen / 512u);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 365, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibMmcDevWriteBytes(int slot, SceUInt32 sector, const void *buf, SceUInt32 byteLen)
{
	int ret = ScePdSdif_04589B93(slot, sector, buf, byteLen / 512u);
	if (ret < 0)
		PD_LOG_ERR("libpdmmcdev.c", 384, "ret = 0x%08X\n", ret);
	return ret;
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
	ret = pdLibMmcDevGetInfo(slot, outInfo);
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
	SceUInt8 cid[16];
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

int pdLibMmcDevGetExtCsd(int slot, void *extCsd)
{
	SceUInt8 *slotBuf = s_mmcInfoBuf[slot & 1];
	int ret;

	if (extCsd == SCE_NULL) {
		PD_LOG_ERR("libpdmmcdev.c", 540, "ext_csd is NULL\n");
		return SCE_PD_ERROR_INVALID_ARG;
	}
	memset(extCsd, 0, 0x200u);
	ret = ScePdSdif_56C48847(slot, slotBuf);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 549, "ret = 0x%08X\n", ret);
		return ret;
	}
	memcpy(extCsd, slotBuf + 48, 0x200u);
	return ret;
}

int pdLibMmcDevEraseRange(int slot, SceUInt32 startSector, SceUInt32 endSector)
{
	int ret = ScePdSdif_F20B3BBE(slot, startSector);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 1100, "scePdMmcEraseGroupStart(), ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdSdif_0914C338(slot, endSector);
	if (ret < 0) {
		PD_LOG_ERR("libpdmmcdev.c", 1106, "scePdMmcEraseGroupEnd(), ret=0x%x\n", ret);
		return ret;
	}
	return ScePdSdif_CB487893(slot, 0);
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
	SceUInt8 info[PD_MMC_INFO_SIZE];
	int ret = pdLibMmcDevGetInfo(0, info);
	if (ret < 0 || cidBuf == SCE_NULL)
		return ret;
	memcpy(cidBuf, info + 16, size < 16 ? size : 16);
	return SCE_OK;
}

int pdLibMmcGetCsd(void *csdBuf, SceSize size)
{
	SceUInt8 info[PD_MMC_INFO_SIZE];
	int ret = pdLibMmcDevGetInfo(0, info);
	if (ret < 0 || csdBuf == SCE_NULL)
		return ret;
	memcpy(csdBuf, info + 32, size < 16 ? size : 16);
	return SCE_OK;
}

int pdLibMmcGetExtCsd(void *extCsdBuf, SceSize size)
{
	SceUInt8 tmp[0x200];
	int ret = pdLibMmcDevGetExtCsd(0, tmp);
	if (ret < 0 || extCsdBuf == SCE_NULL)
		return ret;
	memcpy(extCsdBuf, tmp, size < sizeof(tmp) ? size : sizeof(tmp));
	return SCE_OK;
}

int pdLibMmcReadSector(SceUInt32 sector, SceUInt32 count, void *buf)
{
	return pdLibMmcDevReadBytes(0, sector, buf, count * 512u);
}

int pdLibMmcWriteSector(SceUInt32 sector, SceUInt32 count, const void *buf)
{
	return pdLibMmcDevWriteBytes(0, sector, buf, count * 512u);
}
