/*
 * sdm_file.c - a block device file as an SDM disk
 *
 * The disk "file0" is the block device /dev/mmcblk0p1, opened as a file and read and
 * written through the VFS. Its sector size and size come from the disk of the same name
 * NBL passed (sdm_nblargs.c), unless they are set here. The device stays read-only while
 * no write is under way: sdm_file_write() lifts it for the write only.
 */
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/err.h>
#include <linux/stat.h>
#include <linux/string.h>
#include <linux/signal.h>
#include <asm/uaccess.h>

#include "sdmdrv.h"
#include "sdm.h"
#include "sdm_nblargs.h"

/* a block device file behind an SDM disk */
struct sdm_file_dev {
	int opened;
	int ro;				/* the device's read-only setting before it was opened */
	struct file *filp;
	const char *filename;
	unsigned int sector_size;	/* 0: the disk's from NBL */
	unsigned int total_size;	/* 0: the disk's from NBL */
};

static struct sdm_file_dev sdm_file_devs[] = {
	{ .filename = "/dev/mmcblk0p1" },
};

static struct sdm_disk_info sdm_file_disks[ARRAY_SIZE(sdm_file_devs)];

/* the disk's operations, below */
static int sdm_file_write(struct sdm_disk_info *pdisk, unsigned int offset, const void *buf,
			  unsigned int len);
static int sdm_file_write_sectors(struct sdm_disk_info *pdisk, unsigned int sector,
				  const void *buf, unsigned int count);
static int sdm_file_read(struct sdm_disk_info *pdisk, unsigned int offset, void *buf,
			 unsigned int len);
static int sdm_file_read_sectors(struct sdm_disk_info *pdisk, unsigned int sector, void *buf,
				 unsigned int count);

/* make the device read-only (ro 1) or writable, saving the setting it had in *oldro */
static int sdm_file_setro(struct sdm_file_dev *dev, int ro, int *oldro)
{
	struct inode *inode;
	struct block_device *bdev;
	mm_segment_t old_fs;
	sigset_t oldmask, mask;
	int ret;

	if (dev->filp == NULL) {
		SDM_ERR("filp is NULL\n");
		return -EINVAL;
	}
	if (dev->filp->f_path.dentry == NULL) {
		SDM_ERR("f_path.dentry is NULL\n");
		return -EINVAL;
	}
	inode = dev->filp->f_path.dentry->d_inode;
	if (inode == NULL) {
		SDM_ERR("d_inode is NULL\n");
		return -EINVAL;
	}
	if (!S_ISBLK(inode->i_mode)) {
		SDM_ERR("d_inode isn't block device\n");
		return -EINVAL;
	}
	bdev = inode->i_bdev;

	old_fs = get_fs();
	set_fs(KERNEL_DS);
	sigfillset(&mask);
	sigprocmask(SIG_SETMASK, &mask, &oldmask);

	ret = 0;
	if (oldro != NULL)
		ret = ioctl_by_bdev(bdev, BLKROGET, (unsigned long)oldro);
	if (ret >= 0)
		ret = ioctl_by_bdev(bdev, BLKROSET, (unsigned long)&ro);
	if (ret < 0)
		SDM_ERR("failed to ioctl_by_bdev()\n");
	else
		ret = 0;

	sigprocmask(SIG_SETMASK, &oldmask, NULL);
	set_fs(old_fs);
	return ret;
}

static void sdm_file_unregister_disk(int devnum)
{
	struct sdm_file_dev *dev = &sdm_file_devs[devnum];
	mm_segment_t old_fs;
	sigset_t oldmask, mask;

	if (devnum < 0 || devnum >= ARRAY_SIZE(sdm_file_devs)) {
		SDM_ERR("invalid devnum %d\n", devnum);
		return;
	}
	if (!dev->opened) {
		SDM_ERR("device isn't opened\n");
		return;
	}

	sdm_linux_unregister_disk(&sdm_file_disks[devnum]);
	if (sdm_file_setro(dev, dev->ro, NULL) < 0) {
		SDM_ERR("failed to sdm_file_setro()\n");
		return;
	}

	old_fs = get_fs();
	set_fs(KERNEL_DS);
	sigfillset(&mask);
	sigprocmask(SIG_SETMASK, &mask, &oldmask);
	if (filp_close(dev->filp, NULL) < 0) {
		sigprocmask(SIG_SETMASK, &oldmask, NULL);
		set_fs(old_fs);
		SDM_ERR("failed to filp_close()\n");
		return;
	}
	sigprocmask(SIG_SETMASK, &oldmask, NULL);
	set_fs(old_fs);
	dev->opened = 0;
}

