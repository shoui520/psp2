#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "uvfat.h"

/*
 * UVFAT's ties to NBL: the time, the device's sectors and ioctls, the directory entry's
 * status, and the FAT a volume's partition boot record describes.
 */

/* the bytes of the PBR a FAT12 or FAT16 volume writes back */
#define	UVFAT_PBR16_BYTES	64

/*
 * UVFAT_WriteFAT()'s cluster buffer is full: written at `sector' if the PBR or the FAT
 * changed, and cleared for the next cluster.
 */
#define	UVFAT_FLUSH_FAT() do {							\
	if (vol->PbrDirty != 0 || vol->FatDirty != 0) {				\
		error = UVFAT_WriteSector(ctx, sector, csize, ctx->File[0].Buffer);	\
		if (error != 0)							\
			return (error);						\
		vol->PbrDirty = 0;						\
	}									\
	sector += pbr->SectorsPerCluster;					\
	offset -= csize;							\
	memset(ctx->File[0].Buffer, 0, csize);					\
} while (0)

/* the time a volume without a clock stamps: 2000-01-01 00:00:00 */
int
UVFAT_GetDefaultTime(UVFAT_CONTEXT *ctx, UVFAT_TIME *time)
{

	time->Year = 2000;
	time->Month = 1;
	time->Day = 1;
	time->Hour = 0;
	time->Minute = 0;
	time->Second = 0;
	return (0);
}

/* the time now */
int
UVFAT_GetTime(UVFAT_CONTEXT *ctx, UVFAT_TIME *time)
{

	return (UVFAT_GetDefaultTime(ctx, time));
}

/* a time's FAT date */
u_int16_t
UVFAT_PackDate(UVFAT_CONTEXT *ctx, const UVFAT_TIME *time)
{

	return (time->Day | (time->Month << 5) | ((time->Year - 1980) << 9));
}

/* a time's FAT time, in two seconds */
u_int16_t
UVFAT_PackTime(UVFAT_CONTEXT *ctx, const UVFAT_TIME *time)
{

	return ((time->Hour << 11) | (time->Minute << 5) | (time->Second >> 1));
}

/*
 * An entry's status. Its attributes are the owner's permissions inverted (no read:
 * hidden, no write: read only, no execute: archive); a Unix entry (system, or marked
 * 0xe0) keeps the group's in CrtTimeTenth, which the others' copy, with its type and
 * whether its owner is not root; else the group's and the others' are the owner's.
 */
int
UVFAT_GetEntryStat(UVFAT_CONTEXT *ctx, const UVFAT_DIRENT *dirent, UVFAT_STAT *stat,
    UVFAT_VOLUME *vol)
{
	u_int8_t umode;

	stat->Mode = ((dirent->Attr & (UVFAT_ATTR_RDONLY | UVFAT_ATTR_HIDDEN)) << 7) |
	    ((dirent->Attr & UVFAT_ATTR_ARCHIVE) << 1);
	if ((dirent->Attr & UVFAT_ATTR_DIR) != 0)
		stat->Type = UVFAT_TYPE_DIR;
	if ((dirent->Attr & UVFAT_ATTR_UNIX) != 0)
		stat->Mode |= 01000;
	umode = dirent->CrtTimeTenth;
	if ((umode & 0xe0) == 0xe0 ||
	    ((dirent->Attr & UVFAT_ATTR_SYSTEM) != 0 && (dirent->CrtTimeTenth & 1) != 0)) {
		stat->Mode |= ((umode & 0x1c) << 1) | ((umode & 0x1c) >> 2);
		if ((dirent->Attr & UVFAT_ATTR_DIR) == 0) {
			stat->Type = dirent->CrtTimeTenth >> 5;
			if ((dirent->CrtTimeTenth & 0xe0) == 0xe0)
				stat->Type = UVFAT_TYPE_REG;
		}
		if (stat->Type == UVFAT_TYPE_BLK || stat->Type == UVFAT_TYPE_CHR)
			stat->Dev = dirent->CrtTime;
		else
			stat->Dev = 0;
		stat->Uid = 500 * (dirent->CrtTimeTenth & 2);
	} else {
		stat->Mode |= (stat->Mode >> 3) | (stat->Mode >> 6);
		if ((dirent->Attr & UVFAT_ATTR_DIR) == 0)
			stat->Type = UVFAT_TYPE_REG;
		stat->Dev = 0;
		stat->Uid = 0;
	}
	stat->Mode ^= 0777;
	return (0);
}

