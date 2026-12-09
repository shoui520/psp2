#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "mbr.h"

/*
 * The cylinder, head and sector of the sector `lba' on a disk of `heads' heads and
 * `sectors' sectors a track, as the MBR stores them (the cylinder's top two bits in the
 * sector's).
 */
static void
mbr_lba_to_chs(lba, heads, sectors, cyl, head, sect)
	u_int lba, heads, sectors;
	u_char *cyl, *head, *sect;
{
	u_short c;

	c = lba / (sectors * heads);
	*head = (lba / sectors) % heads;
	*sect = (((lba % sectors) + 1) & 0x3f) | ((c >> 2) & ~0x3f);
	*cyl = c;
}

/*
 * What the partition type `type' is called.
 */
const char *
mbr_type_name(type)
	u_int type;
{
	switch (type) {
	case MBR_PTYPE_EXT:
		return ("extended");
	case MBR_PTYPE_FAT12:
		return ("12-bit FAT");
	case MBR_PTYPE_FAT16S:
		return ("16-bit FAT, less than 32M");
	case MBR_PTYPE_FAT16B:
		return ("16-bit FAT, more than 32M");
	case MBR_PTYPE_LNXEXT2:
		return ("Linux native (ext2)");
	case MBR_PTYPE_SDM:
		return ("SDM");
	default:
		return ("Unknown Partition type");
	}
}

/*
 * Read the disk's MBR into `mbr' (DEV_BSIZE bytes) with `strategy': 0, 1 if it has no MBR
 * magic, or -1 and errno.
 */
static int
mbr_read(mbr, strategy, devdata)
	u_char *mbr;
	mbr_strategy_t *strategy;
	void *devdata;
{
	size_t rsize;

	if ((errno = (*strategy)(devdata, F_READ, MBR_BBSECTOR, DEV_BSIZE, mbr, &rsize)) != 0)
		return (-1);
	if (rsize != DEV_BSIZE) {
		errno = EIO;
		return (-1);
	}
	return (*(u_int16_t *)&mbr[MBR_MAGICOFF] != MBR_MAGIC);
}

/*
 * Write `mbr' to the disk's MBR: 0, or -1 and errno.
 */
static int
mbr_write(mbr, strategy, devdata)
	u_char *mbr;
	mbr_strategy_t *strategy;
	void *devdata;
{
	size_t rsize;

	if ((errno = (*strategy)(devdata, F_WRITE, MBR_BBSECTOR, DEV_BSIZE, mbr, &rsize)) != 0)
		return (-1);
	if (rsize != DEV_BSIZE) {
		errno = EIO;
		return (-1);
	}
	return (0);
}

/*
 * An empty MBR.
 */
static void
mbr_init(mbr)
	u_char *mbr;
{
	memset(mbr, 0, DEV_BSIZE);
	*(u_int16_t *)&mbr[MBR_MAGICOFF] = MBR_MAGIC;
}

/*
 * Make the entry `n' (1 to NMBRPART) of `mbr' the partition `part' (none if its type is 0):
 * 0, or -1 and errno.
 */
static int
mbr_set_part(mbr, n, part, heads, sectors)
	u_char *mbr;
	int n;
	struct mbrpart *part;
	int heads;
	u_char sectors;
{
	u_char *dp = &mbr[MBR_PARTOFF + (n - 1) * sizeof(struct mbr_partition)];
	struct mbr_partition entry;
	u_long start, size;

	if ((u_int)(n - 1) > NMBRPART - 1) {
		errno = EINVAL;
		return (-1);
	}
	if (part->mp_type == 0) {
		memset(dp, 0, sizeof(entry));
		return (0);
	}
	start = part->mp_start;
	size = part->mp_size;
	entry.mbrp_flag = part->mp_flag;
	mbr_lba_to_chs(start, heads, sectors, &entry.mbrp_scyl, &entry.mbrp_shd,
	    &entry.mbrp_ssect);
	entry.mbrp_typ = part->mp_type;
	mbr_lba_to_chs(start + size - 1, heads, sectors, &entry.mbrp_ecyl, &entry.mbrp_ehd,
	    &entry.mbrp_esect);
	entry.mbrp_start = start;
	entry.mbrp_size = size;
	memcpy(dp, &entry, sizeof(entry));
	return (0);
}