/* whether filename is a block device */
static inline int sdm_file_is_blkdev(const char *filename)
{
	struct kstat stat;
	mm_segment_t old_fs;
	sigset_t oldmask, mask;
	int ret;

	old_fs = get_fs();
	set_fs(KERNEL_DS);
	sigfillset(&mask);
	sigprocmask(SIG_SETMASK, &mask, &oldmask);
	ret = vfs_stat((char *)filename, &stat);
	if (ret < 0)
		SDM_ERR("failed to vfs_stat()\n");
	else
		ret = 0;
	sigprocmask(SIG_SETMASK, &oldmask, NULL);
	set_fs(old_fs);

	return ret >= 0 && S_ISBLK(stat.mode);
}

static inline unsigned int sdm_file_guess_sector_size(struct sdm_file_dev *dev,
						      struct sdm_disk_info *info)
{
	if (dev->sector_size != 0)
		return dev->sector_size;
	if (info == NULL)
		return 0;
	return info->sector_size;
}

static inline unsigned int sdm_file_guess_total_size(struct sdm_file_dev *dev,
						     struct sdm_disk_info *info)
{
	if (dev->total_size != 0)
		return dev->total_size;
	if (info == NULL)
		return 0;
	return info->total_sectors * info->sector_size;
}

static inline struct file *sdm_file_open(const char *filename)
{
	struct file *filp;
	mm_segment_t old_fs;
	sigset_t oldmask, mask;

	old_fs = get_fs();
	set_fs(KERNEL_DS);
	sigfillset(&mask);
	sigprocmask(SIG_SETMASK, &mask, &oldmask);
	filp = filp_open(filename, O_RDWR | O_SYNC, 0);
	if (IS_ERR(filp)) {
		sigprocmask(SIG_SETMASK, &oldmask, NULL);
		set_fs(old_fs);
		SDM_ERR("failed to filp_open()\n");
		return filp;
	}
	sigprocmask(SIG_SETMASK, &oldmask, NULL);
	set_fs(old_fs);
	return filp;
}

static inline int sdm_file_close(struct file *filp)
{
	mm_segment_t old_fs;
	sigset_t oldmask, mask;
	int ret;

	old_fs = get_fs();
	set_fs(KERNEL_DS);
	sigfillset(&mask);
	sigprocmask(SIG_SETMASK, &mask, &oldmask);
	ret = filp_close(filp, NULL);
	if (ret < 0)
		SDM_ERR("failed to filp_close()\n");
	sigprocmask(SIG_SETMASK, &oldmask, NULL);
	set_fs(old_fs);
	return ret;
}

static inline int sdm_file_register_disk(int devnum)
{
	struct sdm_file_dev *dev = &sdm_file_devs[devnum];
	struct sdm_disk_info *disk = &sdm_file_disks[devnum];
	struct sdm_disk_info *info;
	char name[SDM_NAME_LEN];
	unsigned int sector_size, total_size;
	struct file *filp;
	int ret, err;

	if (dev->opened) {
		SDM_ERR("device is already opened");
		return -EINVAL;
	}
	if (dev->filename == NULL) {
		SDM_ERR("filename is NULL\n");
		return -EINVAL;
	}
	if (!sdm_file_is_blkdev(dev->filename)) {
		SDM_ERR("%s isn't a block device", dev->filename);
		return -EINVAL;
	}

	snprintf(name, sizeof(name), "file%d", devnum);
	info = sdm_nblargs_find_disk_info(name);
	sector_size = sdm_file_guess_sector_size(dev, info);
	if (sector_size == 0) {
		SDM_ERR("failed to sdm_file_guess_sector_size()\n");
		return -EINVAL;
	}
	total_size = sdm_file_guess_total_size(dev, info);
	if (total_size == 0) {
		SDM_ERR("failed to sdm_file_guess_total_size()\n");
		return -EINVAL;
	}

	filp = sdm_file_open(dev->filename);
	if (IS_ERR(filp))
		return (long)filp;	/* the error filp_open() returned in it */

	dev->filp = filp;
	dev->opened = 1;
	ret = sdm_file_setro(dev, 1, &dev->ro);
	if (ret < 0) {
		SDM_ERR("failed to sdm_file_setro()\n");
	} else {
		memset(disk, 0, sizeof(*disk));
		snprintf(disk->name, SDM_NAME_LEN, name);
		snprintf(disk->description, SDM_DESCRIPTION_LEN, "File backed sdm device %d (%s)",
			 devnum, dev->filename);
		disk->type = SDM_DISK_TYPE_FILE;
		disk->attr = 0;
		disk->memflags = 0;
		disk->sector_size = sector_size;
		disk->start_sector = 0;
		disk->total_sectors = total_size / sector_size;
		disk->dev = dev;
		disk->read_sectors = sdm_file_read_sectors;
		disk->write_sectors = sdm_file_write_sectors;
		disk->erase_sectors = NULL;
		disk->chpart = NULL;
		disk->read = sdm_file_read;
		disk->write = sdm_file_write;
		disk->reserved_ops[0] = NULL;
		disk->reserved_ops[1] = NULL;
		disk->reserved_ops[2] = NULL;
		disk->reserved_ops[3] = NULL;
		disk->init = NULL;

		ret = sdm_linux_register_disk(disk);
		if (ret >= 0)
			return 0;
		SDM_ERR("failed to sdm_linux_register_disk()\n");
		err = sdm_file_setro(dev, dev->ro, NULL);
		if (err < 0) {
			SDM_ERR("failed to sdm_file_setro()\n");
			ret = err;
		}
	}

	err = sdm_file_close(filp);
	if (err < 0)
		ret = err;
	dev->opened = 0;
	return ret;
}

