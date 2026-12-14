/*
 * sdm_nblargs.h - the SDM info NBL hands to Linux
 *
 * NBL adds its SDM table and disks to NBLArgs under the key "sdminfo" (sdm_nblargs_add()):
 * a 256-byte header, the disk names, a copy of the table and the disks' sdm_disk_info, in
 * at most SDM_NBLARGS_SIZE bytes. sdm_nblargs.c finds it; the rest of the driver reads the
 * table and the disks from it.
 */
#ifndef SDM_NBLARGS_H
#define SDM_NBLARGS_H

#include "sdm.h"

#define SDM_NBLARGS_KEY		"sdminfo"
#define SDM_NBLARGS_SIZE	0x4000
#define SDM_NBLARGS_MAGIC	0x7342		/* "Bs" */
#define SDM_NBLARGS_VERSION	0x200		/* the oldest version sdm_nblargs_init() takes */
#define SDM_NBLARGS_MIN_SIZE	0x100		/* the header */

struct sdm_nblargs {
	unsigned int sdmreg_size;	/* the SDM registry's, 0x8000 (sdmreg_get_registry_size()) */
	unsigned short magic;
	unsigned short version;
	unsigned int numdev;
	unsigned int master;
	unsigned int names_offset;	/* the disks' names, 16 bytes each */
	unsigned int table_offset;
	unsigned int table_size;
	unsigned int disks_offset;	/* the disks' sdm_disk_info */
	unsigned int disks_size;
};

/* sdm_nblargs.c */
struct sdm_disk_info *sdm_nblargs_get_disk_info(int devnum);
struct sdm_table *sdm_nblargs_get_table(unsigned int *size);
int sdm_nblargs_find_disk(const char *diskname);
struct sdm_disk_info *sdm_nblargs_find_disk_info(const char *diskname);
struct sdm_nblargs *sdm_nblargs_get(void);

#endif /* SDM_NBLARGS_H */
