/*
 * The disk drivers' ioctls (mmc, emmc), as their dv_ioctl answers them, and the file
 * systems' (uvfat's fo_ioctl)
 */
#ifndef _DKIO_H_
#define _DKIO_H_

#define	DIOCGSECSIZE	0x4401	/* int: the sector size (512) */
#define	DIOCGPART	0x4402	/* struct dkpart: the partition opened */
#define	DIOCGBLKSIZE	0x4403	/* int: the erase block (0x8000) */
#define	DIOCGMAXPART	0x4404	/* int: the last partition's number */
#define	DIOCGPARTN	0x4405	/* struct dkpart: partition dp_index */
#define	DIOCSPARTN	0x4406	/* struct dkpart: partition dp_index written */
#define	DIOCGGEOM	0x4407	/* struct dkgeom: the disk's CHS geometry */
#define	SAIOD_CHECKMBR	0x4408	/* int: the MBR is valid (Sony's name, in fdisk's message) */
#define	DIOCSRO		0x4409	/* int: the device read-only (1) or writable (0) */
#define	DIOCGRO		0x440a	/* int: whether the device is read-only */
#define	DIOCGDEVID	0x440b	/* struct dkbuf: the device's ID (an MMC's CID, 16 bytes) */

/* an MMC or SD card's registers (dev_mmc.c's, for diag mmc) */
#define	DIOCMMCGCID	0x4481	/* u_int32_t[4]: the CID, its most significant word first */
#define	DIOCMMCGCSD	0x4482	/* u_int32_t[4]: the CSD */
#define	DIOCMMCGEXTCSD	0x4483	/* u_char[512]: an MMC's EXT_CSD */
#define	DIOCMMCGTYPE	0x4484	/* int: the card's MMC_TYPE_* */

#define	MMC_TYPE_MMC	1
#define	MMC_TYPE_SD	2

/* a file system's */
#define	FIOMKFS		0x4604	/* make it (UVFAT_FORMAT_OPT) */
#define	FIOFSCK		0x4608	/* check it */
#define	FIOSTATFS	0x4609	/* its sector size, sectors and free sectors */
#define	FIOBLKSIZE	0x460b	/* its cluster size */
#define	FIONEXTCLUSTER	0x4681	/* the cluster after one (struct uvfat_cluster) */

/* a disk device's dv_type */
#define	DV_RDONLY	1	/* read only */
#define	DV_RDWR		2	/* read and written */
#define	DV_ACCESS	3

/* a partition */
struct dkpart {
	u_char	dp_index;	/* its number */
	u_char	dp_type;	/* MBR_PTYPE_* */
	u_long	dp_start;	/* its first sector */
	u_long	dp_size;	/* its sectors */
	u_char	dp_flag;	/* MBR_FLAGS_ACTIVE for the boot partition */
};

/* a buffer an ioctl fills: its size going in, the bytes filled coming out */
struct dkbuf {
	u_char	*db_buf;
	u_int	db_len;
};

/* the geometry a disk's partition table is laid out on */
struct dkgeom {
	u_char	dg_heads;
	u_char	dg_sectors;	/* per track */
	u_long	dg_cylinders;
};

#endif /* _DKIO_H_ */
