/*
 * sdm.c - the SDM table: its images, its disks and the handles to the images
 *
 * The table is read from the target the first time it is needed (sdm_load_table()), and
 * checked; a table that does not check is initialized, with the regions the target asks
 * for. Images are created, looked up, read, written and erased by name or through a
 * handle (sdm_open()); a handle keeps the running CRC of what it writes, which becomes the
 * image's checksum when it is closed.
 */
#ifdef __KERNEL__
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/mm.h>
#else
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#endif

#include "sdmdrv.h"
#include "sdm.h"
#ifndef __KERNEL__
#include "nbl.h"
#endif

/* the table's memory, a buffer of size bytes for disk, and their release */
#ifdef __KERNEL__
#define sdm_alloc_buf(disk, size)	((void *)__get_free_pages(GFP_KERNEL, get_order(size)))
#define sdm_free_buf(disk, buf, size)	free_pages((unsigned long)(buf), get_order(size))
#define sdm_alloc_table(size)		((struct sdm_table *)__get_free_pages(GFP_KERNEL, \
					 get_order(size)))
#define sdm_free_table(table, size)	free_pages((unsigned long)(table), get_order(size))
#else
#define sdm_alloc_table(size)		((struct sdm_table *)alloc(size))
#define sdm_free_table(table, size)	free(table, size)
#define sdm_alloc_buf(disk, size) \
	((disk)->memflags & SDM_DISK_MEM_HEAP ? alloc(size) : salloc(size))
#define sdm_free_buf(disk, buf, size) \
	((disk)->memflags & SDM_DISK_MEM_HEAP ? free(buf, size) : sfree(buf, size))
#endif

/* the table, its target and its disks (sdm_register_target(), sdm_register()) */
static struct {
	int master;
	int numdev;
	struct sdm_target *target;
	struct sdm_table *table;
	unsigned int max_descs;
	unsigned int reserved_sectors;
	unsigned int table_size;
	unsigned int alloc_size;
	int state;
} sdm = {
	.state = -1,
};

#define SDM_STATE_FAILED	0
#define SDM_STATE_LOADED	1

struct sdm_disk {
	struct sdm_disk_info *disk;
	unsigned int chunk_sectors;	/* sectors in SDM_CHUNK_SIZE */
	int initialized;
};

struct sdm_handle_info {
	struct sdm_image_desc *desc;
	unsigned int pos;
	unsigned int crc;		/* of what was written from the start */
	int crc_invalid;		/* read or moved: the CRC is computed on close */
	int mode;
};

struct sdm_handle {
	int used;
	struct sdm_handle_info info;
};

static struct sdm_disk sdm_disks[SDM_MAX_DISKS];
static struct sdm_handle sdm_handles[SDM_MAX_HANDLES];

/* the names sdm_printcapflags() prints, one per bit (at the end of the file) */
static const char *const sdm_capflag_names[32];

struct sdm_table *sdm_get_table(void)
{
	return sdm.table;
}

int sdm_get_max_descs(void)
{
	return sdm.max_descs;
}

int sdm_get_numdev(void)
{
	return sdm.numdev;
}

int sdm_get_master(void)
{
	return sdm.master;
}

unsigned int sdm_get_table_size(void)
{
	return sdm.table_size;
}

static int sdm_isvalid_dev(int devindex)
{
	if (devindex < 0 || devindex >= sdm.numdev)
		return -1;
	if (sdm_disks[devindex].disk == NULL)
		return -1;
	return 0;
}

int sdm_register_disk(int devindex, struct sdm_disk_info *disk)
{
	if (devindex < 0 || devindex >= sdm.numdev)
		return -1;
	if (sdm_disks[devindex].disk != NULL)
		return -1;

	sdm_disks[devindex].disk = disk;
	sdm_disks[devindex].chunk_sectors = (SDM_CHUNK_SIZE + disk->sector_size - 1) /
					    disk->sector_size;
	return 0;
}

const char *sdm_query_devname_by_devindex(int devindex)
{
	if (sdm_isvalid_dev(devindex) != 0)
		return NULL;
	return sdm_disks[devindex].disk->name;
}

int sdm_get_diskattr(int devindex, unsigned int *attr)
{
	if (sdm_isvalid_dev(devindex) != 0)
		return -1;
	*attr = sdm_disks[devindex].disk->attr;
	return 0;
}

int sdm_defaultcapflags(unsigned int *flags)
{
	*flags = SDM_CAP_MULTIDEV | SDM_CAP_RPCRPAIR;
	return 0;
}

/* the cache, if it holds a sector from start up to end */
static inline void sdm_invalidate_sector_cache(struct sdm_disk_info *disk,
					       unsigned int start, unsigned int end)
{
	if (disk->cache_valid && disk->cache_sector >= start && disk->cache_sector < end)
		disk->cache_valid = 0;
}

static inline int sdm_disk_read_sectors(struct sdm_disk_info *disk, unsigned int sector,
					void *buf, unsigned int count)
{
	if (disk->read_sectors == NULL)
		return 0;
	return disk->read_sectors(disk, sector, buf, count);
}

static inline int sdm_disk_write_sectors(struct sdm_disk_info *disk, unsigned int sector,
					 const void *buf, unsigned int count)
{
	if (disk->write_sectors == NULL)
		return 0;
	if (buf != disk->cache)
		sdm_invalidate_sector_cache(disk, sector, sector + count);
	return disk->write_sectors(disk, sector, buf, count);
}

static inline int sdm_disk_erase_sectors(struct sdm_disk_info *disk, unsigned int sector,
					 unsigned int count)
{
	if (disk->erase_sectors == NULL)
		return 0;
	sdm_invalidate_sector_cache(disk, sector, sector + count);
	return disk->erase_sectors(disk, sector, count);
}

static int sdm_read_sector_cache(struct sdm_disk_info *disk, unsigned int sector)
{
	int ret;

	if (disk->cache_valid && disk->cache_sector == sector)
		return 0;

	ret = sdm_disk_read_sectors(disk, sector, disk->cache, 1);
	if (ret != 0) {
		disk->cache_valid = 0;
		return ret;
	}
	disk->cache_valid = 1;
	disk->cache_sector = sector;
	return 0;
}