/* a status as an entry's attributes, mode, type and device (UVFAT_GetEntryStat) */
int
UVFAT_SetEntryStat(UVFAT_CONTEXT *ctx, const UVFAT_STAT *stat, UVFAT_DIRENT *dirent,
    UVFAT_VOLUME *vol)
{
	u_int8_t attr, umode;

	attr = (((stat->Mode & 0100) >> 1) | ((stat->Mode & 0600) >> 7)) ^
	    (UVFAT_ATTR_RDONLY | UVFAT_ATTR_HIDDEN | UVFAT_ATTR_ARCHIVE);
	dirent->Attr = attr;
	if ((stat->Mode & 01000) != 0)
		dirent->Attr = attr | UVFAT_ATTR_UNIX;
	if (stat->Type == UVFAT_TYPE_DIR)
		dirent->Attr |= UVFAT_ATTR_DIR;
	umode = ((stat->Mode & 070) >> 1) ^ 0x1c;
	dirent->CrtTimeTenth = umode;
	if (stat->Uid != 0)
		dirent->CrtTimeTenth = umode | 2;
	umode = dirent->CrtTimeTenth;
	switch (stat->Type) {
	case UVFAT_TYPE_REG:
	case UVFAT_TYPE_DIR:
		dirent->CrtTimeTenth = (umode & 0x1f) | 0xe0;
		break;
	case UVFAT_TYPE_BLK:
	case UVFAT_TYPE_CHR:
		dirent->CrtTime = stat->Dev;
		/* FALLTHROUGH */
	default:
		dirent->Attr |= UVFAT_ATTR_SYSTEM;
		dirent->CrtTimeTenth = umode | 1 | (stat->Type << 5);
		break;
	}
	return (0);
}

/* a FAT date and time */
void
UVFAT_UnpackTime(UVFAT_CONTEXT *ctx, UVFAT_TIME *time, u_int16_t date, u_int16_t clock)
{

	time->Year = (date >> 9) + 1980;
	time->Month = (date >> 5) & 0x0f;
	time->Day = date & 0x1f;
	time->Hour = clock >> 11;
	time->Minute = (clock >> 5) & 0x3f;
	time->Second = (clock & 0x1f) * 2;
}

/* the device is used to `mode' (UVFAT_Format) */
int
UVFAT_OpenDevice(UVFAT_CONTEXT *ctx, int mode)
{

	return (0);
}

/* the device is no longer used */
int
UVFAT_CloseDevice(UVFAT_CONTEXT *ctx)
{

	return (0);
}

/* reads `size' bytes from the device at `sector' */
int
UVFAT_ReadSector(UVFAT_CONTEXT *ctx, daddr_t sector, size_t size, void *buf)
{
	struct open_file *f = ctx->Device;
	size_t rsize;

	if ((*f->f_dev->dv_strategy)(f->f_devdata, F_READ, sector, size, buf, &rsize) != 0)
		return (UVFAT_EIO);
	return (0);
}

/* writes `size' bytes to the device at `sector' */
int
UVFAT_WriteSector(UVFAT_CONTEXT *ctx, daddr_t sector, size_t size, const void *buf)
{
	struct open_file *f = ctx->Device;
	size_t rsize;

	if ((*f->f_dev->dv_strategy)(f->f_devdata, F_WRITE, sector, size, (void *)buf,
	    &rsize) != 0)
		return (UVFAT_EIO);
	return (0);
}

/* the device is cleared before it is made (UVFAT_Format) */
int
UVFAT_ClearDevice(UVFAT_CONTEXT *ctx)
{

	return (0);
}

/* vol's cluster size, in bytes */
u_int32_t
UVFAT_GetClusterBytes(UVFAT_VOLUME *vol)
{

	return (vol->Pbr->SectorsPerCluster * UVFAT_SECTOR_SIZE);
}

/* the device's size, in bytes */
u_int32_t
UVFAT_GetDeviceSize(UVFAT_CONTEXT *ctx)
{
	struct dkpart part;
	int secsize;

	secsize = UVFAT_SECTOR_SIZE;
	(*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGSECSIZE, &secsize);
	if ((*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGPART, &part) != 0)
		return (0);
	return (secsize * part.dp_size);
}

