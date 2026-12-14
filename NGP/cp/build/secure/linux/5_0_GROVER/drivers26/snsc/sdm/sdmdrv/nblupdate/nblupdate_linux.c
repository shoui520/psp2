/*
 * nblupdate_linux.c - /dev/nblupdate
 *
 * The device the nblupdate program writes a new boot loader through, minor 4 of the SDM
 * driver: each NBLUPDATE_IOC_UPDATE writes one entry of an update image into the boot
 * loader's SDM image (update_sdm.c).
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <asm/uaccess.h>

#include "../sdmdrv.h"
#include "nblupdate.h"

#define NBLUPDATE_LINUX_MINOR	4

static int nblupdate_linux_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int nblupdate_linux_release(struct inode *inode, struct file *file)
{
	return 0;
}

/*
 * nblupdate_linux_ioctl - an update request
 *
 * NBLUPDATE_IOC_UPDATE: arg is a struct nblupdate_arg in the caller's memory, one entry
 * of the update image. The program checks the image (its magic and its CRC) and asks
 * before it sends the first entry; the device checks only the entry itself.
 *
 *	struct nblupdate_arg update = {
 *		.devnum	= devnum,	(-d <dev>, or 1 for -r)
 *		.type	= entry->type,
 *		.buf	= image + entry->offset,
 *		.len	= entry->len,
 *	};
 *	ioctl(fd, NBLUPDATE_IOC_UPDATE, &update);
 *
 * Returns update_sdm()'s result: 0, or a negative errno (-EINVAL for an entry it does not
 * take, -ENODEV when the boot loader has no image, -ENOMEM, -EFAULT or -EIO when the write
 * fails).
 *
 * The other errors:
 *	-EINVAL		arg is NULL
 *	-EFAULT		arg cannot be read
 *	-ENOTTY		cmd is not NBLUPDATE_IOC_UPDATE
 *
 * Any number of programs may have the device open; update_sdm() holds sdm_lock_sem while
 * it writes, so two updates write one after the other, never mixed.
 *
 * The image is written a sector at a time: a failed update leaves the boot loader's image
 * partly written, and the program must run again (from the recovery boot loader if the
 * normal one was the one it wrote).
 */
static int nblupdate_linux_ioctl(struct inode *inode, struct file *file, unsigned int cmd,
				 unsigned long arg)
{
	struct nblupdate_arg update;

	if (arg == 0) {
		SDMDRV_ERR("arg is NULL\n");
		return -EINVAL;
	}
	/*
	 * the whole entry is read before anything is written
	 */
	if (copy_from_user(&update, (void __user *)arg, sizeof(update)) != 0) {
		SDMDRV_ERR("failed to copy_from_user()\n");
		return -EFAULT;
	}

	switch (cmd) {
	case NBLUPDATE_IOC_UPDATE:
		/*
		 * one entry; update_sdm() checks it and reports its own
		 * errors
		 */
		return update_sdm(update.devnum, update.type, update.reserved, update.buf,
				  update.len);
	default:
		SDMDRV_ERR("unknown cmd %u\n", cmd);
		return -ENOTTY;
	}
}

static struct file_operations nblupdate_linux_fops = {
	.owner		= THIS_MODULE,
	.ioctl		= nblupdate_linux_ioctl,
	.open		= nblupdate_linux_open,
	.release	= nblupdate_linux_release,
};

int nblupdate_linux_init(void)
{
	return sdmdrv_cdev_add(NBLUPDATE_LINUX_MINOR, &nblupdate_linux_fops);
}

void nblupdate_linux_cleanup(void)
{
	sdmdrv_cdev_del(NBLUPDATE_LINUX_MINOR);
}
