/*
 * sdm_file.c - a raw device as an SDM disk, in NBL
 *
 * NBL's side of the kernel's sdm_file.c: the disk "file0" is the eMMC's first partition
 * ("emmca1::"), opened through libsa and read and written with lseek(), read() and
 * write(). Its sector size and size are set here, or asked of the device. The device stays
 * read-only while no write is under way: sdm_file_write() lifts it for the write only.
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "sdm.h"
#include "nbl.h"

/* a raw device behind an SDM disk */
struct sdm_file_dev {
	int fd;				/* -1 while it is closed */
	int ro;				/* its read-only setting before it was opened */
	int initialized;
	const char *filename;
	unsigned int sector_size;	/* 0: the device's erase block */
	unsigned int total_size;	/* 0: the partition's */
};

#define SDM_FILE_NDEVS	(sizeof(sdm_file_devs) / sizeof(sdm_file_devs[0]))

static struct sdm_file_dev sdm_file_devs[] = {
	{
		.filename	= "emmca1::",
		.sector_size	= 0x8000,
		.total_size	= 0x140000,
	},
};

/* make the device read-only (ro 1) or writable, saving the setting it had in *oldro */
static int
sdm_file_setro(int fd, int ro, int *oldro)
{
	int ret;

	if (oldro != NULL) {
		ret = ioctl(fd, DIOCGRO, (char *)oldro);
		if (ret < 0) {
#line 82
			NBL_ERR("failed to ioctl()\n");
			return (ret);
		}
	}
	ret = ioctl(fd, DIOCSRO, (char *)&ro);
	if (ret < 0) {
#line 90
		NBL_ERR("failed to ioctl()\n");
		return (ret);
	}
	return (0);
}

/* the device's descriptor, opened read-only if it is not open yet; or < 0 */
static int
sdm_file_open(struct sdm_file_dev *dev)
{
	int fd, ret, err;

	if (dev->fd >= 0)
		return (dev->fd);
	fd = open(dev->filename, F_READ | F_WRITE | F_NOINFLATE);
	if (fd < 0)
		return (fd);
	ret = sdm_file_setro(fd, 1, &dev->ro);
	if (ret < 0) {
#line 131
		NBL_ERR("failed to sdm_file_setro()\n");
		err = close(fd);
		if (err < 0) {
#line 146
			NBL_ERR("failed to close()\n");
			return (err);
		}
		return (ret);
	}
	dev->fd = fd;
	return (fd);
}

/* the device closed, with the read-only setting it had */
static int
sdm_file_close(struct sdm_file_dev *dev)
{
	int ret;

	ret = 0;
	if (dev->fd >= 0) {
		ret = sdm_file_setro(dev->fd, dev->ro, NULL);
		if (ret < 0) {
#line 165
			NBL_ERR("failed to sdm_file_setro()\n");
			return (ret);
		}
		ret = close(dev->fd);
		if (ret < 0) {
#line 172
			NBL_ERR("failed to close()\n");
			return (ret);
		}
		dev->fd = -1;
		ret = 0;
	}
	return (ret);
}

static struct sdm_file_dev *
sdm_file_get_device(struct sdm_disk_info *pdisk)
{

	if (pdisk == NULL) {
#line 191
		NBL_ERR("pdisk is NULL\n");
		return (NULL);
	}
	return (pdisk->dev);
}

static int
sdm_file_init_device(struct sdm_disk_info *pdisk)
{
	struct sdm_file_dev *pdev;

	pdev = sdm_file_get_device(pdisk);
	if (pdev == NULL) {
#line 206
		NBL_ERR("pdev is NULL\n");
		return (-1);
	}
	if (sdm_file_open(pdev) < 0)
		return (-1);
	return (0);
}