void sdm_invalidate_sector_cache_all_disk(void)
{
	int i;

	for (i = 0; i < sdm.numdev; i++) {
		if (sdm_isvalid_dev(i) == 0)
			sdm_disks[i].disk->cache_valid = 0;
	}
}

static void *sdm_get_sector_cache(struct sdm_disk_info *disk)
{
	void *cache;

	if (disk->cache == NULL) {
		cache = sdm_alloc_buf(disk, disk->sector_size);
		if (cache == NULL)
			printk("cannot alloc sector cache\n");
		disk->cache_valid = 0;
		disk->cache = cache;
	}
	return disk->cache;
}

int sdm_printcapflags(unsigned int flags)
{
	int i;
	int first = 1;

	printk("Flags: ");
	for (i = 0; i < 32; i++) {
		if (flags & (1 << i)) {
			if (sdm_capflag_names[i] != NULL) {
				if (!first)
					printk(", ");
				printk("%s", sdm_capflag_names[i]);
			}
			first = 0;
		}
	}
	printk("\n");
	return 0;
}

int sdm_devlist(void)
{
	struct sdm_disk_info *disk;
	int i;

	printk("SDM devices: \n");
	for (i = 0; i < SDM_MAX_DISKS; i++) {
		if (sdm_isvalid_dev(i) != 0)
			continue;
		disk = sdm_disks[i].disk;
		printk("%d: %s\n", i, disk->name);
		printk("    description   : %s\n", disk->description);
		printk("    sector size   : 0x%x\n", disk->sector_size);
		printk("    start sector  : 0x%x\n", disk->start_sector);
		printk("    total sectors : 0x%x\n", disk->total_sectors);
		printk("    total size    : 0x%x\n", disk->total_sectors * disk->sector_size);
		printk("\n");
	}
	return 0;
}

static int sdm_check_dev(int devindex)
{
	int ret;

	ret = sdm_isvalid_dev(devindex);
	if (ret != 0)
		printk("Device number(%d) is invalid\n", devindex);
	return ret;
}

static int sdm_init_disk(int devindex)
{
	struct sdm_disk *d = &sdm_disks[devindex];

	if (sdm_check_dev(devindex) != 0)
		return -1;
	if (d->initialized == 1)
		return 0;
	if (d->disk->init != NULL && d->disk->init(d->disk) != 0)
		return -1;
	d->initialized = 1;
	return 0;
}

int sdm_query_sectorsize(int devindex)
{
	if (sdm_init_disk(devindex) != 0)
		return -1;
	return sdm_disks[devindex].disk->sector_size;
}

#ifdef __KERNEL__
/* tables since version 2.4 sum their header */
#define SDM_TABLE_HAS_HEADER_CKSUM(table) \
	((table)->version > 2 || ((table)->version == 2 && (table)->revision > 3))
#else
/* a table format: version and revision */
struct sdm_table_format {
	unsigned char version;
	unsigned char revision;
};

/* the table is of format or a later one */
static int sdm_table_since(struct sdm_table *table, const struct sdm_table_format *format)
{
	if (table->version > format->version)
		return 1;
	if (table->version != format->version)
		return 0;
	return table->revision >= format->revision;
}

/* tables since version 2.4 sum their header */
#define SDM_TABLE_HAS_HEADER_CKSUM(table) \
	sdm_table_since(table, &(struct sdm_table_format){ 2, 4 })
#endif

static inline unsigned int sdm_header_cksum(struct sdm_table *table)
{
	unsigned int saved = table->header_checksum;
	unsigned int cksum;

	table->header_checksum = SDM_HEADER_CKSUM_SEED;
	cksum = ~sdm_linux_crc32(~0, table, sizeof(*table));
	table->header_checksum = saved;
	return cksum;
}

int sdm_check_table(struct sdm_table *table)
{
	if (table == NULL || table->magic != SDM_MAGIC || table->version < 2 ||
	    table->max_descs != sdm.max_descs)
		return -1;
	if (SDM_TABLE_HAS_HEADER_CKSUM(table) &&
	    sdm_header_cksum(table) != table->header_checksum &&
	    table->header_checksum != ~0)
		return -1;
	if (~sdm_linux_crc32(~0, table->desc, sdm.table_size - sizeof(*table)) !=
	    table->checksum)
		return -1;
	return 0;
}

void sdm_make_table_checksum(struct sdm_table *table)
{
	if (table == NULL || !SDM_TABLE_HAS_HEADER_CKSUM(table))
		return;

	table->header_checksum = SDM_HEADER_CKSUM_SEED;
	table->header_checksum = ~sdm_linux_crc32(~0, table, sizeof(*table));
}

static int sdm_update_table(int full)
{
	struct sdm_table *table = sdm.table;

	table->checksum = ~sdm_linux_crc32(~0, table->desc, sdm.table_size - sizeof(*table));
	sdm_make_table_checksum(table);
	return 0;
}

int sdm_query_devindex_by_devname(const char *name)
{
	int i;

	for (i = 0; i < SDM_MAX_DISKS; i++) {
		if (sdm_isvalid_dev(i) == 0 &&
		    strncmp(sdm_disks[i].disk->name, name, SDM_NAME_LEN - 1) == 0)
			return i;
	}
	return -1;
}

static struct sdm_image_desc *sdm_find_image(const char *name)
{
	struct sdm_table *table = sdm.table;
	struct sdm_image_desc *desc;
	unsigned int i;

	if (name == NULL)
		return NULL;

	desc = table->desc;
	for (i = 0; i != table->max_descs; i++, desc++) {
		if (desc->magic == SDM_MAGIC && strncmp(name, desc->name, SDM_NAME_LEN - 1) == 0)
			return desc;
	}
	return NULL;
}

static int sdm_load_table(void);

/* the first sector at or after start where count sectors are free on the disk */
static inline unsigned int sdm_find_free_sectors(int devindex, unsigned int start,
					  unsigned int count)
{
	struct sdm_image_desc *desc;
	unsigned int next;

	for (;;) {
		next = start;
		for (desc = sdm.table->desc; desc < &sdm.table->desc[sdm.table->max_descs];
		     desc++) {
			if (desc->magic != SDM_MAGIC || desc->devindex != devindex)
				continue;
			if (next < desc->start_sector + desc->num_sectors &&
			    next + count - 1 >= desc->start_sector)
				next = desc->start_sector + desc->num_sectors;
		}
		if (next == start)
			return next;
		start = next;
	}
}

