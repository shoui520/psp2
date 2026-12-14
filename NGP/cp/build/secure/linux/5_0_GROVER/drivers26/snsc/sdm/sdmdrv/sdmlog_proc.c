/*
 * sdmlog_proc.c - the SDM log on Linux
 *
 * Minor 8 of the SDM driver: the SDM log (sdmlog.c) for programs. Reading the device
 * reads the log as text; writing it adds a message and writes it. An ioctl adds a message
 * without writing it (its argument is the message), or, given an empty string followed by
 * ":sync", ":clear" or ":show", writes the log, erases it or prints it.
 *
 * Also what the log takes from the platform: its lock, memory, time and the copy to the
 * reader.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/gfp.h>
#include <linux/time.h>
#include <linux/preempt.h>
#include <asm/page.h>
#include <asm/system.h>
#include <asm/uaccess.h>
#include <asm/semaphore.h>

#include "sdmdrv.h"
#include "sdmlog.h"

#define SDMLOG_PROC_MINOR	8
#define SDMLOG_MSG_MAX		1023		/* a program's message, without its 0 */
#define SDMLOG_KMALLOC_MAX	0x20000		/* larger blocks are whole pages */

/* the log's lock, taken by every sdmlog_*() call but sdmlog_add_intr() */
DECLARE_MUTEX(sdmlog_semlock);

unsigned long sdmlog_flags_saved;

/* the message a program passes, and its lock */
static char sdmlog_proc_buf[SDMLOG_MSG_MAX + 1];
static DECLARE_MUTEX(sdmlog_proc_sem);

static int sdmlog_proc_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int sdmlog_proc_release(struct inode *inode, struct file *file)
{
	return 0;
}

void sdmlog_copy_to_user(char *to, const char *from, unsigned int n)
{
	if (copy_to_user((char __user *)to, from, n) != 0)
		printk("%s: cannot copy data to user space.\n", __func__);
}

/* the time now, in seconds since 1970 */
int sdmlog_gettime(void)
{
	struct timeval tv;

	do_gettimeofday(&tv);
	return tv.tv_sec;
}

void sdmlog_intr_unlock(void)
{
	raw_local_irq_restore(sdmlog_flags_saved);
	preempt_enable();
}

/* lock out interrupts and preemption, for the chunk in memory */
void sdmlog_intr_lock(void)
{
	unsigned long flags;

	raw_local_irq_save(flags);
	preempt_disable();
	sdmlog_flags_saved = flags;
}

void sdmlog_free(void *ptr, unsigned int size)
{
	if (size <= SDMLOG_KMALLOC_MAX) {
		kfree(ptr);
		return;
	}
	free_pages((unsigned long)ptr, get_order(size));
}

static ssize_t sdmlog_proc_read(struct file *file, char __user *buf, size_t count,
				loff_t *ppos)
{
	ssize_t ret = -EFAULT;
	int pos;

	if (access_ok(VERIFY_WRITE, buf, count)) {
		ret = count;
		if (count != 0) {
			pos = *ppos;
			ret = sdmlog_read((char *)buf, count, &pos);
			*ppos = pos;
		}
	}
	return ret;
}

void *sdmlog_malloc(unsigned int size)
{
	if (size <= SDMLOG_KMALLOC_MAX)
		return kmalloc(size, GFP_KERNEL);
	return (void *)__get_free_pages(GFP_KERNEL, get_order(size));
}

/*
 * sdmlog_proc_ioctl - add a message, or a command of the log
 *
 * arg is a string in the caller's memory; one starting with its 0 is a command, the
 * string after it.
 */
static int sdmlog_proc_ioctl(struct inode *inode, struct file *file, unsigned int cmd,
			     unsigned long arg)
{
	const char *command = sdmlog_proc_buf + 1;
	char c;
	int len, ret;

	down(&sdmlog_proc_sem);
	for (len = 0; len < SDMLOG_MSG_MAX; len++) {
		if (get_user(c, (char __user *)arg + len) != 0) {
			up(&sdmlog_proc_sem);
			return SDMLOG_ERR_INVAL;
		}
		if (len != 0 && c == '\0')
			break;
		sdmlog_proc_buf[len] = c;
	}
	sdmlog_proc_buf[len] = '\0';

	if (sdmlog_proc_buf[0] == '\0' && len != 0) {
		if (strcmp(command, ":sync") == 0)
			ret = sdmlog_sync();
		else if (strcmp(command, ":clear") == 0)
			ret = sdmlog_clear();
		else if (strcmp(command, ":show") == 0)
			ret = sdmlog_show();
		else
			ret = SDMLOG_ERR_INVAL;
	} else {
		ret = sdmlog_add_async(sdmlog_proc_buf);
	}
	up(&sdmlog_proc_sem);
	return ret;
}

/* add a message and write it; a longer one is cut at SDMLOG_MSG_MAX */
static ssize_t sdmlog_proc_write(struct file *file, const char __user *buf, size_t count,
				 loff_t *ppos)
{
	size_t len;
	int ret;

	down(&sdmlog_proc_sem);
	if (count > SDMLOG_MSG_MAX - 1)
		len = SDMLOG_MSG_MAX;
	else
		len = count;
	if (copy_from_user(sdmlog_proc_buf, buf, len) != 0) {
		up(&sdmlog_proc_sem);
		return SDMLOG_ERR_INVAL;
	}
	sdmlog_proc_buf[len] = '\0';
	ret = sdmlog_add(sdmlog_proc_buf);
	if (ret < 0) {
		up(&sdmlog_proc_sem);
		return ret;
	}
	up(&sdmlog_proc_sem);
	return count;
}

static struct file_operations sdmlog_proc_fops = {
	.owner		= THIS_MODULE,
	.read		= sdmlog_proc_read,
	.write		= sdmlog_proc_write,
	.ioctl		= sdmlog_proc_ioctl,
	.open		= sdmlog_proc_open,
	.release	= sdmlog_proc_release,
};

/* the log is opened here and stays open until the driver stops */
int __init sdmlog_proc_init(void)
{
	int ret, result;

	ret = sdmlog_open();
	if (ret != 0) {
		printk("%s: failed to sdmlog_open()\n", __func__);
		result = -EIO;
	} else {
		result = 0;
		ret = sdmdrv_cdev_add(SDMLOG_PROC_MINOR, &sdmlog_proc_fops);
		if (ret < 0) {
			/* the log is closed again: no device, no one to read it */
			printk("%s: failed to sdmdrv_cdev_add()\n", __func__);
			result = ret;
			if (sdmlog_close() != 0) {
				printk("%s: failed to sdmlog_close()\n", __func__);
				result = -EIO;
			}
		}
	}
	return result;
}

void __exit sdmlog_proc_exit(void)
{
	sdmdrv_cdev_del(SDMLOG_PROC_MINOR);
	if (sdmlog_close() != 0)
		printk("%s: failed to sdmlog_close()\n", __func__);
}

/* the log's interface, for the other drivers (sdmlog.c is NBL's too, and exports nothing) */
EXPORT_SYMBOL(sdmlog_proc_init);
EXPORT_SYMBOL(sdmlog_proc_exit);
EXPORT_SYMBOL(sdmlog_open);
EXPORT_SYMBOL(sdmlog_close);
EXPORT_SYMBOL(sdmlog_add);
EXPORT_SYMBOL(sdmlog_add_async);
EXPORT_SYMBOL(sdmlog_add_intr);
EXPORT_SYMBOL(sdmlog_clear);
EXPORT_SYMBOL(sdmlog_sync);
EXPORT_SYMBOL(sdmlog_show);
EXPORT_SYMBOL(sdmlog_read);
