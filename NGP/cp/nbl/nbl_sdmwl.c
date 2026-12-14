/*
 * nbl_sdmwl.c - SDM's images as the device under sdmwl, in NBL
 *
 * NBL's side of the kernel's sdm_sdmwl.c: a log's device is the image opened through
 * sdm.c, read and written in place (SDM_MODE_DIRECT, without the image's checksum), with
 * the disk's attributes telling sdmwl whether its sectors are erased before they are
 * written. NBL runs alone, so nothing is locked.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "sdm.h"
#include "sdmwl.h"

static int
nbl_sdmwl_open(const char *name, unsigned int *fd)
{
	int ret;

	ret = sdm_open(name, SDM_MODE_NOCRC | SDM_MODE_DIRECT);
	if (ret < 0)
		return (-1);
	*fd = ret;
	return (0);
}

static int
nbl_sdmwl_close(unsigned int fd)
{

	if (sdm_close(fd) != 0)
		return (-1);
	return (0);
}

static int
nbl_sdmwl_read(unsigned int fd, void *buf, unsigned int offset, unsigned int size)
{

	if (sdm_seek(fd, offset, SEEK_SET) < 0 || sdm_read(fd, buf, size) != size)
		return (-1);
	return (0);
}

static int
nbl_sdmwl_write(unsigned int fd, const void *buf, unsigned int offset, unsigned int size)
{

	if (sdm_seek(fd, offset, SEEK_SET) < 0 || sdm_write(fd, buf, size) != size)
		return (-1);
	return (0);
}

static int
nbl_sdmwl_erase(unsigned int fd, unsigned int offset, unsigned int count)
{

	if (sdm_erase(fd, offset, count) != 0)
		return (-1);
	return (0);
}

static int
nbl_sdmwl_query_sector_size(unsigned int fd)
{
	int sector_size;

	sector_size = sdm_sector_size(fd);
	if (sector_size < 0)
		return (-1);
	return (sector_size);
}

static int
nbl_sdmwl_get_diskattr(unsigned int fd, unsigned int *attr)
{
	unsigned char devindex;
	unsigned int diskattr;

	if (sdm_getparam_fd(fd, SDM_PARAM_DEVICE, &devindex) < 0 ||
	    sdm_get_diskattr(devindex, &diskattr) < 0)
		return (-1);
	*attr = 0;
	if (diskattr & SDM_DISK_ATTR_ERASE)
		*attr = SDMWL_ATTR_ERASE;
	if (diskattr & SDM_DISK_ATTR_OVERWRITE)
		*attr |= SDMWL_ATTR_OVERWRITE;
	return (0);
}

static int
nbl_sdmwl_query_num_sectors(unsigned int fd)
{
	unsigned int num_sectors;

	if (sdm_getparam_fd(fd, SDM_PARAM_NUM_SECTORS, &num_sectors) < 0)
		return (-1);
	return (num_sectors);
}

static struct sdmwl_dev nbl_sdmwl_dev = {
	.open			= nbl_sdmwl_open,
	.close			= nbl_sdmwl_close,
	.read			= nbl_sdmwl_read,
	.write			= nbl_sdmwl_write,
	.erase			= nbl_sdmwl_erase,
	.query_sector_size	= nbl_sdmwl_query_sector_size,
	.query_num_sectors	= nbl_sdmwl_query_num_sectors,
	.get_diskattr		= nbl_sdmwl_get_diskattr,
};

static int nbl_sdmwl_initialized;

int
nbl_sdmwl_init(void)
{
	int ret;

	ret = 0;
	if (!nbl_sdmwl_initialized) {
		ret = sdmwl_register_dev(&nbl_sdmwl_dev);
		if (ret != 0) {
#line 161
			NBL_ERR("sdmwl_register_dev() failed.\n");
			return (-1);
		}
		nbl_sdmwl_initialized = 1;
	}
	return (ret);
}
