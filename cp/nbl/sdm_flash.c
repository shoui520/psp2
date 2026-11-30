/*
 * sdm_flash.c - the SDM disk and the images NBL's target wants in its table
 *
 * One disk, the eMMC's raw partition (sdm_file.c), is the master and keeps the table; the
 * target wants NBL's two copies, its configuration, the boot profile, the SDM registry
 * and the SDM log in every table it initializes, all protected.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "sdm.h"
#include "nbl.h"

static struct sdm_region sdm_flash_regions[] = {
	{ "nbl1",	0, 0x80000, 0, 1 },
	{ "nbl",	0, 0x80000, 0, 1 },
	{ "nblconfig",	0, 0x10000, 0, 1 },
	{ "bootprof",	0, 0x10000, 0, 1 },
	{ "sdmreg",	0, 0x10000, 0, 1 },
	{ "sdmlog",	0, 0x10000, 0, 1 },
	{ "" },
};

static struct sdm_target sdm_flash_target = {
	.regions	= sdm_flash_regions,
};

static struct sdm_disk_info sdm_flash_disk;

int
sdm_register_flash(void)
{

	sdm_file_create_disk_info(&sdm_flash_disk, 0);
	if (sdm_register(&sdm_flash_disk, 1, -1, -1, &sdm_flash_target) < 0) {
#line 376
		NBL_ERR("sdm_register failed\n");
	}
	return (0);
}

int
sdm_unregister_flash(void)
{

	if (sdm_unregister() < 0) {
#line 389
		NBL_ERR("sdm_unregister failed\n");
		return (-1);
	}
	sdm_file_cleanup_disk_info(0);
	return (0);
}