int __sdm_create(const char *name, int devindex, unsigned int length,
		 unsigned int img_size, unsigned int *mem_addr_p, unsigned int *start_p,
		 unsigned int *exec_addr_p, unsigned int *entry_addr_p, int no_erase,
		 int no_copy, unsigned int type)
{
	struct sdm_table *table;
	struct sdm_image_desc *desc;
	struct sdm_disk_info *disk;
	unsigned int mem_addr, exec_addr, entry_addr;
	int start_set, exec_addr_set, entry_addr_set;
	unsigned int start;
	unsigned int sector_size, num_sectors, data_sectors, disk_start;
	unsigned int sector, i;
	void *buf;
	int ret;

	if (sdm_load_table() != 0)
		return -1;
	table = sdm.table;

	if (name == NULL) {
		printk("image name is not specified\n");
		return -1;
	}
	if (strlen(name) > SDM_NAME_LEN - 1) {
		printk("Name is too long, must be less than %d chars\n", SDM_NAME_LEN);
		return -1;
	}

	mem_addr = mem_addr_p != NULL ? *mem_addr_p : 0;
	if (start_p != NULL) {
		start = *start_p;
		start_set = 1;
	} else {
		start = 0;
		start_set = 0;
	}
	if (exec_addr_p != NULL) {
		exec_addr = *exec_addr_p;
		exec_addr_set = 1;
	} else {
		exec_addr = 0;
		exec_addr_set = 0;
	}
	if (entry_addr_p != NULL) {
		entry_addr = *entry_addr_p;
		entry_addr_set = 1;
	} else {
		entry_addr = 0;
		entry_addr_set = 0;
	}

	desc = sdm_find_image(name);
	if (desc != NULL) {
		if (desc->protect == 1) {
			printk("image '%s' is protected\n", name);
			return -1;
		}
		devindex = desc->devindex;
		if (sdm_check_dev(devindex) != 0)
			return -1;
		disk = sdm_disks[devindex].disk;
		if (length == 0) {
			length = disk->sector_size * desc->num_sectors;
		} else if (length > desc->num_sectors * disk->sector_size) {
			printk("Image found, but LENGTH is incorrect (0x%x > 0x%x)\n",
			       length, desc->num_sectors * disk->sector_size);
			return -1;
		}
		if (!exec_addr_set) {
			exec_addr = mem_addr_p != NULL ? *mem_addr_p : desc->mem_addr;
			exec_addr_set = 1;
		}
		if (!entry_addr_set) {
			entry_addr = mem_addr_p != NULL ? *mem_addr_p : desc->entry_point;
			entry_addr_set = 1;
		}
		if (!start_set) {
			start = desc->start_sector;
			start_set = 1;
		} else if (desc->start_sector != start) {
			printk("Image found, but DISK start sector incorrect\n");
			return -1;
		}
	} else {
		if (sdm_check_dev(devindex) != 0)
			return -1;
		disk = sdm_disks[devindex].disk;
		desc = table->desc;
		for (i = 0; i != table->max_descs; i++, desc++) {
			if (desc->magic != SDM_MAGIC)
				break;
		}
		if (i == table->max_descs) {
			printk("image descriptor full\n");
			return -1;
		}
	}

	if (length == 0) {
		printk("length is not specified\n");
		return -1;
	}
	if (img_size == 0)
		img_size = length;
	sector_size = disk->sector_size;
	num_sectors = (length + sector_size - 1) / sector_size;
	if (num_sectors * sector_size < img_size) {
		printk("Invalid DISK image size/length combination\n");
		return -1;
	}

	if (start_set) {
		disk_start = disk->start_sector;
		if (start < disk_start || start >= disk_start + disk->total_sectors ||
		    num_sectors > disk_start + disk->total_sectors - start) {
			printk("Invalid image 0x%x-0x%x\n", start, start + num_sectors - 1);
			printk("   valid range is ");
			if (disk->start_sector != disk_start)
				printk("0x%x-0x%x", disk->start_sector, disk_start - 1);
			if (disk_start != disk->start_sector + num_sectors) {
				if (disk->start_sector != disk_start)
					printk(", ");
				printk("0x%x-0x%x", disk_start,
				       disk->start_sector + disk->total_sectors - 1);
			}
			printk("\n");
			return -1;
		}
	} else {
		struct sdm_disk_info *d = sdm_disks[devindex].disk;

		start = sdm_find_free_sectors(devindex, d->start_sector, num_sectors);
		if (start + num_sectors > d->start_sector + d->total_sectors) {
			printk("Can't locate %x(%d) sectors free in DISK\n",
			       (length + sector_size - 1) / sector_size,
			       (length + sector_size - 1) / sector_size);
			return -1;
		}
	}

	data_sectors = img_size / sector_size;
	if (!no_erase && data_sectors < num_sectors) {
		if (sdm_init_disk(devindex) != 0)
			return -1;

		switch (disk->type) {
		case 2:
		case 3:
		case 4:
			ret = sdm_disk_erase_sectors(disk, start + data_sectors,
						     num_sectors - data_sectors);
			if (ret < 0) {
				printk("Error erasing from 0x%x (%d)\n", start, ret);
				return -1;
			}
			break;
		case 1:
		case 5:
		case 6:
		case 7:
		case 8:
			buf = sdm_alloc_buf(disk, disk->sector_size);
			if (buf == NULL) {
				printk("cannot alloc buffer.\n");
				return -1;
			}
			memset(buf, 0xff, disk->sector_size);
			sector = start + data_sectors;
			for (i = data_sectors; i < num_sectors; i++, sector++)
				sdm_disk_write_sectors(disk, sector, buf, 1);
			sdm_free_buf(disk, buf, disk->sector_size);
			break;
		default:
			printk("unknown SDM device type!\n");
			return -1;
		}
	}

	memset(desc, 0, sizeof(*desc));
	strcpy(desc->name, name);
	desc->start_sector = start;
	desc->devindex = devindex;
	desc->mem_addr = exec_addr_set ? exec_addr : mem_addr;
	desc->num_sectors = num_sectors;
	desc->entry_point = entry_addr_set ? entry_addr : mem_addr;
	desc->data_length = img_size;
	desc->magic = SDM_MAGIC;
	desc->type = type;
	return 0;
}

