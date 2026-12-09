#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "sdm.h"
#include "update.h"

#define	UPDATE_SDM_ALLOC(size)		salloc(size)
#define	UPDATE_SDM_FREE(p, size)	sfree(p, size)

/*
 * Write `len' bytes at `buf' to the sdm region of `type' (only 0, NBL's: "nbl" of the first
 * device, else "nbl<dev>"), a block at a time. 0, or a negative errno.
 */
int
update_sdm(dev, type, spare, buf, len)
	int dev;
	u_int type;
	u_long spare;
	const void *buf;
	int len;
{
	char name[16];
	const char *p;
	char *blk;
	size_t blksize;
	int fd, left, n, cc, error;

#line 37
	if (type != 0) {
		NBL_ERR("no sdm region for type = %u\n", type);
		return (-EINVAL);
	}

	/* what to write */
	if (len < 0) {
		NBL_ERR("invalid len %d\n", len);
		return (-EINVAL);
	}

	/* from where */
	if (buf == NULL) {
		NBL_ERR("buf is NULL\n");
		return (-EINVAL);
	}

	if (dev > 0)
		snprintf(name, sizeof(name), "nbl%d", dev);
	else
		snprintf(name, sizeof(name), "nbl");

#line 66
	if ((fd = sdm_open(name, 3)) < 0) {
		NBL_ERR("failed to sdm_open()\n");
		return (-ENODEV);
	}

	blksize = sdm_sector_size(fd);
#line 80
	if ((blk = UPDATE_SDM_ALLOC(blksize)) == NULL) {
		NBL_ERR("failed to UPDATE_SDM_ALLOC()\n");
		error = -ENOMEM;
	} else {
		error = 0;
		for (p = buf, left = len; left > 0; ) {
			n = left < blksize ? left : blksize;
			memcpy(blk, p, n);
			memset(blk + n, 0, blksize - n);
			cc = sdm_write(fd, blk, blksize);
			p += n;
			left -= n;
#line 110
			if (cc != blksize) {
				NBL_ERR("failed to sdm_write()\n");
				error = -EIO;
				break;
			}
		}
		UPDATE_SDM_FREE(blk, blksize);
	}
#line 125
	if (sdm_close(fd) != 0) {
		NBL_ERR("sdm_close failed\n");
		error = -EIO;
	}
	return (error);
}
