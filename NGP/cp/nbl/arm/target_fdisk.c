/*
 * target_fdisk.c - the target's default partition table, which fdisk -a writes: one active
 * Linux partition from the disk's second cylinder, of DEFAULT_PART_SIZE sectors rounded up
 * to whole cylinders
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "mbr.h"
#include "nbl.h"

#define	DEFAULT_PART_SIZE	2560	/* sectors, at least */

/*
 * The partitions of the disk open on `fd' into `parts', their number into `nparts': 0, or an
 * errno
 */
int
get_default_partitions(fd, parts, nparts)
	int fd;
	struct dkpart *parts;
	int *nparts;
{
	struct dkgeom geom;
	u_long start, cylsize, end, size;

	if (ioctl(fd, DIOCGPART, (char *)parts) < 0) {
#line 42
		NBL_ERR("cannot get partition info\n");
		return (errno);
	}
	if (ioctl(fd, DIOCGGEOM, (char *)&geom) < 0) {
		start = 1;
		cylsize = 1;
	} else {
		start = geom.dg_heads * geom.dg_sectors;
		cylsize = start;
	}
	parts->dp_index = 1;
	end = parts->dp_start + parts->dp_size;
	parts->dp_type = MBR_PTYPE_LNXEXT2;
	parts->dp_flag = MBR_FLAGS_ACTIVE;
	parts->dp_start = start;
	parts->dp_size = size = roundup(DEFAULT_PART_SIZE, cylsize);
	if (end - start < size) {
#line 66
		NBL_ERR("cannot create %d sectors partiton\n", size);
		return (ENOSPC);
	}
	*nparts = 1;
	return (0);
}