int sdm_create(const char *name, int devindex, unsigned int length, unsigned int img_size,
	       unsigned int *mem_addr_p, unsigned int *start_p, unsigned int *exec_addr_p,
	       unsigned int *entry_addr_p, int no_erase, int no_copy, unsigned int type)
{
	int ret;

	ret = __sdm_create(name, devindex, length, img_size, mem_addr_p, start_p,
			   exec_addr_p, entry_addr_p, no_erase, no_copy, type);
	if (ret != 0)
		return ret;
	return sdm_update_table(0);
}

static inline int create_region(const struct sdm_region *region)
{
	struct sdm_image_desc *desc;
	unsigned int sector_size, length, start;
	int devindex;

	if (sdm_lookup(region->name) != NULL)
		return 0;
	devindex = region->devindex;
	if (sdm_isvalid_dev(devindex) != 0)
		return 0;

	sector_size = sdm_disks[devindex].disk->sector_size;
	length = region->length;
	start = (region->offset & ~(sector_size - 1)) / sector_size;
	if (__sdm_create(region->name, region->devindex, roundup(length, sector_size),
			 roundup(length, sector_size), NULL,
			 region->offset != 0 ? &start : NULL, NULL, NULL, 1, 0,
			 SDM_IMAGE_TYPE_REGION) != 0) {
#ifndef __KERNEL__
#line 796	/* NBL's sdm.c */
#endif
		SDM_ERR("__sdm_create failed (%s)\n", region->name);
		return -1;
	}
	if (region->protect) {
		desc = sdm_find_image(region->name);
		if (desc == NULL) {
#ifndef __KERNEL__
#line 804
#endif
			SDM_ERR("failed to protect %s\n", region->name);
			return -1;
		}
		desc->protect = 1;
	}
	return 0;
}

static int sdm_init_table(int full)
{
	struct sdm_table *table = sdm.table;
	int version = table->version;
	int revision = table->revision;
	unsigned int capflags = table->capflags;
	const struct sdm_region *region;
	int i;
	int ret;

	if (full) {
		memset(table, 0xff, sdm.table_size);
		table->version = SDM_TABLE_VERSION;
		table->revision = SDM_TABLE_REVISION;
		sdm_defaultcapflags(&table->capflags);
		table->capflags = ~table->capflags;
	} else {
		memset(table, 0xff, sizeof(*table));
		for (i = 0; i < (int)sdm.max_descs; i++) {
			if (table->desc[i].protect != 1)
				memset(&table->desc[i], 0xff, sizeof(table->desc[i]));
		}
		table->version = version;
		table->revision = revision;
		table->capflags = capflags;
	}
	table->magic = SDM_MAGIC;
	table->checksum = ~sdm_linux_crc32(~0, table->desc, sdm.table_size - sizeof(*table));
	table->max_descs = sdm.max_descs;

	if (sdm.target != NULL && sdm.target->init_table != NULL) {
		ret = sdm.target->init_table(sdm.table, full);
		if (ret != SDM_TARGET_DEFAULT)
			return ret;
	}
	if (sdm.target == NULL)
		return 0;
	region = sdm.target->regions;
	if (region == NULL)
		return 0;
	for (; region->name[0] != '\0'; region++) {
		if (create_region(region) != 0)
			return -1;
	}
	return 0;
}

static int sdm_load_table(void)
{
	int ret;

	if (sdm.state == SDM_STATE_LOADED)
		return 0;
	if (sdm.state == SDM_STATE_FAILED)
		return -1;

	if (sdm.numdev == 0) {
		printk("no device is registered as SDM device\n");
		return -1;
	}

	if (sdm.target != NULL && sdm.target->init != NULL && sdm.target->init() != 0)
		return -1;
	ret = 0;
	if (sdm.target != NULL && sdm.target->read_table != NULL) {
		if (sdm.target->read_table(0, sdm.table, 0, sdm.table_size, 0) != 0) {
			printk("# cannot read sdm table\n");
			ret = -1;
		}
	} else {
		sdm.table->magic = 0;
	}

	if (ret == 0 && sdm_check_table(sdm.table) != 0) {
		sdm.state = SDM_STATE_LOADED;
		if (sdm_init_table(1) != 0 || sdm_update_table(1) != 0) {
			printk("failed\n");
			ret = -1;
		}
	}
	if (ret == 0) {
		sdm.state = SDM_STATE_LOADED;
		return 0;
	}

	/* a table that could not be read or initialized is freed, and never loaded again */
	if (sdm.table != NULL) {
		sdm_free_table(sdm.table, sdm.alloc_size);
		sdm.table = NULL;
	}
	sdm.state = SDM_STATE_FAILED;
	return -1;
}

int sdm_partition_erase(struct sdm_image_desc *desc, unsigned int offset,
			unsigned int count)
{
	struct sdm_disk_info *disk;
	unsigned int sector_size, first, i;
	void *buf;
	int ret;

	if (sdm_load_table() != 0)
		return -1;
	if (sdm_init_disk(desc->devindex) != 0)
		return -1;

	disk = sdm_disks[desc->devindex].disk;
	sector_size = disk->sector_size;
	first = (offset + sector_size - 1) / sector_size;
	if (first + count > desc->num_sectors)
		return -1;

	switch (disk->type) {
	case 1:
	case 5:
	case 6:
	case 7:
	case 8:
		buf = sdm_alloc_buf(disk, sector_size);
		if (buf == NULL) {
			printk("cannot alloc buffer.\n");
			return -1;
		}
		memset(buf, 0xff, disk->sector_size);
		ret = -1;
		for (i = 0; i != count; i++) {
			ret = sdm_disk_write_sectors(disk, desc->start_sector + first + i, buf, 1);
			if (ret != 0)
				break;
		}
		sdm_free_buf(disk, buf, disk->sector_size);
		return ret;
	default:
		return sdm_disk_erase_sectors(disk, desc->start_sector + first, count);
	}
}

