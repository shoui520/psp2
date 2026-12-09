/*
 * update_sdm.c - an update image entry written into the boot loader's SDM image
 *
 * NBL builds this file too, for the update it makes itself: the buffer a sector is
 * written from and the copy into it come from UPDATE_SDM_ALLOC(), UPDATE_SDM_MEMCPY() and
 * UPDATE_SDM_FREE(), here kmalloc(), copy_from_user() and kfree().
 */
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/slab.h>
#include <asm/uaccess.h>
#include <asm/semaphore.h>

#include "../sdmdrv.h"
#include "../sdm.h"
#include "nblupdate.h"

#define UPDATE_SDM_ALLOC(size)			kmalloc(size, GFP_KERNEL)
#define UPDATE_SDM_FREE(sector)			kfree(sector)
#define UPDATE_SDM_MEMCPY(sector, src, size)	copy_from_user(sector, (const void __user *)(src), size)

/*
 * update_sdm - write len bytes of buf from the start of the boot loader's image
 * @devnum: the boot loader: 0 the normal one, 1 the recovery one
 * @type, @buf, @len: the entry (struct nblupdate_arg); @reserved is not read
 * Returns 0 or a negative errno.
 */
int update_sdm(int devnum, unsigned char type, unsigned int reserved, const void *buf, int len)
{
	char name[SDM_NAME_LEN];
	unsigned char *sector;
	int sector_size, size, remain;
	int fd, ret;

	/* only SDM images: the image types NBL keeps elsewhere are not written from Linux */
	if (type != NBLUPDATE_TYPE_SDM) {
		SDMDRV_ERR("no sdm region for type = %u\n", type);
		return -EINVAL;
	}

	/* the entry's length, from the update image */
	if (len < 0) {
		SDMDRV_ERR("invalid len %d\n", len);
		return -EINVAL;
	}

	/* the entry's data, in the caller's memory */
	if (buf == NULL) {
		SDMDRV_ERR("buf is NULL\n");
		return -EINVAL;
	}

	/* the normal boot loader's image is "nbl", the recovery one's "nbl1" */
	if (devnum > 0)
		snprintf(name, sizeof(name), "nbl%d", devnum);
	else
		snprintf(name, sizeof(name), "nbl");

	down(&sdm_lock_sem);
	/*
	 * written in place, through the disk's write() (SDM_MODE_DIRECT), with the
	 * image's checksum left as it is (SDM_MODE_NOCRC)
	 */
	fd = sdm_open(name, SDM_MODE_NOCRC | SDM_MODE_DIRECT);
	if (fd < 0) {
		SDMDRV_ERR("failed to sdm_open()\n");
		ret = -ENODEV;
	} else {
		/*
		 * the image is written a whole sector at a time: the sector size is the disk's,
		 * and the last sector is padded with 0 after the entry's data
		 *
		 * the sector is copied from the caller's memory into a buffer of the kernel's
		 * first, since sdm_write() takes kernel memory; the buffer is the size of a
		 * sector, whatever the entry's length
		 */
		sector_size = sdm_sector_size(fd);
		sector = UPDATE_SDM_ALLOC(sector_size);
		if (sector == NULL) {
			SDMDRV_ERR("failed to UPDATE_SDM_ALLOC()\n");
			ret = -ENOMEM;
		} else {
			ret = 0;
			remain = len;
			while (remain > 0) {
				/* the next sector's worth of the entry, or what is left of it */
				if (remain >= sector_size)
					size = sector_size;
				else
					size = remain;

				/*
				 * nothing more is written once the caller's memory cannot be read
				 */
				if (UPDATE_SDM_MEMCPY(sector, buf, size) != 0) {
					SDMDRV_ERR("failed to UPDATE_SDM_MEMCPY()\n");
					ret = -EFAULT;
					break;
				}

				remain -= size;
				buf += size;

				/* the last sector: 0 after the entry's data */
				if (size != sector_size)
					memset(sector + size, 0, sector_size - size);

				/* the sector, at the image's position, which moves on with it */
				if (sdm_write(fd, sector, sector_size) != sector_size) {
					SDMDRV_ERR("failed to sdm_write()\n");
					ret = -EIO;
					break;
				}
			}
			/* the buffer, whether or not every sector was written */
			UPDATE_SDM_FREE(sector);
		}

		/*
		 * closing the image ends the write (sdm_close() writes what it still holds);
		 * a failure here leaves the image as written, and the update is reported
		 * failed
		 */
		if (sdm_close(fd) != 0) {
			SDMDRV_ERR("sdm_close failed\n");
			ret = -EIO;
		}
	}

	up(&sdm_lock_sem);
	return ret;
}
