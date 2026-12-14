/*
 * sdm_linux.c - the SDM table on Linux
 *
 * NBL keeps the SDM table and passes a copy to Linux through NBLArgs; this part registers
 * that copy as the table's target (read-only: the table is written by NBL), registers the
 * disks the other parts bring up, and shows the images and the disks in
 * /proc/<sdmdrv>/sdm/regions and /proc/<sdmdrv>/sdm/devices. Every call into sdm.c holds
 * sdm_lock_sem.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <asm/semaphore.h>

#include "sdmdrv.h"
#include "sdm.h"
#include "sdm_nblargs.h"

#define SDM_LINUX_CRC32_POLY	0xedb88320	/* the reflected CRC-32 polynomial */

DECLARE_MUTEX(sdm_lock_sem);

static int sdm_linux_read_table(int devindex, void *buf, unsigned int offset,
				unsigned int size, int flags);
static int sdm_linux_write_table(int devindex, const void *buf, unsigned int offset,
				 unsigned int size, int flags);

static struct sdm_target sdm_linux_target = {
	.read_table	= sdm_linux_read_table,
	.write_table	= sdm_linux_write_table,
};

static int sdm_linux_proc_regions_open(struct inode *inode, struct file *file);
static int sdm_linux_proc_devices_open(struct inode *inode, struct file *file);

static struct file_operations sdm_linux_proc_regions_fops = {
	.owner		= THIS_MODULE,
	.open		= sdm_linux_proc_regions_open,
	.read		= seq_read,
	.llseek		= seq_lseek,
	.release	= single_release,
};

static struct file_operations sdm_linux_proc_devices_fops = {
	.owner		= THIS_MODULE,
	.open		= sdm_linux_proc_devices_open,
	.read		= seq_read,
	.llseek		= seq_lseek,
	.release	= single_release,
};

static int sdm_linux_crc32_initialized;
static unsigned int sdm_linux_crc32_table[256];

static struct sdm_nblargs *sdm_linux_nblargs;
static struct sdm_table *sdm_linux_table;
static unsigned int sdm_linux_table_size;
static struct proc_dir_entry *sdm_linux_proc_root;
static struct proc_dir_entry *sdm_linux_proc_dir;

void sdm_linux_crc32_init(void)
{
	unsigned int i, j, crc;

	i = 0;
	do {
		crc = i;
		j = 0;
		do {
			crc = (crc & 1) ? SDM_LINUX_CRC32_POLY ^ (crc >> 1) : crc >> 1;
			j++;
		} while (j != 8);
		sdm_linux_crc32_table[i] = crc;
		i++;
	} while (i != 256);
	sdm_linux_crc32_initialized = 1;
}

unsigned int sdm_linux_crc32(unsigned int crc, const void *buf, unsigned int len)
{
	const unsigned char *p = buf;
	unsigned int i;

	if (!sdm_linux_crc32_initialized)
		sdm_linux_crc32_init();

	crc = ~crc;
	for (i = 0; i != len; i++)
		crc = sdm_linux_crc32_table[(crc ^ p[i]) & 0xff] ^ (crc >> 8);
	return ~crc;
}

/* the table is NBL's: Linux does not write it */
static int sdm_linux_write_table(int devindex, const void *buf, unsigned int offset,
				 unsigned int size, int flags)
{
	return -1;
}

void sdm_linux_unregister_disk(struct sdm_disk_info *pdisk)
{
}

/* the copy of the table NBL passed */
static int sdm_linux_read_table(int devindex, void *buf, unsigned int offset,
				unsigned int size, int flags)
{
	if (buf == NULL)
		return -1;
	memcpy(buf, sdm_linux_table, size < sdm_linux_table_size ? size : sdm_linux_table_size);
	return 0;
}

static int sdm_linux_proc_devices_seq_show(struct seq_file *m, void *v);
static int sdm_linux_proc_regions_seq_show(struct seq_file *m, void *v);

static int sdm_linux_proc_regions_open(struct inode *inode, struct file *file)
{
	return single_open(file, sdm_linux_proc_regions_seq_show, NULL);
}

static int sdm_linux_proc_devices_open(struct inode *inode, struct file *file)
{
	return single_open(file, sdm_linux_proc_devices_seq_show, NULL);
}

static int sdm_linux_proc_regions_seq_show(struct seq_file *m, void *v)
{
	struct sdm_table *table;
	struct sdm_image_desc *desc;
	struct sdm_disk_info *disk;
	unsigned int i;

	down(&sdm_lock_sem);

	seq_printf(m, "      ");
	seq_printf(m, " %-16s", "name:");
	seq_printf(m, " %-4s", "dev:");
	seq_printf(m, " %-10s", "start:");
	seq_printf(m, " %-10s", "sectors:");
	seq_printf(m, " %-10s", "offset:");
	seq_printf(m, " %-10s", "size:");
	seq_printf(m, "\n");

	table = sdm_get_table();
	if (table != NULL) {
		for (desc = table->desc, i = 0; i < table->max_descs; i++, desc++) {
			if (desc == NULL || desc->magic != SDM_MAGIC)
				continue;
			disk = sdm_get_disk_info(desc->devindex);
			if (disk == NULL)
				continue;
			seq_printf(m, "sdm%c :", 'a' + i);
			seq_printf(m, " %-16s", desc->name);
			seq_printf(m, " %-4d", desc->devindex);
			seq_printf(m, " 0x%08x", desc->start_sector);
			seq_printf(m, " 0x%08x", desc->num_sectors);
			seq_printf(m, " 0x%08x", desc->start_sector * disk->sector_size);
			seq_printf(m, " 0x%08x", disk->sector_size * desc->num_sectors);
			seq_printf(m, "\n");
		}
	}

	up(&sdm_lock_sem);
	return 0;
}

