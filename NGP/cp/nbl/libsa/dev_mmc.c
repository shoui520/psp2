/*
 * dev_mmc.c - the MMC devices: "mmc", the cards in the card slots, and "emmc", the eMMC, each
 * unit a card on one of the board's buses, whole (partition 0) or one of its eight MBR
 * partitions
 *
 * The cards open share a table of their partitions, read from the MBR when a card is first
 * opened, and each unit has a word of read-only bits, one for each partition.
 */
#include <sys/param.h>
#include <machine/stdarg.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "mbr.h"
#include "dev/mmc.h"

#define	MMC_NPART		8	/* partitions 1 to 8 */
#define	MMC_NOPEN		4	/* cards open at a time */

#define	MMC_SECTOR_SIZE		512
#define	MMC_BLOCK_SIZE		0x8000
#define	MMC_HEADS		4	/* the geometry of its partition table */
#define	MMC_SECTORS		16
#define	MMC_CID_SIZE		16

/* a card open: its partitions */
struct dev_mmc_part {
	struct mmc_card	*card;			/* NULL: free */
	struct mbrpart	parts[MMC_NPART + 1];	/* 0: the card */
	int		valid;			/* its MBR was read */
	int		refcount;
};

/* an open device */
struct dev_mmc {
	struct mmc_card		*card;
	int			emmc;		/* its bus stays open */
	struct dev_mmc_part	*part;
	u_int			partition;
	u_int			*part_ro;	/* the unit's read-only bits */
};

#define	PART_RO_WORD(dev)	((dev)->part_ro[(dev)->partition >> 5])
#define	PART_RO_BIT(dev)	(1 << ((dev)->partition & 0x1f))

int	mmc_strategy __P((void *, int, daddr_t, size_t, void *, size_t *));
int	mmc_open __P((struct open_file *, ...));
int	mmc_close __P((struct open_file *));
int	mmc_ioctl __P((struct open_file *, u_long, void *));
void	mmc_closeall __P((void));

static u_int *mmc_part_ro_table;
static u_int *emmc_part_ro_table;
static struct dev_mmc_part dev_mmc_parts[MMC_NOPEN];

/* the units' read-only bits, all clear */
#line 87
static __inline __attribute__((__always_inline__)) int
mmc_alloc_part_ro_table(nmmc, nemmc)
	int nmmc, nemmc;
{
	size_t size = nmmc * sizeof(*mmc_part_ro_table);

	if (mmc_part_ro_table == NULL) {
		mmc_part_ro_table = alloc(size);
		if (mmc_part_ro_table == NULL) {
			NBL_ERR("failed mmc_part_ro_table allocation()\n");
			return (ENOMEM);
		}
		memset(mmc_part_ro_table, 0, size);
	}
#line 102
	if (emmc_part_ro_table == NULL) {
		emmc_part_ro_table = alloc(nemmc * sizeof(*emmc_part_ro_table));
		if (emmc_part_ro_table == NULL) {
			free(mmc_part_ro_table, size);
			mmc_part_ro_table = NULL;
			NBL_ERR("failed emmc_part_ro_table allocation()\n");
			return (ENOMEM);
		}
		memset(emmc_part_ro_table, 0, nemmc * sizeof(*emmc_part_ro_table));
	}
	return (0);
}

static int
mmc_get_part_ro(dev)
	struct dev_mmc *dev;
{

	return ((PART_RO_WORD(dev) & PART_RO_BIT(dev)) != 0);
}

struct mbrpart *
mmc_get_part(dev)
	struct dev_mmc *dev;
{

	return (&dev->part->parts[dev->partition]);
}

#line 266
static void
mmc_free_part(dev)
	struct dev_mmc *dev;
{
	struct dev_mmc_part *part;

	if (dev == NULL || (part = dev->part) == NULL)
		return;
	if (part->refcount <= 0) {
		NBL_ERR("too many free_part\n");
		part->refcount = 0;
		return;
	}
	if (--part->refcount == 0)
		part->card = NULL;
}

