/*
 * sdm_sdmwl.c - SDM's images as the device under sdmwl
 *
 * sdmwl keeps its logs in SDM images: a log's device is the image opened through sdm.c,
 * read and written in place (SDM_MODE_DIRECT, without the image's checksum), with the
 * disk's attributes telling sdmwl whether its sectors are erased before they are written.
 * Every call into sdm.c holds sdm_lock_sem.
 */
#include <linux/kernel.h>
#include <linux/fs.h>
#include <asm/semaphore.h>

#include "sdmdrv.h"
#include "sdm.h"
#include "sdmwl.h"

static int sdm_sdmwl_get_diskattr(unsigned int fd, unsigned int *attr)
{
	unsigned char devindex;
	unsigned int diskattr;

	down(&sdm_lock_sem);
	if (sdm_getparam_fd(fd, SDM_PARAM_DEVICE, &devindex) < 0 ||
	    sdm_get_diskattr(devindex, &diskattr) < 0) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);

	*attr = 0;
	if (diskattr & SDM_DISK_ATTR_ERASE)
		*attr = SDMWL_ATTR_ERASE;
	if (diskattr & SDM_DISK_ATTR_OVERWRITE)
		*attr |= SDMWL_ATTR_OVERWRITE;
	return 0;
}

static int sdm_sdmwl_open(const char *name, unsigned int *fd)
{
	int ret;

	down(&sdm_lock_sem);
	ret = sdm_open(name, SDM_MODE_NOCRC | SDM_MODE_DIRECT);
	up(&sdm_lock_sem);

	if (ret < 0)
		return -1;
	*fd = ret;
	return 0;
}

static int sdm_sdmwl_close(unsigned int fd)
{
	down(&sdm_lock_sem);
	if (sdm_close(fd) != 0) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);
	return 0;
}

static int sdm_sdmwl_read(unsigned int fd, void *buf, unsigned int offset, unsigned int size)
{
	down(&sdm_lock_sem);
	if (sdm_seek(fd, offset, SEEK_SET) < 0 || sdm_read(fd, buf, size) != size) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);
	return 0;
}

static int sdm_sdmwl_write(unsigned int fd, const void *buf, unsigned int offset,
			   unsigned int size)
{
	down(&sdm_lock_sem);
	if (sdm_seek(fd, offset, SEEK_SET) < 0 || sdm_write(fd, buf, size) != size) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);
	return 0;
}

static int sdm_sdmwl_erase(unsigned int fd, unsigned int offset, unsigned int count)
{
	down(&sdm_lock_sem);
	if (sdm_erase(fd, offset, count) != 0) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);
	return 0;
}

static int sdm_sdmwl_query_sector_size(unsigned int fd)
{
	int sector_size;

	down(&sdm_lock_sem);
	sector_size = sdm_sector_size(fd);
	if (sector_size < 0) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);
	return sector_size;
}

static int sdm_sdmwl_query_num_sectors(unsigned int fd)
{
	unsigned int num_sectors;

	down(&sdm_lock_sem);
	if (sdm_getparam_fd(fd, SDM_PARAM_NUM_SECTORS, &num_sectors) < 0) {
		up(&sdm_lock_sem);
		return -1;
	}
	up(&sdm_lock_sem);
	return num_sectors;
}

static struct sdmwl_dev sdm_sdmwl_dev = {
	.open			= sdm_sdmwl_open,
	.close			= sdm_sdmwl_close,
	.read			= sdm_sdmwl_read,
	.write			= sdm_sdmwl_write,
	.erase			= sdm_sdmwl_erase,
	.query_sector_size	= sdm_sdmwl_query_sector_size,
	.query_num_sectors	= sdm_sdmwl_query_num_sectors,
	.get_diskattr		= sdm_sdmwl_get_diskattr,
};

static int sdm_sdmwl_initialized;

int sdm_sdmwl_init(void)
{
	int ret = 0;

	if (!sdm_sdmwl_initialized) {
		ret = sdmwl_register_dev(&sdm_sdmwl_dev);
		if (ret != 0) {
			SDM_ERR("sdmwl_register_dev() failed.\n");
			return -1;
		}
		sdm_sdmwl_initialized = 1;
	}
	return ret;
}