static int sdm_linux_proc_devices_seq_show(struct seq_file *m, void *v)
{
	struct sdm_disk_info *disk;
	int i, numdev;

	down(&sdm_lock_sem);

	seq_printf(m, "   ");
	seq_printf(m, " %-16s", "name:");
	seq_printf(m, " %-10s", "sec_size:");
	seq_printf(m, " %-10s", "start:");
	seq_printf(m, " %-10s", "sectors:");
	seq_printf(m, " %-10s", "size:");
	seq_printf(m, " %s", "description:");
	seq_printf(m, "\n");

	numdev = sdm_get_numdev();
	for (i = 0; i < numdev; i++) {
		disk = sdm_get_disk_info(i);
		if (disk == NULL)
			continue;
		seq_printf(m, "%d :", i);
		seq_printf(m, " %-16s", disk->name);
		seq_printf(m, " 0x%08x", disk->sector_size);
		seq_printf(m, " 0x%08x", disk->start_sector);
		seq_printf(m, " 0x%08x", disk->total_sectors);
		seq_printf(m, " 0x%08x", disk->total_sectors * disk->sector_size);
		seq_printf(m, " %s", disk->description);
		seq_printf(m, "\n");
	}

	up(&sdm_lock_sem);
	return 0;
}

static inline int sdm_linux_proc_init(void)
{
	struct proc_dir_entry *entry;

	sdm_linux_proc_root = sdmdrv_proc_get_root();
	if (sdm_linux_proc_root == NULL) {
		SDM_ERR("failed to sdmdrv_proc_get_root()\n");
		return -ENOMEM;
	}

	sdm_linux_proc_dir = proc_mkdir("sdm", sdm_linux_proc_root);
	if (sdm_linux_proc_dir == NULL) {
		SDM_ERR("failed to proc_mkdir()\n");
		return -ENOMEM;
	}
	sdm_linux_proc_dir->owner = THIS_MODULE;

	entry = create_proc_entry("regions", 0, sdm_linux_proc_dir);
	if (entry == NULL) {
		SDM_ERR("failed to create_proc_entry()\n");
	} else {
		entry->owner = THIS_MODULE;
		entry->proc_fops = &sdm_linux_proc_regions_fops;

		entry = create_proc_entry("devices", 0, sdm_linux_proc_dir);
		if (entry != NULL) {
			entry->owner = THIS_MODULE;
			entry->proc_fops = &sdm_linux_proc_devices_fops;
			return 0;
		}
		SDM_ERR("failed to create_proc_entry()\n");
		remove_proc_entry("regions", NULL);
	}
	remove_proc_entry("sdm", NULL);
	return -ENOMEM;
}

static void sdm_linux_proc_cleanup(void)
{
	remove_proc_entry("devices", sdm_linux_proc_dir);
	remove_proc_entry("regions", sdm_linux_proc_dir);
	remove_proc_entry("sdm", sdm_linux_proc_root);
}

int __init sdm_linux_init(void)
{
	int ret;

	sdm_linux_crc32_init();

	sdm_linux_nblargs = sdm_nblargs_get();
	if (sdm_linux_nblargs == NULL) {
		SDM_ERR("failed to sdm_nblargs_get()\n");
		return -ENODEV;
	}
	sdm_linux_table = sdm_nblargs_get_table(&sdm_linux_table_size);
	if (sdm_linux_table == NULL) {
		SDM_ERR("failed to sdm_nblargs_get_table()\n");
		return -ENODEV;
	}

	down(&sdm_lock_sem);
	if (sdm_register_target(sdm_linux_nblargs->numdev, sdm_linux_nblargs->master,
				sdm_linux_table->max_descs, &sdm_linux_target) != 0) {
		up(&sdm_lock_sem);
		SDM_ERR("failed to sdm_register_target()\n");
		return -EIO;
	}
	up(&sdm_lock_sem);

	ret = sdm_linux_proc_init();
	if (ret != 0) {
		SDM_ERR("failed to sdm_linux_proc_init()\n");
		down(&sdm_lock_sem);
		if (sdm_unregister() != 0) {
			SDM_ERR("failed to sdm_unregister()\n");
			ret = -EIO;
		}
		up(&sdm_lock_sem);
		return ret;
	}
	return 0;
}

void __exit sdm_linux_cleanup(void)
{
	sdm_linux_proc_cleanup();

	down(&sdm_lock_sem);
	if (sdm_unregister() != 0)
		SDM_ERR("failed to sdm_unregister()\n");
	up(&sdm_lock_sem);
}

/* a disk NBL knows by name, at the index NBL gave it */
int sdm_linux_register_disk(struct sdm_disk_info *pdisk)
{
	int devindex;

	if (pdisk == NULL) {
		SDM_ERR("pdisk is NULL\n");
		return -EINVAL;
	}

	devindex = sdm_nblargs_find_disk(pdisk->name);
	if (devindex < 0) {
		SDM_ERR("failed to sdm_nblargs_find_disk()\n");
		return devindex;
	}

	down(&sdm_lock_sem);
	if (sdm_register_disk(devindex, pdisk) != 0) {
		up(&sdm_lock_sem);
		SDM_ERR("failed to sdm_register_disk()\n");
		return -EIO;
	}
	up(&sdm_lock_sem);
	return 0;
}

EXPORT_SYMBOL(sdm_linux_crc32);