/* the partition read-only (1) or writable (0) */
#line 135
static int
mmc_set_part_ro(dev, ro)
	struct dev_mmc *dev;
	int ro;
{

	switch (ro) {
	case 1:
		PART_RO_WORD(dev) |= PART_RO_BIT(dev);
		break;
	case 0:
		PART_RO_WORD(dev) &= ~PART_RO_BIT(dev);
		break;
	default:
		NBL_ERR("invalid data(%d)\n", ro);
		return (-EINVAL);
	}
	return (0);
}

/* the card's partitions, from its MBR: 0, or minus the error */
static int
mmc_read_part(dev, part)
	struct dev_mmc *dev;
	struct dev_mmc_part *part;
{
	struct dev_mmc whole;

	if (dev == NULL)
		return (-EINVAL);
	if (part == NULL)
		return (-EINVAL);
	part->parts[0].mp_start = 0;
	part->parts[0].mp_size = mmc_card_get_capacity(dev->card);
	part->parts[0].mp_type = 0;
	part->parts[0].mp_flag = 0;
	whole.card = dev->card;
	whole.emmc = dev->emmc;
	whole.part = part;
	whole.partition = 0;
	if (mbr_read_parts(&part->parts[1], mmc_strategy, &whole, 1, MMC_NPART) != 0) {
		part->valid = 0;
		return (-errno);
	}
	part->valid = 1;
	return (0);
}

/* the device's card's partitions: the table of a card open already, or a free one read */
#line 241
static __inline __attribute__((__always_inline__)) int
mmc_setup_part(dev)
	struct dev_mmc *dev;
{
	struct dev_mmc_part *part;

	for (part = dev_mmc_parts; part != &dev_mmc_parts[MMC_NOPEN]; part++) {
		if (part->card == dev->card) {
			part->refcount++;
			dev->part = part;
			return (0);
		}
	}
	for (part = dev_mmc_parts; part != &dev_mmc_parts[MMC_NOPEN]; part++) {
		if (part->card == NULL)
			break;
	}

	if (part == &dev_mmc_parts[MMC_NOPEN]) {
		NBL_ERR("no dev_mmc_part\n");
		return (EMFILE);
	}
	mmc_read_part(dev, part);
	part->refcount++;
	part->card = dev->card;
	dev->part = part;
	return (0);
}

static __inline __attribute__((__always_inline__)) void
mmc_free_part_ro_table(nmmc, nemmc)
	int nmmc, nemmc;
{

	if (mmc_part_ro_table != NULL) {
		free(mmc_part_ro_table, nmmc * sizeof(*mmc_part_ro_table));
		mmc_part_ro_table = NULL;
	}
	if (emmc_part_ro_table != NULL) {
		free(emmc_part_ro_table, nemmc * sizeof(*emmc_part_ro_table));
		emmc_part_ro_table = NULL;
	}
}

/* every bus closed and the read-only bits freed */
void
mmc_closeall()
{
	int i, j;

	for (i = 0; i < mmc_ncontrollers; i++)
		for (j = 0; j < mmc_controllers[i].host.nslots; j++)
			mmc_bus_close(&mmc_controllers[i].bus[j]);
	mmc_free_part_ro_table(mmc_nunits, emmc_nunits);
}

int
mmc_close(f)
	struct open_file *f;
{
	struct dev_mmc *dev;
	struct mmc_card *card;

	if (f == NULL)
		return (EBADF);
	if ((dev = f->f_devdata) == NULL)
		return (EBADF);
	card = dev->card;
	if (!dev->emmc)
		mmc_bus_close(mmc_card_get_bus(card));
	mmc_free_part(dev);
	free(f->f_devdata, sizeof(*dev));
	f->f_devdata = NULL;
	return (0);
}

/*
 * Unit `unit' of the device ("mmc" or "emmc"), and `partition' of its card. A card slot's
 * bus is opened with each of its devices; the eMMC's stays open once it has a card.
 */