static int
sdm_file_read(struct sdm_disk_info *pdisk, unsigned int offset, void *buf, unsigned int len)
{
	struct sdm_file_dev *pdev;
	int fd, n;

	pdev = sdm_file_get_device(pdisk);
	if (pdev == NULL) {
#line 234
		NBL_ERR("pdev is NULL\n");
		return (-1);
	}
	fd = sdm_file_open(pdev);
	if (fd < 0) {
#line 241
		NBL_ERR("failed to sdm_file_open()\n");
		return (-1);
	}
	if (lseek(fd, offset, SEEK_SET) < 0) {
#line 248
		NBL_ERR("failed to lseek()\n");
		return (-1);
	}
	n = read(fd, buf, len);
	if (n < 0 || n != len) {
#line 255
		NBL_ERR("failed to read()\n");
		return (-1);
	}
	return (0);
}

static int
sdm_file_write(struct sdm_disk_info *pdisk, unsigned int offset, const void *buf,
    unsigned int len)
{
	struct sdm_file_dev *pdev;
	int fd, n, ro, ret;

	pdev = sdm_file_get_device(pdisk);
	if (pdev == NULL) {
#line 276
		NBL_ERR("pdev is NULL\n");
		return (-1);
	}
	fd = sdm_file_open(pdev);
	if (fd < 0) {
#line 283
		NBL_ERR("failed to sdm_file_open()\n");
		return (-1);
	}
	if (sdm_file_setro(fd, 0, &ro) < 0) {
#line 290
		NBL_ERR("failed to sdm_file_setro()\n");
		return (-1);
	}
	ret = -1;
	if (lseek(fd, offset, SEEK_SET) < 0) {
#line 297
		NBL_ERR("failed to lseek()\n");
	} else {
		n = write(fd, (void *)buf, len);
		if (n < 0 || n != len) {
#line 305
			NBL_ERR("failed to write()\n");
		} else
			ret = 0;
	}
	if (sdm_file_setro(fd, ro, NULL) < 0) {
#line 315
		NBL_ERR("failed to sdm_file_setro()\n");
		return (-1);
	}
	return (ret);
}

static int
sdm_file_read_sectors(struct sdm_disk_info *pdisk, unsigned int sector, void *buf,
    unsigned int count)
{

	if (pdisk == NULL) {
#line 328
		NBL_ERR("pdisk is NULL\n");
		return (-1);
	}
	return (sdm_file_read(pdisk, sector * pdisk->sector_size, buf,
	    count * pdisk->sector_size));
}

static int
sdm_file_write_sectors(struct sdm_disk_info *pdisk, unsigned int sector, const void *buf,
    unsigned int count)
{

	if (pdisk == NULL) {
#line 342
		NBL_ERR("pdisk is NULL\n");
		return (-1);
	}
	return (sdm_file_write(pdisk, sector * pdisk->sector_size, buf,
	    count * pdisk->sector_size));
}

/* the device's sector size: its erase block, unless it is set; or 0 */
static inline unsigned int
sdm_file_guess_sector_size(struct sdm_file_dev *dev)
{
	int fd, size;

	if (dev->sector_size != 0)
		return (dev->sector_size);
	fd = sdm_file_open(dev);
	if (fd < 0) {
#line 380
		NBL_ERR("failed to sdm_file_open()\n");
		return (0);
	}
	if (ioctl(fd, DIOCGBLKSIZE, (char *)&size) < 0) {
#line 387
		NBL_ERR("failed to ioctl()\n");
		return (0);
	}
	return (size);
}

/* the device's size: its partition's, unless it is set; or 0 */
static inline unsigned int
sdm_file_guess_total_size(struct sdm_file_dev *dev)
{
	struct dkpart part;
	int fd, secsize;

	if (dev->total_size != 0)
		return (dev->total_size);
	fd = sdm_file_open(dev);
	if (fd < 0) {
#line 409
		NBL_ERR("failed to sdm_file_open()\n");
		return (0);
	}
	if (ioctl(fd, DIOCGPART, (char *)&part) < 0) {
#line 416
		NBL_ERR("failed to ioctl()\n");
		return (0);
	}
	if (ioctl(fd, DIOCGSECSIZE, (char *)&secsize) < 0) {
#line 423
		NBL_ERR("failed to ioctl()\n");
		return (0);
	}
	return (part.dp_size * secsize);
}

