/*
 * NGP/kermit/src/lib/libpd/libpdsddev.c
 *
 * Factory SD / GameCard / MemoryCard SDIF device wrapper over ScePdSdif.
 */

#include "libpd.h"

#define PD_SD_INFO_SIZE 0xC0u

int pdLibSdifDevInit(int slot);

static SceUInt8 s_sdInfoBuf[PD_SD_INFO_SIZE];

int pdLibSdDevGetInfo(void *outInfo)
{
	int ret = ScePdSdif_58D94D9F(s_sdInfoBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 36, "ret = 0x%08X\n", ret);
	else if (outInfo != SCE_NULL)
		memcpy(outInfo, s_sdInfoBuf, PD_SD_INFO_SIZE);
	return ret;
}

int pdLibSdDevGetCapacity(void)
{
	int ret = ScePdSdif_58D94D9F(s_sdInfoBuf);
	if (ret < 0) {
		PD_LOG_ERR("libpdsddev.c", 56, "ret = 0x%08X\n", ret);
		return ret;
	}
	SceUInt32 cap = 0;
	memcpy(&cap, s_sdInfoBuf + 8, sizeof(cap));
	return (int)cap;
}

int pdLibSdDevOpen(void)
{
	int ret = ScePdSdif_FBD8922F(s_sdInfoBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 73, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdDevGetStatus(void *status)
{
	int ret = ScePdSdif_20F1A55A(status);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 91, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdDevReadBytes(SceUInt32 sector, void *buf, SceUInt32 byteLen)
{
	int ret = ScePdSdif_DA2CDB09(sector, buf, byteLen / 512u);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 111, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdDevWriteBytes(SceUInt32 sector, const void *buf, SceUInt32 byteLen)
{
	int ret = ScePdSdif_BF7776ED(sector, buf, byteLen / 512u);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 130, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdDevInitAndGetInfo(int flags, void *outInfo)
{
	int ret;
	(void)flags;

	ret = pdLibSdifDevInit(1);
	if (ret < 0) {
		PD_LOG_ERR("libpdsddev.c", 149, "ret = 0x%08X\n", ret);
		return ret;
	}
	ret = pdLibSdDevGetInfo(outInfo);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 156, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdDevClose(void)
{
	int ret = ScePdSdif_2F3B53F5(1);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 175, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdDevIdentify(void)
{
	SceUInt8 cid[16];
	SceUInt8 rca[2];
	int ret;

	ret = ScePdSdif_385D5E19();
	if (ret < 0) {
		PD_LOG_ERR("libpdsddev.c", 195, "ret = 0x%08X\n", ret);
		return ret;
	}
	ret = ScePdSdif_AA6D5C81();
	if (ret < 0) {
		PD_LOG_ERR("libpdsddev.c", 201, "ret = 0x%08X\n", ret);
		return ret;
	}
	ret = ScePdSdif_79C206B3(cid);
	if (ret < 0) {
		PD_LOG_ERR("libpdsddev.c", 207, "ret = 0x%08X\n", ret);
		return ret;
	}
	PD_LOG_DBG("libpdsddev.c", 216,
	           "CID: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X\n",
	           cid[0], cid[1], cid[2],  cid[3],  cid[4],  cid[5],  cid[6],  cid[7],
	           cid[8], cid[9], cid[10], cid[11], cid[12], cid[13], cid[14], cid[15]);

	ret = ScePdSdif_315477BC(rca);
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 220, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdCheckInsert(int slot, int *inserted)
{
	int state = (slot == 0) ? vshMemoryCardGetCardInsertState()
	                        : vshRemovableMemoryGetCardInsertState();
	if (inserted != SCE_NULL)
		*inserted = (state > 0) ? 1 : 0;
	return (state < 0) ? state : SCE_OK;
}

int pdLibSdReadSector(int slot, SceUInt32 sector, SceUInt32 count, void *buf)
{
	(void)slot;
	return pdLibSdDevReadBytes(sector, buf, count * 512u);
}

int pdLibSdDevGetWriteProtect(void)
{
	int ret = ScePdSdif_A235F4C9();
	if (ret < 0)
		PD_LOG_ERR("libpdsddev.c", 258, "ret = 0x%08X\n", ret);
	return ret;
}

int pdLibSdWriteSector(int slot, SceUInt32 sector, SceUInt32 count, const void *buf)
{
	(void)slot;
	return pdLibSdDevWriteBytes(sector, buf, count * 512u);
}