#line 316
int
mmc_open(struct open_file *f, ...)
{
	va_list ap;
	int unit, slice, partition;
	const struct mmc_unit *units, *up;
	struct mmc_bus *bus;
	struct mmc_card *card;
	struct dev_mmc *dev;
	const char *name;
	int nunits, emmc, ncards, rca, error;

	f->f_devdata = NULL;
	name = f->f_dev->dv_name;
	va_start(ap, f);
	unit = va_arg(ap, int);
	slice = va_arg(ap, int);
	partition = va_arg(ap, int);
	va_end(ap);
	nunits = mmc_nunits;
	if ((error = mmc_alloc_part_ro_table(mmc_nunits, emmc_nunits)) != 0)
		return (error);
	if (name[0] == 'e') {
		units = emmc_units;
		nunits = emmc_nunits;
		emmc = 1;
	} else if (name[0] == 'm') {
		units = mmc_units;
		emmc = 0;
	} else
		return (ENOENT);
	if (unit >= nunits)
		return (ENOENT);
	up = &units[unit];
	if ((rca = up->rca) == 0)
		return (ENOENT);
	if (partition < 0 || partition > MMC_NPART) {
		NBL_ERR("illegal partition specified\n");
		return (ENODEV);
	}
	bus = &mmc_controllers[up->controller].bus[up->slot];
#line 364
	if (!emmc || mmc_bus_get_ncards(bus) == 0) {
		if ((error = mmc_bus_open(bus, NULL)) < 0) {
			NBL_ERR("failed mmc_bus_open(), ret=%d\n", error);
			return (ENOENT);
		}
	}
#line 378
	ncards = mmc_bus_get_ncards(bus);
	if (rca - 1 >= ncards) {
		if (emmc)
			NBL_ERR("specified card RCA:%d is not found, ncards=%d\n",
			    rca, ncards);
		error = ENOENT;
#line 392
	} else if ((card = mmc_get_handle(bus, rca)) == NULL) {
		NBL_ERR("failed mmc_get_handle(), pslot=%p, rca=%d\n",
		    bus, rca);
		error = ENOENT;
#line 401
	} else if ((dev = alloc(sizeof(*dev))) == NULL) {
		NBL_ERR("failed dev_mmc allocation()\n");
		error = ENOMEM;
	} else {
		dev->card = card;
		dev->part = NULL;
		dev->emmc = emmc;
		dev->partition = partition;
		dev->part_ro = (emmc ? emmc_part_ro_table : mmc_part_ro_table) + unit;
		if ((error = mmc_setup_part(dev)) == 0) {
			if (partition <= 0 || (dev->part->valid &&
			    dev->part->parts[partition].mp_type != 0)) {
				f->f_devdata = dev;
				return (0);
			}
			mmc_free_part(dev);
			error = ENODEV;
		}
		free(dev, sizeof(*dev));
	}
	if (ncards == 0 || !emmc)
		mmc_bus_close(bus);
	return (error);
}