/* pdisk, the SDM disk of device devnum; 0, or -1 */
int
sdm_file_create_disk_info(struct sdm_disk_info *pdisk, int devnum)
{
	struct sdm_file_dev *dev;
	unsigned int sector_size, total_size;

	if (pdisk == NULL) {
#line 444
		NBL_ERR("pdisk is NULL\n");
		return (-1);
	}
	if ((u_int)devnum >= SDM_FILE_NDEVS) {
#line 449
		NBL_ERR("invalid devnum %d\n", devnum);
		return (-1);
	}
	dev = &sdm_file_devs[devnum];
	if (dev->initialized) {
#line 454
		NBL_ERR("the device is already initialized\n");
		return (-1);
	}
	if (dev->filename == NULL) {
#line 459
		NBL_ERR("filename is NULL\n");
		return (-1);
	}
	{
		char devname[32], fsname[32];
		char *file;

		fileparse(dev->filename, devname, fsname, &file);
		if (file != NULL && *file != '\0') {
#line 464
			NBL_ERR("%s isn't a raw device", dev->filename);
			return (-1);
		}
	}

	dev->fd = -1;
	if ((sector_size = sdm_file_guess_sector_size(dev)) == 0) {
#line 474
		NBL_ERR("failed to sdm_file_guess_sector_size()\n");
	} else if ((total_size = sdm_file_guess_total_size(dev)) == 0) {
#line 481
		NBL_ERR("failed to sdm_file_guess_total_size()\n");
	} else {
		memset(pdisk, 0, sizeof(*pdisk));
		snprintf(pdisk->name, SDM_NAME_LEN, "file%d", devnum);
		snprintf(pdisk->description, SDM_DESCRIPTION_LEN,
		    "File backed sdm device %d (%s)", devnum, dev->filename);
		pdisk->type = SDM_DISK_TYPE_FILE;
		pdisk->attr = 0;
		pdisk->memflags = 0;
		pdisk->sector_size = sector_size;
		pdisk->start_sector = 0;
		pdisk->total_sectors = total_size / sector_size;
		pdisk->dev = dev;
		pdisk->read_sectors = sdm_file_read_sectors;
		pdisk->write_sectors = sdm_file_write_sectors;
		pdisk->erase_sectors = NULL;
		pdisk->chpart = NULL;
		pdisk->read = sdm_file_read;
		pdisk->write = sdm_file_write;
		pdisk->reserved_ops[0] = NULL;
		pdisk->reserved_ops[1] = NULL;
		pdisk->reserved_ops[2] = NULL;
		pdisk->reserved_ops[3] = NULL;
		pdisk->init = sdm_file_init_device;
		dev->initialized = 1;
		return (0);
	}
	if (sdm_file_close(dev) < 0) {
#line 520
		NBL_ERR("failed to sdm_file_close()\n");
	}
	return (-1);
}

/* device devnum closed; 0, or -1 */
int
sdm_file_cleanup_disk_info(int devnum)
{
	struct sdm_file_dev *dev;

	if ((u_int)devnum >= SDM_FILE_NDEVS) {
#line 533
		NBL_ERR("invalid devnum %d\n", devnum);
		return (-1);
	}
	dev = &sdm_file_devs[devnum];
	if (!dev->initialized) {
#line 538
		NBL_ERR("the device isn't initialized yet\n");
		return (-1);
	}
	if (sdm_file_close(dev) < 0) {
#line 545
		NBL_ERR("failed to sdm_file_close()\n");
		return (-1);
	}
	dev->initialized = 0;
	return (0);
}