static int __sdm_partition_write(struct sdm_image_desc *desc, unsigned int offset,
				 const void *buf, unsigned int len, int direct)
{
	struct sdm_disk_info *disk;
	unsigned int sector_size, pos, end, head, tail, sector, last, n;
	void *cache;

	if (sdm_load_table() != 0)
		return -1;
	if (sdm_init_disk(desc->devindex) != 0)
		return -1;

	disk = sdm_disks[desc->devindex].disk;
	sector_size = disk->sector_size;
	if (offset > desc->data_length || len > desc->data_length - offset)
		return -1;
	pos = offset + desc->start_sector * sector_size;
	if (pos < sector_size * disk->start_sector)
		return -1;
	end = sector_size * (disk->start_sector + disk->total_sectors);
	if (pos >= end || len > end - pos)
		return -1;

	if (direct && disk->write != NULL) {
		if (disk->write(disk, pos, buf, len) != 0)
			return -1;
		return 0;
	}

	head = pos % sector_size;
	tail = (pos + len) % sector_size;
	cache = NULL;
	if (head | tail) {
		cache = sdm_get_sector_cache(disk);
		if (cache == NULL)
			return -1;
	}
	sector = pos / sector_size;
	last = (pos + len) / sector_size;

	if (head) {
		n = sector == last ? tail - head : sector_size - head;
		if (sdm_read_sector_cache(disk, sector) != 0)
			return -1;
		memcpy(cache + head, buf, n);
		if (!direct && sdm_disk_erase_sectors(disk, sector, 1) != 0)
			return -1;
		if (sdm_disk_write_sectors(disk, sector, cache, 1) != 0)
			return -1;
		if (sector == last)
			return 0;
		sector++;
		buf += n;
	}
	if (sector < last) {
		if (!direct && sdm_disk_erase_sectors(disk, sector, last - sector) != 0)
			return -1;
		if (sdm_disk_write_sectors(disk, sector, buf, last - sector) != 0)
			return -1;
		buf += sector_size * (last - sector);
	}
	if (tail) {
		if (sdm_read_sector_cache(disk, last) != 0)
			return -1;
		memcpy(cache, buf, tail);
		if (!direct && sdm_disk_erase_sectors(disk, last, 1) != 0)
			return -1;
		if (sdm_disk_write_sectors(disk, last, cache, 1) != 0)
			return -1;
	}
	return 0;
}

int sdm_partition_write(struct sdm_image_desc *desc, unsigned int offset, const void *buf,
			unsigned int len)
{
	return __sdm_partition_write(desc, offset, buf, len, 1);
}

int sdm_partition_read(struct sdm_image_desc *desc, unsigned int offset, void *buf,
		       unsigned int len)
{
	struct sdm_disk_info *disk;
	unsigned int sector_size, pos, end, head, tail, sector, last, n;
	void *cache;

	if (sdm_load_table() != 0)
		return -1;
	if (sdm_init_disk(desc->devindex) != 0)
		return -1;

	disk = sdm_disks[desc->devindex].disk;
	sector_size = disk->sector_size;
	if (offset > desc->data_length || len > desc->data_length - offset)
		return -1;
	pos = offset + desc->start_sector * sector_size;
	if (pos < sector_size * disk->start_sector)
		return -1;
	end = sector_size * (disk->start_sector + disk->total_sectors);
	if (pos >= end || len > end - pos)
		return -1;

	if (disk->read != NULL) {
		if (disk->read(disk, pos, buf, len) != 0)
			return -1;
		return 0;
	}

	head = pos % sector_size;
	tail = (pos + len) % sector_size;
	if (head | tail) {
		cache = sdm_get_sector_cache(disk);
		if (cache == NULL)
			return -1;
	} else {
		cache = NULL;
	}
	sector = pos / sector_size;
	last = (pos + len) / sector_size;

	if (head) {
		n = sector == last ? tail - head : sector_size - head;
		if (sdm_read_sector_cache(disk, sector) != 0)
			return -1;
		memcpy(buf, cache + head, n);
		if (sector == last)
			return 0;
		sector++;
		buf += n;
	}
	if (sector < last) {
		if (sdm_disk_read_sectors(disk, sector, buf, last - sector) != 0)
			return -1;
		buf += sector_size * (last - sector);
	}
	if (tail) {
		if (sdm_read_sector_cache(disk, last) != 0)
			return -1;
		memcpy(buf, cache, tail);
	}
	return 0;
}

struct sdm_disk_info *sdm_get_disk_info(int devindex)
{
	if (sdm_load_table() != 0 || sdm_init_disk(devindex) != 0)
		return NULL;
	return sdm_disks[devindex].disk;
}

int sdm_getcapflags(unsigned int *flags)
{
	struct sdm_table *table = sdm.table;

	if (sdm_load_table() != 0)
		return -1;
	*flags = ~table->capflags;
	return 0;
}

int sdm_iscapable(unsigned int flag)
{
	unsigned int flags;

	if (sdm_getcapflags(&flags) != 0)
		return 0;
	return (flag & flags) != 0;
}

int sdm_version(int *version, int *revision)
{
	struct sdm_table *table = sdm.table;

	if (sdm_load_table() != 0)
		return -1;
	*version = table->version;
	*revision = table->revision;
	if (*revision < 0)
		*revision = 0;
	return 0;
}

int sdm_chkversion(void)
{
	int version, revision;
	unsigned int defflags, flags;

	if (sdm_version(&version, &revision) != 0)
		return -1;

	if (version > SDM_TABLE_VERSION - 1 &&
	    (version > SDM_TABLE_VERSION || revision > SDM_TABLE_REVISION))
		printk("warning: this tool seems obsolete, SDM table has newer version number.\n"
		       "         check if newer tool is available.\n");

	sdm_defaultcapflags(&defflags);
	sdm_getcapflags(&flags);
	if ((flags & defflags) != flags)
		printk("warning: the SDM table has capability flag(s) which is not supported by this tool.\n"
		       "         SDM table may be corrupted by further use of this tool!\n");
	return 0;
}

int sdm_query_tabindex_by_imgname(const char *name)
{
	struct sdm_table *table;
	struct sdm_image_desc *desc;
	unsigned int i;

	if (sdm_load_table() != 0)
		return -1;

	table = sdm.table;
	desc = table->desc;
	for (i = 0; i != table->max_descs; i++, desc++) {
		if (desc->magic == SDM_MAGIC && strncmp(name, desc->name, SDM_NAME_LEN - 1) == 0)
			return i;
	}
	return -1;
}

