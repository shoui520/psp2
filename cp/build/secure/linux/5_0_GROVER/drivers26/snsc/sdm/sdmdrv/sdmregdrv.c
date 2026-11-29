/*
 * sdmregdrv.c - /dev/sdmreg
 *
 * Minor 7 of the SDM driver: the SDM registry (sdmreg.c) for programs. The registry is
 * opened when the driver starts and stays open; each request opens it again first, which
 * does nothing once it is open. Closing the device writes the registry back.
 *
 * Also the registry's memory (a large registry takes whole pages) and its size, which
 * NBL passes in its arguments.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/slab.h>
#include <linux/gfp.h>
#include <asm/page.h>
#include <asm/uaccess.h>
#include <asm/semaphore.h>

#include "sdmdrv.h"
#include "sdm_nblargs.h"
#include "sdmreg.h"

#define SDMREGDRV_MINOR		7
#define SDMREG_KMALLOC_MAX	0x20000		/* larger blocks are whole pages */

#define SDMREGDRV_PRINTK(fmt, args...) \
	printk("%s: %s: " fmt, SDMREG_PRINTK_NAME, __func__, ##args)

/* the registry's lock, taken by every sdmreg_*() call */
DECLARE_MUTEX(sdmreg_sem);

static int sdmregdrv_release(struct inode *inode, struct file *file)
{
	int ret;

	ret = sdmreg_open();
	if (ret < 0) {
		SDMREGDRV_PRINTK("# sdmreg_open error: %d\n", ret);
		return ret;
	}
	ret = sdmreg_sync();
	if (ret < 0)
		SDMREGDRV_PRINTK("# sdmreg_sync error: %d\n", ret);
	return 0;
}

static int sdmregdrv_open(struct inode *inode, struct file *file)
{
	int ret;

	ret = sdmreg_open();
	if (ret < 0) {
		SDMREGDRV_PRINTK("# sdmreg_open error: %d\n", ret);
		return ret;
	}
	return 0;
}

void sdmreg_free(void *ptr, unsigned int size)
{
	int order;

	if (size <= SDMREG_KMALLOC_MAX) {
		kfree(ptr);
		return;
	}
	for (order = 0; size > (PAGE_SIZE << order); order++)
		;
	free_pages((unsigned long)ptr, order);
}

/* the registry's size, from NBL's arguments; -1 when there are none */
int sdmreg_get_registry_size(void)
{
	struct sdm_nblargs *nblargs;

	nblargs = sdm_nblargs_get();
	if (nblargs == NULL) {
		SDMREGDRV_PRINTK("# cannot get SDMreg size via NBLArgs\n");
		return -1;
	}
	return nblargs->sdmreg_size;
}

/*
 * sdmregdrv_ioctl - a request of the registry
 *
 * A name is SDMREG_NAME_LEN bytes in the caller's memory: the requests on one entry take
 * its address as arg, SDMREG_IOC_ADD* and SDMREG_IOC_GET take theirs in a struct
 * sdmreg_add_arg or sdmreg_get_arg. Returns the registry's result (SDMREG_IOC_GET and
 * SDMREG_IOC_QUERY_LEN: the value's length), -EFAULT, -ENOMEM, or -ENOIOCTLCMD.
 */
static int sdmregdrv_ioctl(struct inode *inode, struct file *file, unsigned int cmd,
			   unsigned long arg)
{
	struct sdmreg_add_arg add;
	struct sdmreg_get_arg get;
	char name[SDMREG_NAME_LEN + 1];
	void *val;
	int ret;

	ret = sdmreg_open();
	if (ret < 0) {
		SDMREGDRV_PRINTK("# sdmreg_open error: %d\n", ret);
		return ret;
	}
	name[SDMREG_NAME_LEN] = '\0';

	switch (cmd) {
	case SDMREG_IOC_ADD:
	case SDMREG_IOC_ADD_ASYNC:
		if (copy_from_user(&add, (void __user *)arg, sizeof(add)) != 0 ||
		    add.name == NULL || add.val == NULL || add.len == 0)
			return -EFAULT;
		val = kmalloc(add.len, GFP_KERNEL);
		if (val == NULL)
			return -ENOMEM;
		if (copy_from_user(name, (void __user *)add.name, SDMREG_NAME_LEN) != 0) {
			kfree(val);
			return -EFAULT;
		}
		if (copy_from_user(val, (void __user *)add.val, add.len) != 0) {
			kfree(val);
			return -EFAULT;
		}
		if (cmd == SDMREG_IOC_ADD)
			ret = sdmreg_add(name, val, add.len);
		else
			ret = sdmreg_add_async(name, val, add.len);
		kfree(val);
		return ret;
	case SDMREG_IOC_DEL:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_del(name);
	case SDMREG_IOC_DEL_ASYNC:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_del_async(name);
	case SDMREG_IOC_CLEAR:
		return sdmreg_clear();
	case SDMREG_IOC_CLEAR_ASYNC:
		return sdmreg_clear_async();
	case SDMREG_IOC_SYNC:
		return sdmreg_sync();
	case SDMREG_IOC_GET:
		if (copy_from_user(&get, (void __user *)arg, sizeof(get)) != 0)
			return -EFAULT;
		val = kmalloc(get.len, GFP_KERNEL);
		if (val == NULL)
			return -ENOMEM;
		if (copy_from_user(name, (void __user *)get.name, SDMREG_NAME_LEN) != 0) {
			kfree(val);
			return -EFAULT;
		}
		ret = sdmreg_get(name, val, get.len);
		if (ret > 0 && copy_to_user((void __user *)get.val, val, ret) != 0) {
			kfree(val);
			return -EFAULT;
		}
		kfree(val);
		return ret;
	case SDMREG_IOC_QUERY_LEN:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_query_len(name);
	case SDMREG_IOC_DUMP:
		return sdmreg_dump();
	case SDMREG_IOC_PROTECT:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_protect(name);
	case SDMREG_IOC_PROTECT_ASYNC:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_protect_async(name);
	case SDMREG_IOC_HIDE:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_hide(name);
	case SDMREG_IOC_HIDE_ASYNC:
		if (copy_from_user(name, (void __user *)arg, SDMREG_NAME_LEN) != 0)
			return -EFAULT;
		return sdmreg_hide_async(name);
	default:
		return -ENOIOCTLCMD;
	}
}

void *sdmreg_malloc(unsigned int size)
{
	int order;

	if (size <= SDMREG_KMALLOC_MAX)
		return kmalloc(size, GFP_KERNEL);
	for (order = 0; size > (PAGE_SIZE << order); order++)
		;
	return (void *)__get_free_pages(GFP_KERNEL, order);
}

static struct file_operations sdmregdrv_fops = {
	.owner		= THIS_MODULE,
	.ioctl		= sdmregdrv_ioctl,
	.open		= sdmregdrv_open,
	.release	= sdmregdrv_release,
};

/* the registry is opened here and stays open until the driver stops */
int __init sdmregdrv_init(void)
{
	int ret, err;

	ret = sdmreg_open();
	if (ret < 0) {
		SDMREGDRV_PRINTK("# sdmreg_open error: %d\n", ret);
		ret = -ENODEV;
	} else {
		err = sdmdrv_cdev_add(SDMREGDRV_MINOR, &sdmregdrv_fops);
		ret = 0;
		if (err < 0) {
			/* the registry is closed again: no device, no one to write it */
			SDMREGDRV_PRINTK("# cannot register %d\n", SDMREGDRV_MINOR);
			ret = err;
			err = sdmreg_close();
			if (err < 0) {
				SDMREGDRV_PRINTK("# sdmreg_close error: %d\n", err);
				ret = -ENODEV;
			}
		}
	}
	return ret;
}

void __exit sdmregdrv_exit(void)
{
	int ret;

	sdmdrv_cdev_del(SDMREGDRV_MINOR);
	ret = sdmreg_close();
	if (ret < 0)
		SDMREGDRV_PRINTK("# sdmreg_close error: %d\n", ret);
}

/* the registry's interface, for the other drivers (sdmreg.c is NBL's too, and exports nothing) */
EXPORT_SYMBOL(sdmreg_open);
EXPORT_SYMBOL(sdmreg_close);
EXPORT_SYMBOL(sdmreg_add);
EXPORT_SYMBOL(sdmreg_add_async);
EXPORT_SYMBOL(sdmreg_del);
EXPORT_SYMBOL(sdmreg_del_async);
EXPORT_SYMBOL(sdmreg_clear);
EXPORT_SYMBOL(sdmreg_clear_async);
EXPORT_SYMBOL(sdmreg_sync);
EXPORT_SYMBOL(sdmreg_get);
EXPORT_SYMBOL(sdmreg_query_len);
EXPORT_SYMBOL(sdmreg_dump);
EXPORT_SYMBOL(sdmreg_protect);
EXPORT_SYMBOL(sdmreg_protect_async);
EXPORT_SYMBOL(sdmreg_hide);
EXPORT_SYMBOL(sdmreg_hide_async);
EXPORT_SYMBOL(sdmreg_malloc);
EXPORT_SYMBOL(sdmreg_free);