/*
 * Write the `count' partitions `parts' to the MBR's entries from `first' (1 to NMBRPART),
 * on a disk of `heads' heads and `sectors' sectors a track; a disk without an MBR gets an
 * empty one first. 0, or -1 and errno.
 */
int
mbr_write_parts(parts, strategy, devdata, first, count, heads, sectors)
	struct mbrpart *parts;
	mbr_strategy_t *strategy;
	void *devdata;
	int first, count;
	u_char heads, sectors;
{
	u_char mbr[DEV_BSIZE];
	struct mbrpart *pp;
	int last, n, error;

	last = first + count - 1;
	if (first <= 0 || last > NMBRPART) {
		errno = EINVAL;
		return (-1);
	}
	if ((error = mbr_read(mbr, strategy, devdata)) < 0)
		return (error);
	if (error == 1)
		mbr_init(mbr);
	for (n = first, pp = parts; n <= last; n++, pp++)
		if ((error = mbr_set_part(mbr, n, pp, heads, sectors)) < 0)
			return (error);
	if ((error = mbr_write(mbr, strategy, devdata)) < 0)
		return (error);
	return (0);
}

/*
 * The partition the entry `n' (1 to NMBRPART) of `mbr' gives.
 */
static void
mbr_get_part(part, mbr, n)
	struct mbrpart *part;
	u_char *mbr;
	int n;
{
	struct mbr_partition entry;

	memcpy(&entry, &mbr[MBR_PARTOFF + (n - 1) * sizeof(entry)], sizeof(entry));
	part->mp_start = entry.mbrp_start;
	part->mp_size = entry.mbrp_size;
	part->mp_type = entry.mbrp_typ;
	part->mp_flag = entry.mbrp_flag;
}

/*
 * Read the disk's partitions `first' to `first + count - 1' into `parts': the primary ones
 * (1 to NMBRPART), then the logical ones of the first extended partition, numbered on from
 * NMBRPART + 1. Partitions the disk does not have are left zero. 0, 1 if the disk has no
 * MBR, or -1 and errno.
 */
int
mbr_read_parts(parts, strategy, devdata, first, count)
	struct mbrpart *parts;
	mbr_strategy_t *strategy;
	void *devdata;
	int first, count;
{
	u_char mbr[DEV_BSIZE];
	struct mbrpart primary[NMBRPART + 1], *pp;	/* by number, from 1 */
	struct mbrpart *out;
	struct mbrpart logical;
	size_t rsize;
	u_long ext, sector;
	int last, nprimary, i, error;

	if (first <= 0) {
		errno = EINVAL;
		return (-1);
	}
	memset(parts, 0, count * sizeof(*parts));
	error = mbr_read(mbr, strategy, devdata);
	if (error < 0 || error == 1)
		return (error);

	last = first + count - 1;
	nprimary = last < NMBRPART ? last : NMBRPART;
	ext = 0;
	out = parts;
	for (i = 1; i <= nprimary; i++) {
		pp = &primary[i];
		mbr_get_part(pp, mbr, i);
		if (MBR_IS_EXTENDED(pp->mp_type) && ext == 0)
			ext = pp->mp_start;
		if (i >= first)
			*out++ = *pp;
	}
	if (ext == 0 || last <= NMBRPART)
		return (0);

	/* each logical partition's table: the partition, then the next table */
	for (sector = ext; i <= last; sector = ext + logical.mp_start) {
		if ((errno = (*strategy)(devdata, F_READ, sector, DEV_BSIZE, mbr, &rsize)) != 0)
			return (-1);
		if (rsize != DEV_BSIZE) {
			errno = EIO;
			return (-1);
		}
		if (*(u_int16_t *)&mbr[MBR_MAGICOFF] != MBR_MAGIC)
			break;
		mbr_get_part(&logical, mbr, 1);
		if (logical.mp_type != 0) {
			logical.mp_start += sector;
			if (i >= first)
				*out++ = logical;
			i++;
		}
		mbr_get_part(&logical, mbr, 2);
		if (!MBR_IS_EXTENDED(logical.mp_type))
			break;
	}
	return (0);
}