int sdm_query_devindex_by_imgname(const char *name)
{
	struct sdm_image_desc *desc;

	if (sdm_load_table() != 0)
		return -1;
	desc = sdm_find_image(name);
	if (desc == NULL)
		return -1;
	return desc->devindex;
}

int sdm_chpart(int devindex, unsigned int size)
{
	unsigned int start, end, num_sectors, i;
	struct sdm_disk_info *disk;
	struct sdm_table *table;
	int ret;

	if (sdm_load_table() != 0)
		return -1;
	if (sdm_init_disk(devindex) != 0)
		return -1;

	disk = sdm_disks[devindex].disk;
	table = sdm.table;
	if (disk->chpart == NULL) {
		printk("not supported\n");
		return -1;
	}

	start = disk->start_sector;
	end = start + sdm.reserved_sectors;
	for (i = 0; i != table->max_descs; i++) {
		if (table->desc[i].magic == SDM_MAGIC &&
		    end < table->desc[i].start_sector + table->desc[i].num_sectors)
			end = table->desc[i].start_sector + table->desc[i].num_sectors;
	}
	num_sectors = (size + disk->sector_size - 1) / disk->sector_size;
	if (start + num_sectors < end)
		num_sectors = end - start;

	ret = disk->chpart(disk, num_sectors);
	if (ret < 0) {
		printk("Error changing parition size to 0x%x (%d)\n", num_sectors, ret);
		return -1;
	}
	return 0;
}

int sdm_setparam(const char *name, int param, unsigned long value)
{
	struct sdm_image_desc *desc;
	char newname[SDM_NAME_LEN];
	unsigned int len;

	if (sdm_load_table() != 0)
		return -1;

	desc = sdm_find_image(name);
	if (desc == NULL) {
		printk("No image '%s' found\n", name);
		return -1;
	}
	if (desc->protect == 1) {
		printk("image '%s' is protected\n", name);
		return -1;
	}

	switch (param) {
	case SDM_PARAM_MEM_ADDR:
		desc->mem_addr = value;
		break;
	case SDM_PARAM_ENTRY_POINT:
		desc->entry_point = value;
		break;
	case SDM_PARAM_NAME:
		len = strlen((const char *)value);
		if (len >= SDM_NAME_LEN - 1)
			len = SDM_NAME_LEN - 1;
		strncpy(newname, (const char *)value, len);
		newname[len] = '\0';
		if (sdm_find_image(newname) != NULL) {
			printk("SDM image \"%s\" already exists\n", newname);
			return -1;
		}
		memset(desc->name, 0, sizeof(desc->name));
		strncpy(desc->name, newname, len);
		desc->name[len] = '\0';
		break;
	case SDM_PARAM_PROTECT:
		if (value > 1)
			return -1;
		desc->protect = value;
		break;
	default:
		printk("Unknown param %d\n", param);
		return -1;
	}
	return sdm_update_table(0);
}

int sdm_getparam(const char *name, int param, void *value)
{
	struct sdm_image_desc *desc;

	if (sdm_load_table() != 0)
		return -1;

	desc = sdm_find_image(name);
	if (desc == NULL) {
		printk("No image '%s' found\n", name);
		return -1;
	}

	switch (param) {
	case SDM_PARAM_MEM_ADDR:
		*(unsigned int *)value = desc->mem_addr;
		break;
	case SDM_PARAM_ENTRY_POINT:
		*(unsigned int *)value = desc->entry_point;
		break;
	case SDM_PARAM_NUM_SECTORS:
		*(unsigned int *)value = desc->num_sectors;
		break;
	case SDM_PARAM_DATA_LENGTH:
		*(unsigned int *)value = desc->data_length;
		break;
	case SDM_PARAM_TYPE:
		*(unsigned int *)value = desc->type;
		break;
	case SDM_PARAM_DEVICE:
		*(unsigned char *)value = desc->devindex;
		break;
	case SDM_PARAM_CHECKSUM:
		*(unsigned int *)value = desc->checksum;
		break;
	case SDM_PARAM_PROTECT:
		*(unsigned int *)value = desc->protect;
		break;
	default:
		printk("Unknown param %d\n", param);
		return -1;
	}
	return 0;
}

int sdm_init(int full)
{
	if (sdm_load_table() != 0)
		return -1;
	sdm_init_table(full);
	return sdm_update_table(full);
}

struct sdm_image_desc *sdm_lookup(const char *name)
{
	if (sdm_load_table() != 0)
		return NULL;
	return sdm_find_image(name);
}

int sdm_get_imgname(int index, char *name)
{
	struct sdm_image_desc *desc;

	if (sdm_load_table() != 0 || index < 0)
		return -1;
	desc = &sdm.table->desc[index];
	if (index >= sdm.table->max_descs || desc->magic != SDM_MAGIC)
		return -1;
	memcpy(name, desc->name, SDM_NAME_LEN);
	return 0;
}

int sdm_register_target(int numdev, int master, int max_descs, struct sdm_target *target)
{
	if (numdev > SDM_MAX_DISKS)
		return -1;
	if (master >= numdev)
		return -1;
	if (max_descs <= 0)
		max_descs = SDM_DEFAULT_MAX_DESCS;

	memset(sdm_disks, 0, sizeof(sdm_disks));
	memset(&sdm, 0, sizeof(sdm));
	sdm.numdev = numdev;
	sdm.master = master;
	sdm.target = target;
	sdm.reserved_sectors = 0;
	sdm.alloc_size = sizeof(struct sdm_table) + max_descs * sizeof(struct sdm_image_desc);
	sdm.state = -1;
	sdm.max_descs = max_descs;
	sdm.table_size = sizeof(struct sdm_table) + max_descs * sizeof(struct sdm_image_desc);
	sdm.table = sdm_alloc_table(sdm.alloc_size);
	if (sdm.table == NULL) {
		printk("# cannot allocate sdm table\n");
		return -1;
	}
	return 0;
}

int sdm_register(struct sdm_disk_info *disks, int numdev, int master, int max_descs,
		 struct sdm_target *target)
{
	int i;

	if (numdev > SDM_MAX_DISKS)
		return -1;
	if (master >= numdev)
		return -1;