#line 520
int
mmc_ioctl(f, cmd, data)
	struct open_file *f;
	u_long cmd;
	void *data;
{
	struct dev_mmc *dev = f->f_devdata;
	struct dkpart *dp = data;
	struct dkgeom *dg = data;
	struct dkbuf *db = data;
	struct mbrpart *pp, part;
	u_int32_t cid[MMC_CID_SIZE / sizeof(u_int32_t)];
	int ro, restored, error, ret;

	error = 0;
	switch (cmd) {
	case DIOCGSECSIZE:
		*(int *)data = MMC_SECTOR_SIZE;
		break;
	case DIOCGBLKSIZE:
		*(int *)data = MMC_BLOCK_SIZE;
		break;
	case DIOCGPART:
		pp = &dev->part->parts[dev->partition];
		dp->dp_type = pp->mp_type;
		dp->dp_start = pp->mp_start;
		dp->dp_size = pp->mp_size;
		dp->dp_flag = pp->mp_flag;
		dp->dp_index = dev->partition;
		break;
	case DIOCGMAXPART:
		if (dev->partition != 0)
			return (EINVAL);
		*(int *)data = MMC_NPART;
		break;
	case DIOCGPARTN:
		if (dev->partition != 0)
			return (EINVAL);
		pp = &dev->part->parts[dp->dp_index];
		dp->dp_size = pp->mp_size;
		dp->dp_start = pp->mp_start;
		dp->dp_type = pp->mp_type;
		dp->dp_flag = pp->mp_flag;
		break;
	case DIOCSPARTN:
		if (dev->partition != 0)
			return (EINVAL);
		part.mp_size = dp->dp_size;
		part.mp_start = dp->dp_start;
		part.mp_type = dp->dp_type;
		part.mp_flag = dp->dp_flag;
		/* the MBR is written whatever the card's read-only bit says */
		ro = mmc_get_part_ro(dev);
		if ((error = mmc_set_part_ro(dev, 0)) < 0)
			break;
		ret = mbr_write_parts(&part, mmc_strategy, dev, dp->dp_index, 1, MMC_HEADS,
		    MMC_SECTORS);
		restored = mmc_set_part_ro(dev, ro);
		if (ret < 0)
			error = errno;
		else if (restored < 0)
			error = restored;
		else
			error = mmc_read_part(dev, dev->part);
		break;
	case SAIOD_CHECKMBR:
		if (dev->partition != 0)
			return (EINVAL);
		*(int *)data = dev->part->valid;
		break;
	case DIOCGGEOM:
		dg->dg_heads = MMC_HEADS;
		dg->dg_sectors = MMC_SECTORS;
		dg->dg_cylinders = howmany(mmc_card_get_capacity(dev->card),
		    dg->dg_heads * dg->dg_sectors);
		break;
	case DIOCSRO:
		error = mmc_set_part_ro(dev, *(int *)data);
		break;
	case DIOCGRO:
		*(int *)data = mmc_get_part_ro(dev);
		break;
	case DIOCGDEVID:
#line 614
		if (db->db_len < MMC_CID_SIZE) {
			NBL_ERR("buffer is too short.\n");
			return (ENOBUFS);
		}
		if ((error = mmc_get_cid(dev->card, cid)) >= 0) {
			memcpy(db->db_buf, cid, MMC_CID_SIZE);
			db->db_len = MMC_CID_SIZE;
		}
		break;
	case DIOCMMCGCID:
		error = mmc_get_cid(dev->card, data);
		break;
	case DIOCMMCGCSD:
		error = mmc_get_csd(dev->card, data);
		break;
	case DIOCMMCGEXTCSD:
		error = mmc_get_ext_csd(dev->card, data);
		break;
	case DIOCMMCGTYPE:
		*(int *)data = mmc_card_get_type(dev->card);
		break;
	default:
		return (EINVAL);
	}
	if (error < 0)
		error = -error;
	return (error);
}

/*
 * `size' bytes read or written at sector `blk' of the device's partition, cut at its end; a
 * partition whose read-only bit is set is not written.
 */
#line 661
int
mmc_strategy(devdata, rw, blk, size, buf, rsize)
	void *devdata;
	int rw;
	daddr_t blk;
	size_t size;
	void *buf;
	size_t *rsize;
{
	struct dev_mmc *dev = devdata;
	struct mbrpart *pp = &dev->part->parts[dev->partition];
	struct mmc_card *card = dev->card;
	u_long sector;
	int error;

	if (blk > pp->mp_size)
		return (EINVAL);
	if (blk == pp->mp_size) {
		if (rw == F_READ) {
			*rsize = 0;
			return (0);
		}
		if (rw != F_WRITE)
			return (EINVAL);
		return (ENOSPC);
	}
	if (blk + howmany(size, MMC_SECTOR_SIZE) > pp->mp_size)
		size = (pp->mp_size - blk) * MMC_SECTOR_SIZE;
	sector = blk + pp->mp_start;
	switch (rw) {
	case F_READ:
		if ((error = mmc_rw(card, 0, buf, sector, size, (u_int *)rsize)) < 0) {
			error = EIO;
			NBL_ERR("%s:%s: F_READ, ret=%d\n", basename(__FILE__), __func__,
			    error);
		}
		return (error);
	case F_WRITE:
#line 698
		if (PART_RO_WORD(dev) & PART_RO_BIT(dev)) {
			error = EPERM;
			NBL_ERR("%s:%s: read-only device/partition\n", basename(__FILE__),
			    __func__);
			return (error);
		}
#line 704
		if ((error = mmc_rw(card, 1, buf, sector, size,
		    (u_int *)rsize)) < 0) {
			error = EIO;
			NBL_ERR("%s:%s: F_WRITE, ret=%d\n", basename(__FILE__), __func__,
			    error);
		}
		if (*rsize != size)
			return (ENOSPC);
		return (error);
	default:
		return (EINVAL);
	}
}
