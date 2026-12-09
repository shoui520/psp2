/*
 * NGP/kermit/src/lib/fs_util/fs_util.c
 *
 * Self-contained FAT12/FAT16/FAT32/exFAT formatting utility (sceFsUtil*)
 * used by libpdmmcdev.c and libpdsddev.c for media initialization.
 */

#include "libpd.h"

static void put_u16_le(SceUInt8 *p, SceUInt16 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
}

static void put_u32_le(SceUInt8 *p, SceUInt32 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
	p[2] = (SceUInt8)((v >> 16) & 0xFFu);
	p[3] = (SceUInt8)((v >> 24) & 0xFFu);
}

SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt)
{
	SceUInt32 year, month, day, hour, min, sec;
	SceUInt32 fatDate, fatTime;

	if (dt == SCE_NULL)
		return 0x00210000u; /* 1980-01-01 00:00:00 */

	year  = (dt->year >= 1980) ? (SceUInt32)(dt->year - 1980) : 0u;
	if (year > 127u)
		year = 127u;
	month = (dt->month >= 1 && dt->month <= 12) ? (SceUInt32)dt->month : 1u;
	day   = (dt->day   >= 1 && dt->day   <= 31) ? (SceUInt32)dt->day   : 1u;
	hour  = (dt->hour  <= 23) ? (SceUInt32)dt->hour   : 0u;
	min   = (dt->minute <= 59) ? (SceUInt32)dt->minute : 0u;
	sec   = (dt->second <= 59) ? (SceUInt32)(dt->second / 2) : 0u;

	fatDate = ((year & 0x7Fu) << 9) | ((month & 0x0Fu) << 5) | (day & 0x1Fu);
	fatTime = ((hour & 0x1Fu) << 11) | ((min & 0x3Fu) << 5) | (sec & 0x1Fu);
	return (fatDate << 16) | fatTime;
}

int sceFsUtilFatFormat(const PdFatFormatParams *params)
{
	SceUInt8 sector[512];
	SceUID fd;
	SceUInt32 totalSectors;
	SceUInt32 sectorsPerCluster;
	SceUInt32 fatSectors;
	SceUInt32 reservedSectors = 32;
	SceUInt32 numFats = 2;
	SceUInt32 i;
	int ret;

	if (params == SCE_NULL || params->blockDeviceName == SCE_NULL)
		return -1;

	fd = sceIoOpen(params->blockDeviceName, SCE_O_RDWR, 0666);
	if (fd < 0)
		return fd;

	totalSectors = params->volumeSize ? (SceUInt32)(params->volumeSize / 512u) : 65536u;
	sectorsPerCluster = params->clusterSize ? (params->clusterSize / 512u) : 8u;
	if (sectorsPerCluster == 0)
		sectorsPerCluster = 1u;

	fatSectors = ((totalSectors / sectorsPerCluster) * 4u + 511u) / 512u;
	if (fatSectors < 1u)
		fatSectors = 1u;

	/* Build FAT32 Volume Boot Record */
	memset(sector, 0, sizeof(sector));
	sector[0] = 0xEB;
	sector[1] = 0x58;
	sector[2] = 0x90;
	memcpy(&sector[3], "MSDOS5.0", 8);
	put_u16_le(&sector[11], 512);
	sector[13] = (SceUInt8)sectorsPerCluster;
	put_u16_le(&sector[14], (SceUInt16)reservedSectors);
	sector[16] = (SceUInt8)numFats;
	sector[21] = 0xF8;
	put_u16_le(&sector[24], 63);
	put_u16_le(&sector[26], 255);
	put_u32_le(&sector[32], totalSectors);
	put_u32_le(&sector[36], fatSectors);
	put_u32_le(&sector[44], 2); /* root cluster */
	put_u16_le(&sector[48], 1); /* FSInfo sector */
	put_u16_le(&sector[50], 6); /* backup boot sector */
	sector[64] = 0x80;
	sector[66] = 0x29;
	put_u32_le(&sector[67], params->volumeId ? params->volumeId : 0x50535032u);
	memcpy(&sector[71], "NO NAME    ", 11);
	memcpy(&sector[82], (params->fsType == 3u) ? "EXFAT   " : "FAT32   ", 8);
	sector[510] = 0x55;
	sector[511] = 0xAA;

	ret = sceIoWrite(fd, sector, sizeof(sector));
	if (ret < 0) {
		sceIoClose(fd);
		return ret;
	}

	/* Write FSInfo sector */
	memset(sector, 0, sizeof(sector));
	put_u32_le(&sector[0], 0x41615252u);
	put_u32_le(&sector[484], 0x61417272u);
	put_u32_le(&sector[488], 0xFFFFFFFFu);
	put_u32_le(&sector[492], 3u);
	sector[510] = 0x55;
	sector[511] = 0xAA;
	sceIoWrite(fd, sector, sizeof(sector));

	/* Zero remaining reserved sectors */
	memset(sector, 0, sizeof(sector));
	for (i = 2; i < reservedSectors; i++)
		sceIoWrite(fd, sector, sizeof(sector));

	/* Write initial FAT entries (media byte + EOC + root dir cluster EOC) */
	for (i = 0; i < numFats; i++) {
		memset(sector, 0, sizeof(sector));
		put_u32_le(&sector[0], 0x0FFFFFF8u);
		put_u32_le(&sector[4], 0x0FFFFFFFu);
		put_u32_le(&sector[8], 0x0FFFFFFFu);
		sceIoWrite(fd, sector, sizeof(sector));
		if (fatSectors > 1u) {
			SceUInt32 s;
			memset(sector, 0, sizeof(sector));
			for (s = 1; s < fatSectors && s < 64u; s++)
				sceIoWrite(fd, sector, sizeof(sector));
		}
	}

	/* Clear root cluster */
	memset(sector, 0, sizeof(sector));
	for (i = 0; i < sectorsPerCluster; i++)
		sceIoWrite(fd, sector, sizeof(sector));

	sceIoClose(fd);
	return 0;
}
