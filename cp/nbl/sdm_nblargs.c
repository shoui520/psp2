/*
 * sdm_nblargs.c - the SDM info NBL hands to Linux
 *
 * NBL's side of sdmdrv's sdm_nblargs.c: the block Linux reads under "sdminfo", built in
 * the NBLArgs param memory (nblargs_param) from the SDM table and its disks: the header,
 * the disks' names, a copy of the table and each disk's description (no buffers or
 * operations: Linux brings its own).
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nblargs.h"
#include "sdm.h"
#include "sdm_nblargs.h"
#include "nbl.h"

#define SDM_NBLARGS_SDMREG_SIZE	0x8000	/* the SDM registry's (sdmreg_get_registry_size()) */

/* the SDM table and disks in NBLArgs; nblargs_add()'s result, or -1 */
int
sdm_nblargs_add(void)
{
	struct sdm_nblargs *info;
	struct sdm_disk_info *disk, *src;
	struct sdm_table *sdm_table;
	char *param, *names, *table, *devname;
	const char *name;
	int numdev, i, ret;
	int table_offset, table_size, disks_offset, disks_size, size;

	param = nblargs_param;
	info = (struct sdm_nblargs *)param;
	memset(info, 0, SDM_NBLARGS_MIN_SIZE);
	info->sdmreg_size = SDM_NBLARGS_SDMREG_SIZE;
	info->magic = SDM_NBLARGS_MAGIC;
	info->version = SDM_NBLARGS_VERSION;
	info->numdev = sdm_get_numdev();
	info->master = sdm_get_master();
	info->names_offset = SDM_NBLARGS_MIN_SIZE;

	names = param + SDM_NBLARGS_MIN_SIZE;
	devname = names;
	numdev = info->numdev;
	for (i = 0; i < numdev; i++) {
		name = sdm_query_devname_by_devindex(i);
		if (name == NULL)
			memset(devname, 0, SDM_NAME_LEN);
		else
			strncpy(devname, name, SDM_NAME_LEN);
		devname += SDM_NAME_LEN;
	}

	table_offset = SDM_NBLARGS_MIN_SIZE + numdev * SDM_NAME_LEN;
	info->table_offset = table_offset;
	table = names + numdev * SDM_NAME_LEN;
	sdm_table = sdm_get_table();
	table_size = sdm_get_table_size();
	memcpy(table, sdm_table, table_size);
	numdev = info->numdev;
	disks_offset = table_offset + table_size;
	disks_size = numdev * sizeof(*disk);
	info->table_size = table_size;
	info->disks_offset = disks_offset;

	disk = (struct sdm_disk_info *)(table + table_size);
	memset(disk, 0, disks_size);
	for (i = 0; i < numdev; i++, disk++) {
		src = sdm_get_disk_info(i);
		if (src == NULL)
			continue;
		snprintf(disk->name, SDM_NAME_LEN, "%s", src->name);
		snprintf(disk->description, SDM_DESCRIPTION_LEN, "%s", src->description);
		disk->type = src->type;
		disk->attr = src->attr;
		disk->memflags = src->memflags;
		disk->sector_size = src->sector_size;
		disk->start_sector = src->start_sector;
		disk->total_sectors = src->total_sectors;
	}
	info->disks_size = disks_size;

	size = disks_offset + disks_size;
	if (size > SDM_NBLARGS_SIZE) {
#line 153
		NBL_ERR("SDM_NBLARGS_SIZE(0x%x) must be >= 0x%x\n", SDM_NBLARGS_SIZE, size);
		return (-1);
	}
	ret = nblargs_add(SDM_NBLARGS_KEY, (u_int32_t)info, size, NULL);
	if (ret < 0) {
#line 159
		NBL_ERR("Failed to add SDM info as an entry of NBLArgs\n");
	}
	return (ret);
}