/* the device's sector size */
int
UVFAT_GetSectorSize(UVFAT_CONTEXT *ctx)
{
	int secsize;

	secsize = UVFAT_SECTOR_SIZE;
	(*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGSECSIZE, &secsize);
	return (secsize);
}

/* the device's erase block size */
int
UVFAT_GetBlockSize(UVFAT_CONTEXT *ctx)
{
	int blksize;

	blksize = 0;
	(*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGBLKSIZE, &blksize);
	return (blksize);
}

/* the device's sectors */
u_int32_t
UVFAT_GetSectors(UVFAT_CONTEXT *ctx)
{
	struct dkpart part;

	if ((*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGPART, &part) != 0)
		return (0);
	return (part.dp_size);
}

/*
 * Writes vol's PBR and its FAT copies back from its FAT, in FAT12, FAT16 or FAT32,
 * through the context's scratch buffer, a cluster at a time.
 */
int
UVFAT_WriteFAT(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol)
{
	UVFAT_PBR *pbr = vol->Pbr;
	u_int32_t csize;
	daddr_t sector;
	int offset;
	int i, j, n;
	u_int k;
	int error;

	csize = pbr->SectorsPerCluster << 9;
	memset(ctx->File[0].Buffer, 0, csize);
	memcpy(ctx->File[0].Buffer, pbr, vol->FatType == 32 ? sizeof(*pbr) : UVFAT_PBR16_BYTES);
	ctx->File[0].Buffer[510] = 0x55;
	ctx->File[0].Buffer[511] = 0xaa;
	if (pbr->FATNum * (pbr->SectorsPerFAT << 9) >= csize) {
		if (vol->PbrDirty != 0) {
			error = UVFAT_WriteSector(ctx, 0, UVFAT_SECTOR_SIZE,
			    ctx->File[0].Buffer);
			if (error != 0)
				return (error);
			vol->PbrDirty = 0;
		}
		sector = pbr->ReserveSectorNum;
		memset(ctx->File[0].Buffer, 0, UVFAT_SECTOR_SIZE);
		offset = 0;
	} else {
		offset = pbr->ReserveSectorNum << 9;
		sector = 0;
	}
	if (vol->FatType == 32) {
		if (vol->PbrDirty != 0) {
			error = UVFAT_WriteSector(ctx, sector, UVFAT_SECTOR_SIZE,
			    ctx->File[0].Buffer);
			if (error != 0)
				return (error);
			vol->PbrDirty = 0;
		}
		sector += pbr->ReserveSectorNum;
		memset(ctx->File[0].Buffer, 0, UVFAT_SECTOR_SIZE);
		offset = 0;
	}
	if (vol->FatType != 32) {
		vol->Fat[0] = 0xfff8;
		vol->Fat[1] = 0xffff;
		if (strncmp(pbr->Ext.Fat16.FileSystem, "FAT12   ", 8) != 0 &&
		    strncmp(pbr->Ext.Fat16.FileSystem, "UVFAT12 ", 8) != 0) {
			for (i = 0; i < pbr->FATNum; i++) {
				for (k = 0; k < (pbr->SectorsPerFAT << 9); k++) {
					if (offset + k >= csize)
						UVFAT_FLUSH_FAT();
					if (k / 2 < vol->Clusters + 2) {
						if ((k & 1) != 0)
							ctx->File[0].Buffer[offset + k] =
							    vol->Fat[k / 2] >> 8;
						else
							ctx->File[0].Buffer[offset + k] =
							    vol->Fat[k / 2];
					} else
						ctx->File[0].Buffer[offset + k] = 0;
				}
				offset += pbr->SectorsPerFAT << 9;
			}
		} else {
			vol->Fat[vol->Clusters + 2] = 0;
			for (i = 0; i < pbr->FATNum; i++) {
				for (j = 0; j < (pbr->SectorsPerFAT << 9); j++) {
					if (offset + j >= csize)
						UVFAT_FLUSH_FAT();
					n = j / 3;
					if (2 * n >= vol->Clusters + 2)
						ctx->File[0].Buffer[offset + j] = 0;
					else if (j % 3 == 0)
						ctx->File[0].Buffer[offset + j] =
						    vol->Fat[2 * n];
					else if (j % 3 == 1)
						ctx->File[0].Buffer[offset + j] =
						    ((vol->Fat[2 * n + 1] & 0x0f) << 4) |
						    ((vol->Fat[2 * n] & 0xf00) >> 8);
					else
						ctx->File[0].Buffer[offset + j] =
						    vol->Fat[2 * n + 1] >> 4;
				}
				offset += pbr->SectorsPerFAT << 9;
			}
		}
	} else {
		vol->Fat[0] = 0xfffffff8;
		vol->Fat[1] = UVFAT_EOC;
		for (i = 0; i < pbr->FATNum; i++) {
			for (j = 0; j < (pbr->Ext.Fat32.SectorsPerFAT32 << 9); j++) {
				if (offset + j >= csize)
					UVFAT_FLUSH_FAT();
				if (j / 4 < vol->Clusters + 2)
					ctx->File[0].Buffer[offset + j] |=
					    vol->Fat[j / 4] >> (8 * (j % 4));
				else
					ctx->File[0].Buffer[offset + j] = 0;
			}
			offset += pbr->Ext.Fat32.SectorsPerFAT32 << 9;
		}
	}
	if (vol->PbrDirty != 0 || vol->FatDirty != 0) {
		error = UVFAT_WriteSector(ctx, sector, offset, ctx->File[0].Buffer);
		if (error == 0) {
			vol->FatDirty = 0;
			vol->PbrDirty = 0;
		}
		return (error);
	}
	return (0);
}