	memset(sdm_disks, 0, sizeof(sdm_disks));
	memset(&sdm, 0, sizeof(sdm));
	sdm.state = -1;
	for (i = 0; i < numdev; i++, disks++) {
		if (disks->name[0] != '\0') {
			sdm_disks[i].disk = disks;
			sdm_disks[i].chunk_sectors = (SDM_CHUNK_SIZE + disks->sector_size - 1) /
						     disks->sector_size;
		}
	}
	if (max_descs <= 0)
		max_descs = SDM_DEFAULT_MAX_DESCS;

	sdm.numdev = numdev;
	sdm.target = target;
	sdm.master = master;
	sdm.reserved_sectors = 0;
	sdm.alloc_size = sizeof(struct sdm_table) + max_descs * sizeof(struct sdm_image_desc);
	sdm.max_descs = max_descs;
	sdm.table_size = sizeof(struct sdm_table) + max_descs * sizeof(struct sdm_image_desc);
	sdm.table = sdm_alloc_table(sdm.alloc_size);
	if (sdm.table == NULL) {
		printk("# cannot allocate sdm table\n");
		return -1;
	}
	return 0;
}

int sdm_unregister(void)
{
	int i;

	if (sdm.table != NULL) {
		sdm_free_table(sdm.table, sdm.alloc_size);
		sdm.table = NULL;
	}
	for (i = 0; i < sdm.numdev; i++)
		sdm_disks[i].disk = NULL;
	sdm.state = -1;
	sdm.numdev = 0;
	return 0;
}

int sdm_compare(const char *name, const void *buf, unsigned int len)
{
	struct sdm_image_desc *desc;
	struct sdm_disk *d;
	unsigned int sector, num_sectors, count, bytes, size;
	void *tmp;
	int diff;

	if (sdm_load_table() != 0)
		return -1;

	desc = sdm_find_image(name);
	if (desc == NULL) {
		printk("No image '%s' found\n", name);
		return -1;
	}
	if (sdm_init_disk(desc->devindex) != 0)
		return -1;
	if (len > desc->data_length) {
		printk("length must be smaller than %dbytes\n", desc->data_length);
		return -1;
	}

	d = &sdm_disks[desc->devindex];
	size = d->chunk_sectors * d->disk->sector_size;
	tmp = sdm_alloc_buf(d->disk, size);
	if (tmp == NULL) {
		printk("cannot allocate buffer\n");
		return -1;
	}

	num_sectors = (len + d->disk->sector_size - 1) / d->disk->sector_size;
	sector = desc->start_sector;
	diff = 0;
	while (len != 0) {
		if (num_sectors > d->chunk_sectors) {
			count = d->chunk_sectors;
			bytes = d->disk->sector_size * count;
		} else {
			count = num_sectors;
			bytes = len;
		}
		num_sectors -= count;
		len -= bytes;
		if (sdm_disk_read_sectors(d->disk, sector, tmp, count) < 0) {
			sdm_free_buf(d->disk, tmp, size);
			return -1;
		}
		sector += count;
		diff = memcmp(tmp, buf, bytes);
		buf += bytes;
		if (diff != 0)
			break;
	}
	sdm_free_buf(d->disk, tmp, size);
	if (diff != 0)
		return -1;
	return 0;
}

int sdm_load(const char *name, unsigned int *mem_addr_p, int show_cksum, int decompress,
	     unsigned int *entry_p)
{
	struct sdm_image_desc *desc;
	unsigned int mem_addr;
#ifndef __KERNEL__
	unsigned int cksum;
#endif

	if (sdm_load_table() != 0)
		return -1;

	desc = sdm_find_image(name);
	if (desc == NULL) {
		printk("No image '%s' found\n", name);
		return -1;
	}
	if (sdm_init_disk(desc->devindex) != 0)
		return -1;

	mem_addr = mem_addr_p != NULL ? *mem_addr_p : desc->mem_addr;
	if (sdm_disk_read_sectors(sdm_disks[desc->devindex].disk, desc->start_sector,
				  (void *)mem_addr, desc->num_sectors) < 0)
		return -1;
#ifndef __KERNEL__
	/* NBL sums what it loaded: shown, and checked, if show_cksum */
	cksum = ~sdm_linux_crc32(~0, (void *)mem_addr, desc->data_length);
	if (show_cksum)
		printk("Checksum: 0x%x\n", cksum);
	if (desc->checksum != 0 && cksum != desc->checksum) {
		printk("** Warning - checksum failure.  stored: 0x%x, computed: 0x%x\n",
		       desc->checksum, cksum);
		if (show_cksum)
			return -1;
	}
#endif
	if (entry_p != NULL)
		*entry_p = desc->entry_point;
	return desc->data_length;
}

int sdm_list(int verbose)
{
	struct sdm_table *table;
	struct sdm_image_desc *desc;
	unsigned int i;
	int devindex;

	if (sdm_load_table() != 0)
		return -1;

	table = sdm.table;
	desc = table->desc;
	for (i = 0; i < table->max_descs; i++, desc++) {
		if (desc->magic != SDM_MAGIC)
			continue;
		devindex = desc->devindex;
		if (sdm_isvalid_dev(devindex) != 0)
			continue;
		printk("sdm%c: %s\n", 'a' + i, desc->name);
		printk("    device      : %d\n", desc->devindex);
		printk("    start sect  : 0x%x\n", desc->start_sector);
		printk("    image size  : 0x%x bytes(0x%x sectors)\n",
		       sdm_disks[devindex].disk->sector_size * desc->num_sectors,
		       desc->num_sectors);
		if (verbose) {
			printk("    data length : 0x%x bytes\n", desc->data_length);
			printk("    memory addr : 0x%x\n", desc->mem_addr);
			printk("    entry point : 0x%x\n", desc->entry_point);
			printk("    checksum    : 0x%x\n", desc->checksum);
			printk("    type        : 0x%08x\n", desc->type);
		}
		printk("    protect     : %s\n", desc->protect == 1 ? "Yes" : "No");
	}
	return 0;
}

int sdm_delete(const char *name)
{
	struct sdm_image_desc *desc;

	if (sdm_load_table() != 0)
		return -1;

	desc = sdm_find_image(name);
	if (desc == NULL) {
		printk("No image '%s' found\n", name);
		return -1;
	}
	if (desc->protect == 1) {
		printk("image '%s' is protected\n", name);
		return -1;
	}
	desc->magic = ~0;
	return sdm_update_table(0);
}

