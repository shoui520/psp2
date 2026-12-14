/*
 * bootprof_linux.c - /dev/bootprof
 *
 * The device the bootprof program reads and writes the boot profiles through, minor 6 of
 * the SDM driver: BOOTPROF_IOC_READ and BOOTPROF_IOC_WRITE move the packed profiles
 * between the caller's memory and their SDM image (bootprof_sdmwl_linux.c).
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <asm/uaccess.h>

#include "../sdmdrv.h"
#include "bootprof.h"

#define BOOTPROF_LINUX_MINOR	6

static int bootprof_linux_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int bootprof_linux_release(struct inode *inode, struct file *file)
{
	return 0;
}

/*
 * bootprof_linux_ioctl - a read or a write of the boot profiles
 *
 * arg is a struct bootprof_arg in the caller's memory: the packed profiles' buffer and
 * its length. The program packs and checks the profiles itself; the device moves the block
 * as it is, into or out of the image.
 *
 *	struct bootprof_arg arg = {
 *		.data		= data,
 *		.data_len	= data_len,
 *	};
 *	ioctl(fd, BOOTPROF_IOC_WRITE, &arg);
 *
 * Returns the read's or the write's result: 0, or a negative errno (-EINVAL for a block
 * too long, -ENODEV when there is no image, -ENOMEM, -EFAULT or -EIO when it fails).
 *
 * The other errors:
 *	-EINVAL		arg is NULL
 *	-EFAULT		arg cannot be read
 *	-ENOTTY		cmd is neither BOOTPROF_IOC_READ nor BOOTPROF_IOC_WRITE
 *
 * A write replaces every profile at once: the image's log keeps the block before it, which
 * NBL falls back to when the new one cannot be read.
 *
 * Any number of programs may have the device open; each request opens the image and
 * closes it again, so two requests never share it.
 *
 * The block is copied through a buffer of the kernel's the size of the image's chunk
 * (bootprof_sdmwl_alloc_data()), freed again before the request returns; nothing is kept
 * between requests.
 */
static int bootprof_linux_ioctl(struct inode *inode, struct file *file, unsigned int cmd,
				unsigned long arg)
{
	struct bootprof_arg bootprof;

	if (arg == 0) {
		SDMDRV_ERR("arg is NULL\n");
		return -EINVAL;
	}
	/*
	 * the whole request is read before the image is touched
	 */
	if (copy_from_user(&bootprof, (void __user *)arg, sizeof(bootprof)) != 0) {
		SDMDRV_ERR("failed to copy_from_user()\n");
		return -EFAULT;
	}

	switch (cmd) {
	case BOOTPROF_IOC_READ:
		/*
		 * the profiles, from the image into the caller's memory: the
		 * log's latest chunk, data_len bytes of it
		 */
		return bootprof_sdmwl_linux_read_data(bootprof.data, bootprof.data_len);
	case BOOTPROF_IOC_WRITE:
		/*
		 * the profiles, from the caller's memory into the image: a new
		 * chunk of its log, the old one kept; the caller packed and
		 * checked them
		 */
		return bootprof_sdmwl_linux_write_data(bootprof.data, bootprof.data_len);
	default:
		SDMDRV_ERR("unknown cmd %u\n", cmd);
		return -ENOTTY;
	}
}

static struct file_operations bootprof_linux_fops = {
	.owner		= THIS_MODULE,
	.ioctl		= bootprof_linux_ioctl,
	.open		= bootprof_linux_open,
	.release	= bootprof_linux_release,
};

void bootprof_linux_cleanup(void)
{
	sdmdrv_cdev_del(BOOTPROF_LINUX_MINOR);
}

int bootprof_linux_init(void)
{
	return sdmdrv_cdev_add(BOOTPROF_LINUX_MINOR, &bootprof_linux_fops);
}