/*
 * Reads vol's PBR and its first FAT into vol->Fat, a word per cluster, and finds its FAT
 * type from its clusters; UVFAT_ESECSIZE unless its sectors are 512 bytes.
 */
int
UVFAT_ReadFAT(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol)
{
	UVFAT_PBR *pbr = vol->Pbr;
	u_int32_t csize, cluster, n;
	daddr_t sector;
	int spc, offset;
	int i;
	u_int k;
	int error;

	if (UVFAT_GetSectorSize(ctx) != UVFAT_SECTOR_SIZE)
		return (UVFAT_ESECSIZE);
	error = UVFAT_ReadSector(ctx, 0, UVFAT_SECTOR_SIZE, ctx->File[0].Buffer);
	if (error != 0)
		return (error);
	memcpy(pbr, ctx->File[0].Buffer, sizeof(*pbr));
	vol->PbrDirty = 0;
	if ((pbr->SectorSizeLo | (pbr->SectorSizeHi << 8)) != UVFAT_SECTOR_SIZE)
		return (UVFAT_ESECSIZE);
	spc = pbr->SectorsPerCluster;
	if (UVFAT_GetSectors(ctx) == 0) {
		printf("ERROR: Cannot get device size.\n");
		return (UVFAT_EIO);
	}
	if (pbr->RootDirEntryLo == 0 && pbr->RootDirEntryHi == 0) {
		vol->FatType = 32;
		vol->MaxCluster = 0x0ffffff7;
		vol->RootSectors = 0;
		vol->DataStart = pbr->ReserveSectorNum +
		    pbr->Ext.Fat32.SectorsPerFAT32 * pbr->FATNum;
	} else {
		vol->FatType = 0;
		vol->DataStart = pbr->ReserveSectorNum + pbr->SectorsPerFAT * pbr->FATNum;
		vol->RootSectors = (32 * (pbr->RootDirEntryLo + (pbr->RootDirEntryHi << 8)) +
		    UVFAT_SECTOR_SIZE - 1) >> 9;
	}
	vol->Clusters = (UVFAT_GetSectors(ctx) - vol->DataStart - vol->RootSectors) /
	    pbr->SectorsPerCluster;
	if (vol->Clusters + 2 > UVFAT_MAX_CLUSTER) {
		printf("ERROR: cluster num is too large: 0x%x (MAX: 0x%x)\n", vol->Clusters + 2,
		    UVFAT_MAX_CLUSTER);
		return (UVFAT_E2BIG);
	}
	if (vol->FatType == 32) {
		sector = pbr->ReserveSectorNum;
		n = pbr->SectorsPerCluster;
	} else {
		n = pbr->SectorsPerFAT;
		sector = pbr->ReserveSectorNum;
		if (n >= pbr->SectorsPerCluster)
			n = pbr->SectorsPerCluster;
	}
	error = UVFAT_ReadSector(ctx, sector, n << 9, ctx->File[0].Buffer);
	if (error != 0)
		return (error);
	vol->Fat[0] = 0xfff8;
	vol->Fat[1] = 0xffff;
	for (cluster = 2; cluster < vol->Clusters + 2; cluster++)
		vol->Fat[cluster] = 0;
	csize = spc << 9;
	if (vol->FatType == 32) {
		offset = 0;
		for (i = 0; i < (pbr->Ext.Fat32.SectorsPerFAT32 << 9); i++) {
			if (offset + i >= csize) {
				offset -= csize;
				sector += pbr->SectorsPerCluster;
				error = UVFAT_ReadSector(ctx, sector, csize,
				    ctx->File[0].Buffer);
				if (error != 0)
					return (error);
			}
			if (i / 4 < vol->Clusters + 2)
				vol->Fat[i / 4] |=
				    ctx->File[0].Buffer[offset + i] << (8 * (i % 4));
		}
	} else if (vol->Clusters + 2 > 0xff6) {
		vol->FatType = 16;
		offset = 0;
		vol->MaxCluster = 0xfff7;
		for (k = 0; k < (pbr->SectorsPerFAT << 9); k++) {
			if (offset + k >= csize) {
				offset -= csize;
				sector += pbr->SectorsPerCluster;
				error = UVFAT_ReadSector(ctx, sector, csize,
				    ctx->File[0].Buffer);
				if (error != 0)
					return (error);
			}
			if (k / 2 < vol->Clusters + 2) {
				if ((k & 1) != 0)
					vol->Fat[k / 2] |= ctx->File[0].Buffer[offset + k] << 8;
				else
					vol->Fat[k / 2] |= ctx->File[0].Buffer[offset + k];
			}
		}
		for (cluster = 2; cluster < vol->Clusters + 2; cluster++)
			if (vol->Fat[cluster] >= vol->MaxCluster)
				vol->Fat[cluster] |= 0x0ffff000;
	} else {
		offset = 0;
		vol->FatType = 12;
		vol->MaxCluster = 0xff7;
		for (i = 0; i < (pbr->SectorsPerFAT << 9); i++) {
			if (offset + i >= csize) {
				sector += pbr->SectorsPerCluster;
				error = UVFAT_ReadSector(ctx, sector, csize,
				    ctx->File[0].Buffer);
				if (error != 0)
					return (error);
				offset -= csize;
			}
			n = i / 3;
			if (2 * n < vol->Clusters + 2) {
				if (i % 3 == 0)
					vol->Fat[2 * n] |= ctx->File[0].Buffer[offset + i];
				else if (i % 3 == 1) {
					vol->Fat[2 * n] |=
					    (ctx->File[0].Buffer[offset + i] & 0x0f) << 8;
					vol->Fat[2 * n + 1] |=
					    ctx->File[0].Buffer[offset + i] >> 4;
				} else
					vol->Fat[2 * n + 1] |=
					    ctx->File[0].Buffer[offset + i] << 4;
			}
		}
		for (cluster = 2; cluster < vol->Clusters + 2; cluster++)
			if (vol->Fat[cluster] > 0xff6)
				vol->Fat[cluster] |= 0x0ffff000;
	}
	vol->FatDirty = 0;
	return (0);
}

/* frees vol's FAT */
void
UVFAT_FreeFAT(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol)
{

	sfree(vol->Fat, UVFAT_FAT_BUFSIZE);
	vol->Fat = NULL;
}

/*
 * A file or a walk of vol ends (`mode' its open mode): a written volume's FAT is written
 * back, and a removable one's FAT freed once nothing uses the volume.
 */
int
UVFAT_ReleaseVolume(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol, int mode)
{
	int busy;
	int error;

	if (vol->Name == NULL)
		return (0);
	UVFAT_VOLUME_BUSY(ctx, vol, busy);
	if (vol->State <= 0)
		return (0);
	if (mode == UVFAT_WRITE || mode == UVFAT_RDWR) {
		error = UVFAT_WriteFAT(ctx, vol);
		if (error != 0)
			return (error);
	}
	if (!busy && vol->Removable == 1)
		UVFAT_FreeFAT(ctx, vol);
	return (0);
}