int __init sdm_file_init(void)
{
	int ret;

	ret = sdm_file_register_disk(0);
	if (ret < 0) {
		SDM_ERR("failed to sdm_file_register_disk()\n");
		return ret;
	}
	return 0;
}

void __exit sdm_file_cleanup(void)
{
	sdm_file_unregister_disk(0);
}

static inline struct sdm_file_dev *sdm_file_get_dev(struct sdm_disk_info *pdisk)
{
	if (pdisk == NULL) {
		SDM_ERR("pdisk is NULL\n");
		return NULL;
	}
	return pdisk->dev;
}

/* len bytes at offset; 0, or -1 */
static int sdm_file_write(struct sdm_disk_info *pdisk, unsigned int offset, const void *buf,
			  unsigned int len)
{
	struct sdm_file_dev *pdev;
	loff_t pos = offset;
	mm_segment_t old_fs;
	sigset_t oldmask, mask;
	int oldro;
	int ret;

	pdev = sdm_file_get_dev(pdisk);
	if (pdev == NULL) {
		SDM_ERR("pdev is NULL\n");
		len = -1;
	} else if (!pdev->opened) {
		SDM_ERR("device isn't opened\n");
		len = -1;
	} else if (sdm_file_setro(pdev, 0, &oldro) < 0) {
		SDM_ERR("failed to sdm_file_setro()\n");
		len = -1;
	} else {
		old_fs = get_fs();
		set_fs(KERNEL_DS);
		sigfillset(&mask);
		sigprocmask(SIG_SETMASK, &mask, &oldmask);
		while (len != 0) {
			ret = vfs_write(pdev->filp, buf, len, &pos);
			len -= ret;
			if (ret <= 0) {
				SDM_ERR("failed to vfs_write()\n");
				len = -1;
				break;
			}
		}
		sigprocmask(SIG_SETMASK, &oldmask, NULL);
		set_fs(old_fs);

		if (sdm_file_setro(pdev, oldro, NULL) < 0) {
			SDM_ERR("failed to sdm_file_setro()\n");
			len = -1;
		}
	}
	return len;
}

static int sdm_file_write_sectors(struct sdm_disk_info *pdisk, unsigned int sector,
				  const void *buf, unsigned int count)
{
	if (pdisk == NULL) {
		SDM_ERR("pdisk is NULL\n");
		return -1;
	}
	return sdm_file_write(pdisk, sector * pdisk->sector_size, buf,
			      count * pdisk->sector_size);
}

/* len bytes at offset; 0, or -1 */
static int sdm_file_read(struct sdm_disk_info *pdisk, unsigned int offset, void *buf,
			 unsigned int len)
{
	struct sdm_file_dev *pdev;
	loff_t pos = offset;
	mm_segment_t old_fs;
	sigset_t oldmask, mask;
	int ret;

	pdev = sdm_file_get_dev(pdisk);
	if (pdev == NULL) {
		SDM_ERR("pdev is NULL\n");
		len = -1;
	} else if (!pdev->opened) {
		SDM_ERR("device isn't opened\n");
		len = -1;
	} else {
		old_fs = get_fs();
		set_fs(KERNEL_DS);
		sigfillset(&mask);
		sigprocmask(SIG_SETMASK, &mask, &oldmask);
		while (len != 0) {
			ret = vfs_read(pdev->filp, buf, len, &pos);
			len -= ret;
			if (ret <= 0) {
				SDM_ERR("failed to vfs_read()\n");
				len = -1;
				break;
			}
		}
		sigprocmask(SIG_SETMASK, &oldmask, NULL);
		set_fs(old_fs);
	}
	return len;
}

static int sdm_file_read_sectors(struct sdm_disk_info *pdisk, unsigned int sector, void *buf,
				 unsigned int count)
{
	if (pdisk == NULL) {
		SDM_ERR("pdisk is NULL\n");
		return -1;
	}
	return sdm_file_read(pdisk, sector * pdisk->sector_size, buf, count * pdisk->sector_size);
}