static inline int sdm_alloc_handle(void)
{
	int fd;

	for (fd = 0; fd < SDM_MAX_HANDLES; fd++) {
		if (!sdm_handles[fd].used) {
			memset(&sdm_handles[fd].info, 0, sizeof(sdm_handles[fd].info));
			sdm_handles[fd].used = 1;
			return fd;
		}
	}
	return -1;
}

int sdm_open(const char *name, int mode)
{
	struct sdm_image_desc *desc;
	int fd;

	if (sdm_load_table() != 0)
		return -1;

	desc = sdm_find_image(name);
	if (desc == NULL) {
		printk("SDM image %s not found.\n", name);
		return -1;
	}
	if (sdm_init_disk(desc->devindex) != 0) {
		printk("the device SDM image %s resides on is not initialized.\n", name);
		return -1;
	}

	fd = sdm_alloc_handle();
	if (fd != -1) {
		sdm_handles[fd].info.mode = mode;
		sdm_handles[fd].info.desc = desc;
	}
	return fd;
}

int sdm_write(unsigned int fd, const void *buf, unsigned int len)
{
	struct sdm_handle_info *info;
	unsigned int n;

	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;

	info = &sdm_handles[fd].info;
	n = info->desc->data_length - info->pos;
	if (n >= len)
		n = len;
	if (n == 0)
		return 0;

	if (__sdm_partition_write(info->desc, info->pos, buf, n,
				  (sdm_handles[fd].info.mode & SDM_MODE_DIRECT) != 0) != 0)
		return -1;
	if (!(info->mode & SDM_MODE_NOCRC) && !info->crc_invalid)
		info->crc = ~sdm_linux_crc32(~info->crc, buf, n);
	info->pos += n;
	return n;
}

int sdm_read(unsigned int fd, void *buf, unsigned int len)
{
	struct sdm_handle_info *info;
	unsigned int n;

	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;

	info = &sdm_handles[fd].info;
	n = info->desc->data_length - info->pos;
	if (n >= len)
		n = len;
	if (n == 0)
		return 0;

	if (sdm_partition_read(info->desc, info->pos, buf, n) != 0)
		return -1;
	info->crc_invalid = 1;
	info->pos += n;
	return n;
}

int sdm_sector_size(unsigned int fd)
{
	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;
	return sdm_query_sectorsize(sdm_handles[fd].info.desc->devindex);
}

int sdm_set_protect_mode(unsigned int fd, unsigned int mode)
{
	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used || mode > 1)
		return -1;
	sdm_handles[fd].info.desc->protect = mode;
	return sdm_update_table(0);
}

int sdm_get_protect_mode(unsigned int fd, int *mode)
{
	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;
	*mode = sdm_handles[fd].info.desc->protect == 1;
	return 0;
}

int sdm_setparam_fd(unsigned int fd, int param, unsigned long value)
{
	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;
	return sdm_setparam(sdm_handles[fd].info.desc->name, param, value);
}

int sdm_getparam_fd(unsigned int fd, int param, void *value)
{
	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;
	return sdm_getparam(sdm_handles[fd].info.desc->name, param, value);
}

int sdm_close(unsigned int fd)
{
	struct sdm_handle_info *info;
	struct sdm_disk *d;
	unsigned int crc, sector_size, len, sector, num_sectors, count, bytes;
	void *buf;

	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;

	info = &sdm_handles[fd].info;
	crc = info->desc->checksum;
	d = &sdm_disks[info->desc->devindex];
	sector_size = d->disk->sector_size;

	if (!(sdm_handles[fd].info.mode & SDM_MODE_NOCRC)) {
		if (sdm_handles[fd].info.crc_invalid ||
		    sdm_handles[fd].info.pos != sdm_handles[fd].info.desc->data_length) {
			buf = sdm_alloc_buf(d->disk, sector_size * d->chunk_sectors);
			if (buf != NULL) {
				crc = 0;
				len = info->desc->data_length;
				sector = info->desc->start_sector;
				num_sectors = (len + sector_size - 1) / sector_size;
				while (len != 0) {
					if (num_sectors > d->chunk_sectors) {
						count = d->chunk_sectors;
						bytes = sector_size * count;
					} else {
						count = num_sectors;
						bytes = len;
					}
					num_sectors -= count;
					len -= bytes;
					sdm_disk_read_sectors(d->disk, sector, buf, count);
					sector += count;
					crc = ~sdm_linux_crc32(~crc, buf, bytes);
				}
				sdm_free_buf(d->disk, buf, sector_size * d->chunk_sectors);
			} else {
				printk("failed to alloc buffer for CRC calculation");
			}
		} else {
			crc = sdm_handles[fd].info.crc;
		}
		if (info->desc->checksum != crc) {
			info->desc->checksum = crc;
			if (sdm_update_table(0) != 0)
				return -1;
		}
	}
	sdm_handles[fd].used = 0;
	return 0;
}

off_t sdm_seek(unsigned int fd, off_t offset, int whence)
{
	struct sdm_handle_info *info;
	long long pos;

	if (fd >= SDM_MAX_HANDLES || !sdm_handles[fd].used)
		return -1;

	info = &sdm_handles[fd].info;
	switch (whence) {
	case 0:
		pos = offset;
		break;
	case 1:
		pos = sdm_handles[fd].info.pos + (long long)offset;
		break;
	case 2:
		pos = sdm_handles[fd].info.desc->data_length + (long long)offset;
		break;
	default:
		return -1;
	}
	if (pos < 0 || pos > info->desc->data_length)
		return -1;
	info->crc_invalid = 1;
	info->pos = pos;
	return pos;
}

int sdm_erase(unsigned int fd, unsigned int offset, unsigned int count)
{
	struct sdm_image_desc *desc;

	if (fd >= SDM_MAX_HANDLES)
		return -1;
	if (!sdm_handles[fd].used)
		return -1;

	desc = sdm_handles[fd].info.desc;
	if (offset & (sdm_disks[desc->devindex].disk->sector_size - 1))
		return -1;
	return sdm_partition_erase(desc, offset, count);
}

static const char *const sdm_capflag_names[32] = {
	"MultiDev",
	"RootFS",
	"ReserveTableSects",
	"LTL(obsolete)",
	"TableMultiplex",
	"WallPaper",
	"RPCRPAIR",
	"INITRD",
};
