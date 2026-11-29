/*
 * nblcfg_sdmwl.c - /dev/nblcfg, the NBL boot config
 *
 * Minor 5 of the SDM driver. The config is read from its log ("nblconfig") when the device
 * is opened and written back, as the log's next chunk, when it is closed after a change.
 * One program at a time has the device open.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/stddef.h>
#include <asm/atomic.h>
#include <asm/uaccess.h>

#include "sdmdrv.h"
#include "sdmwl.h"
#include "nblcfg.h"

#define NBLCFG_MINOR		5
#define NBLCFG_NAME		"nblconfig"
#define NBLCFG_CHUNK_SIZE	4096		/* a chunk of the log, one sector */
#define NBLCFG_READ_RETRY	2

static unsigned short nblcfg_calc_cksum(struct nblcfg *cfg)
{
	const unsigned char *p = (const unsigned char *)cfg;
	unsigned short sum = 0;
	int i;

	for (i = 0; i < offsetof(struct nblcfg, cksum); i++)
		sum += p[i];
	return sum;
}

static int nblcfg_isvalid(void *chunk)
{
	struct nblcfg *cfg = chunk;

	if (cfg->magic != NBLCFG_MAGIC)
		return 0;
	return cfg->cksum == nblcfg_calc_cksum(cfg);
}

static int nblcfg_setcksum(void *chunk)
{
	struct nblcfg *cfg = chunk;

	return cfg->cksum = nblcfg_calc_cksum(cfg);
}

static const struct sdmwl_chunk nblcfg_chunk = {
	.size		= NBLCFG_CHUNK_SIZE,
	.color_offset	= offsetof(struct nblcfg, color),
	.isvalid	= nblcfg_isvalid,
	.setcrc		= nblcfg_setcksum,
};

static int nblcfg_modified;			/* the config changed since it was read */
static void *nblcfg_buf;			/* sdmwl's chunk buffer */
static struct nblcfg *nblcfg;			/* the config, a chunk */
static struct sdmwl_desc nblcfg_desc;
static atomic_t nblcfg_available = ATOMIC_INIT(1);

static int nblcfg_release(struct inode *inode, struct file *file)
{
	int ret = 0;

	/* a changed config is written as the log's next chunk */
	if (nblcfg_modified) {
		if (sdmwl_write_chunk(&nblcfg_desc, nblcfg) == 0) {
			nblcfg_modified = 0;
		} else {
			printk(KERN_WARNING "# failed to write nblconfig\n");
			ret = -EIO;
		}
	}
	sdmwl_close(&nblcfg_desc);
	atomic_inc(&nblcfg_available);
	return ret;
}

static int nblcfg_ioctl(struct inode *inode, struct file *file, unsigned int cmd,
			unsigned long arg)
{
	struct nblcfg_info info;
	unsigned char ksel;

	if (iminor(inode) != NBLCFG_MINOR)
		return -ENODEV;

	switch (cmd) {
	case NBLCFG_IOC_BOOTDONE:
		nblcfg->bootstat = NBLCFG_BOOTSTAT_BOOTDONE;
		nblcfg_modified = 1;
		break;
	case NBLCFG_IOC_KSEL:
		ksel = arg;
		if (ksel != NBLCFG_KSEL_RECOVERY && ksel != NBLCFG_KSEL_NORMAL)
			return -EINVAL;
		nblcfg->ksel = ksel;
		nblcfg_modified = 1;
		break;
	case NBLCFG_IOC_SHOW:
		info.bootstat = nblcfg->bootstat;
		info.ksel = nblcfg->ksel;
		info.retry_count = nblcfg->retry_count;
		if (copy_to_user((void __user *)arg, &info, sizeof(info)) != 0)
			return -EFAULT;
		break;
	default:
		return -ENOIOCTLCMD;
	}

	return 0;
}

static int nblcfg_open(struct inode *inode, struct file *file)
{
	int ret, err, retry;

	if (iminor(inode) != NBLCFG_MINOR)
		return -ENODEV;

	if (!atomic_dec_and_test(&nblcfg_available)) {
		atomic_inc(&nblcfg_available);
		return -EBUSY;
	}

	ret = sdmwl_open(NBLCFG_NAME, &nblcfg_chunk, nblcfg_buf, &nblcfg_desc);
	if (ret != 0) {
		printk(KERN_WARNING "# sdmwl_open() failed for '%s'.\n", NBLCFG_NAME);
		ret = -ENODEV;
	} else {
		/* the latest chunk, read once more if the first read fails */
		retry = 0;
		do {
			err = sdmwl_read_chunk(&nblcfg_desc, 0, nblcfg);
			retry++;
			if (err == 0)
				break;
		} while (retry != NBLCFG_READ_RETRY);

		if (err == 0 || err == SDMWL_ERR_CORRUPT) {
			/* a log with no valid chunk starts from the defaults */
			if (err != 0) {
				printk(KERN_INFO "# no valid nblconfig found, initializing...\n");
				memset(nblcfg, 0xff, NBLCFG_CHUNK_SIZE);
				nblcfg->magic = NBLCFG_MAGIC;
				nblcfg->bootstat = NBLCFG_BOOTSTAT_BOOTDONE;
				nblcfg->ksel = NBLCFG_KSEL_RECOVERY;
				nblcfg->retry_count = 0;
			}
			nblcfg_modified = 0;
			return 0;
		}
		printk(KERN_WARNING "# read error while reading nblconfig\n");
		sdmwl_close(&nblcfg_desc);
		ret = -EIO;
	}

	atomic_inc(&nblcfg_available);
	return ret;
}

static struct file_operations nblcfg_fops = {
	.owner		= THIS_MODULE,
	.ioctl		= nblcfg_ioctl,
	.open		= nblcfg_open,
	.release	= nblcfg_release,
};

int __init nblcfg_sdmwl_init(void)
{
	int ret;

	nblcfg_buf = kmalloc(NBLCFG_CHUNK_SIZE, GFP_KERNEL);
	nblcfg = kmalloc(NBLCFG_CHUNK_SIZE, GFP_KERNEL);
	if (nblcfg_buf == NULL || nblcfg == NULL) {
		ret = -ENOMEM;
	} else {
		ret = sdmdrv_cdev_add(NBLCFG_MINOR, &nblcfg_fops);
		if (ret >= 0)
			return 0;
		printk("cannot register nblcfg as a sdmdrv driver\n");
	}

	if (nblcfg_buf != NULL)
		kfree(nblcfg_buf);
	if (nblcfg != NULL)
		kfree(nblcfg);
	return ret;
}

void __exit nblcfg_sdmwl_cleanup(void)
{
	sdmdrv_cdev_del(NBLCFG_MINOR);
	kfree(nblcfg_buf);
	kfree(nblcfg);
}

EXPORT_SYMBOL(nblcfg_sdmwl_init);
EXPORT_SYMBOL(nblcfg_sdmwl_cleanup);
