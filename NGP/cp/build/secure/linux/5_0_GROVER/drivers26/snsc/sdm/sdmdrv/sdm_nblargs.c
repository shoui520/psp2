/*
 * sdm_nblargs.c - the SDM info NBL hands to Linux
 *
 * NBL adds its SDM table and disks to NBLArgs under "sdminfo"; sdm_nblargs_init() finds
 * the block and checks it, and the rest of the driver reads the table copy and the disks
 * NBL brought up from it.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/snsc_nblargs.h>

#include "sdmdrv.h"
#include "sdm.h"
#include "sdm_nblargs.h"

static struct sdm_disk_info *sdm_nblargs_disks;
static struct sdm_nblargs *sdm_nblargs;
static struct sdm_table *sdm_nblargs_table;

struct sdm_disk_info *sdm_nblargs_get_disk_info(int devnum)
{
	if (sdm_nblargs == NULL) {
		SDM_ERR("sdm_nblargs isn't initialized.\n");
		return NULL;
	}
	if (devnum < 0 || devnum >= sdm_nblargs->numdev) {
		SDM_ERR("invalid devnum %d\n", devnum);
		return NULL;
	}
	return &sdm_nblargs_disks[devnum];
}

struct sdm_table *sdm_nblargs_get_table(unsigned int *size)
{
	if (sdm_nblargs == NULL) {
		SDM_ERR("sdm_nblargs isn't initialized.\n");
		return NULL;
	}
	if (size != NULL)
		*size = sdm_nblargs->table_size;
	return sdm_nblargs_table;
}

/* the index NBL gave the disk */
int sdm_nblargs_find_disk(const char *diskname)
{
	int devnum;

	if (sdm_nblargs == NULL) {
		SDM_ERR("sdm_nblargs isn't initialized.\n");
		return -EINVAL;
	}
	if (diskname == NULL) {
		SDM_ERR("diskname == NULL\n");
		return -EINVAL;
	}

	for (devnum = 0; devnum < sdm_nblargs->numdev; devnum++)
		if (strncmp(sdm_nblargs_disks[devnum].name, diskname, SDM_NAME_LEN) == 0)
			return devnum;
	return -ENODEV;
}

struct sdm_disk_info *sdm_nblargs_find_disk_info(const char *diskname)
{
	struct sdm_disk_info *disk = NULL;
	int devnum;

	devnum = sdm_nblargs_find_disk(diskname);
	if (devnum >= 0) {
		disk = sdm_nblargs_get_disk_info(devnum);
		if (disk == NULL)
			SDM_ERR("failed to sdm_nblargs_get_disk_info()\n");
	}
	return disk;
}

struct sdm_nblargs *sdm_nblargs_get(void)
{
	struct sdm_nblargs *info = sdm_nblargs;

	if (info == NULL)
		SDM_ERR("sdm_nblargs isn't initialized.\n");
	return info;
}

int __init sdm_nblargs_init(void)
{
	struct nblargs_entry entry;
	struct sdm_nblargs *info;

	if (nblargs_get_key(SDM_NBLARGS_KEY, &entry) < 0) {
		SDM_ERR("failed to nblargs_get_key()\n");
		return -ENODEV;
	}
	info = (struct sdm_nblargs *)nbl_to_va(entry.addr);
	if (info == NULL) {
		SDM_ERR("failed to nbl_to_va()\n");
		return -ENODEV;
	}
	if (entry.size < SDM_NBLARGS_MIN_SIZE) {
		SDM_ERR("invalid size %u\n", entry.size);
		return -ENODEV;
	}
	if (info->magic != SDM_NBLARGS_MAGIC) {
		SDM_ERR("invalid magic\n");
		return -ENODEV;
	}
	if (info->version < SDM_NBLARGS_VERSION) {
		SDM_ERR("invalid version\n");
		return -ENODEV;
	}

	sdm_nblargs = info;
	sdm_nblargs_table = (struct sdm_table *)nbl_to_va(entry.addr + info->table_offset);
	sdm_nblargs_disks = (struct sdm_disk_info *)nbl_to_va(entry.addr + info->disks_offset);
	return 0;
}

void __exit sdm_nblargs_cleanup(void)
{
	sdm_nblargs = NULL;
	sdm_nblargs_table = NULL;
	sdm_nblargs_disks = NULL;
}

EXPORT_SYMBOL(sdm_nblargs_get);
