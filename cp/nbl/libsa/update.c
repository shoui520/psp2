/*
 * update.c - an NBL update image checked and written, region by region: by NBL itself
 * (update_sdm()), and by the nblupdate program on Linux (its update_ioctl())
 */
#ifdef _STANDALONE
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libz/zlib.h>

#include "stand.h"
#include "nbl_mach.h"
#else
#include <sys/types.h>
#include <stdio.h>
#include <zlib.h>

#include "nbl_user.h"
#endif
#include "update.h"

/*
 * Check the image's magic and, in NBL unless `ignore_target', that it is for this target.
 */
#line 56
static int
chk_hdr(hdr, ignore_target)
	struct update_header *hdr;
	int ignore_target;
{
	if (hdr->uh_magic != UPDATE_MAGIC) {
		NBL_ERR("invalid magic\n");
		return (-1);
	}
#ifdef _STANDALONE
	if (ignore_target)
		return (0);

	/* the major ID is the CP's */
	if ((hdr->uh_target >> 8) != UPDATE_TARGET_MAJOR) {
		NBL_ERR("invalid target ID(major)\n");
		return (-1);
	}

	/* the minor, the platform's */
	if (target_check_update(hdr->uh_target & 0xff) < 0) {
		NBL_ERR("invalid target ID(minor)\n");
		return (-1);
	}
#endif
	return (0);
}

/*
 * Check the image's CRC (it leaves uh_crc zero).
 */
#line 129
static int
chk_crc(hdr)
	struct update_header *hdr;
{
	u_int32_t crc, size;

	crc = hdr->uh_crc;
	size = hdr->uh_size;
	hdr->uh_crc = 0;
	if (crc != crc32(0, (const Bytef *)hdr, size)) {
		NBL_ERR("invalid crc\n");
		return (-1);
	}
	return (0);
}

/*
 * Write the regions of the image `hdr' to sdm device `dev', after asking unless `force'.
 * `recovery' (update -r) and `spare' (0) are passed and not read.
 */
int
update(dev, hdr, force, ignore_target, recovery, spare)
	int dev;
	struct update_header *hdr;
	int force, ignore_target, recovery, spare;
{
	struct update_region *ur;
	int c, error;

	if (chk_hdr(hdr, ignore_target) < 0)
		return (-1);
	if (chk_crc(hdr) < 0)
		return (-1);

	if (!force) {
		printf("** About to update the Flash - are you sure(y/n)? ");
		c = getchar();
#ifdef _STANDALONE
		printf("\n");
#endif
		if (c != 'y' && c != 'Y') {
			printf(" aborted\n");
			return (0);
		}
	}

	for (ur = (struct update_region *)((char *)hdr + hdr->uh_table);
	    ur->ur_type != UPDATE_TYPE_END; ur++)
		if ((error = UPDATE_REGION(dev, ur->ur_type, ur->ur_spare,
		    (char *)hdr + ur->ur_offset, ur->ur_len)) < 0)
			return (error);
	return (0);
}
