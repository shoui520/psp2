/*
 * sdmdrv_module.c - the SDM driver module
 *
 * Copyright 2008 Sony Corporation
 *
 * The SDM driver carries the Linux side of the boot loader's (NBL's) storage manager, SDM.
 * SDM keeps a table of named images on the disks the boot loader knows (the SDM table);
 * the boot loader and Linux both read it, and update it.
 *
 * This file is the module itself: it brings the driver's parts up in order and takes them
 * down in the reverse order (sdmdrv_subsys), and it owns what the parts share: the
 * character device region (major "major", one minor per device the parts add with
 * sdmdrv_cdev_add()) and the /proc/sdmdrv directory they put their entries in.
 *
 * The parts, in the order they are brought up:
 *
 *   /proc/sdmdrv     sdmdrv_proc_init(), here: the directory of the parts' /proc entries.
 *
 *   devices          sdmdrv_cdev_init(), here: the character device region.
 *
 *   sdm_nblargs      sdm_nblargs.c: the disks and the SDM table the boot loader passed to
 *                    Linux in its arguments (NBLArgs).
 *
 *   sdm_linux        sdm_linux.c: SDM on Linux: the disks as block devices, the table read
 *                    from and written to them, /proc/sdmdrv/devices and regions.
 *
 *   sdm_sdmwl        sdm_sdmwl.c: SDM's disks under sdmwl (sdmwl.c), the chunked store the
 *                    boot configuration, the boot profiles and the registry are kept in.
 *
 *   sdm_file         sdm_file.c: SDM images opened as files.
 *
 *   nblupdate        nblupdate/nblupdate_linux.c: /dev/nblupdate, which writes a new boot
 *                    loader into its SDM image (nblupdate/update_sdm.c).
 *
 *   nblcfg           nblcfg_sdmwl.c: /dev/nblcfg, the boot loader's configuration.
 *
 *   bootprof         bootprof/bootprof_linux.c: /dev/bootprof, the boot profiles
 *                    (bootprof/bootprof_sdmwl.c, bootprof/bootprof_sdmwl_linux.c).
 *
 *   sdmreg           sdmregdrv.c: /dev/sdmreg, the SDM registry (sdmreg.c): named values
 *                    kept encrypted (tlp.c, platform.c) in sdmwl.
 *
 *   sdmlog           sdmlog_proc.c: the SDM log (sdmlog.c), read and cleared through
 *                    /proc/sdmdrv.
 *
 * The parts after the devices may use any part before them; none uses a part after it.
 * When a part fails to come up, the parts already up are taken down again and the module
 * does not load.
 *
 * The character devices (major "major", default 252):
 *
 *   minor   device               added by
 *   0 - 3   (other drivers)      sdmdrv_cdev_add(), exported
 *   4       /dev/nblupdate       nblupdate/nblupdate_linux.c
 *   5       /dev/nblcfg          nblcfg_sdmwl.c
 *   6       /dev/bootprof        bootprof/bootprof_linux.c
 *   7       /dev/sdmreg          sdmregdrv.c
 *   8       the SDM log          sdmlog_proc.c
 *
 * A minor holds one device: sdmdrv_cdev_add() fails with -EBUSY on a minor in use, and
 * sdmdrv_cdev_del() frees it again.
 *
 * Exports: sdmdrv_cdev_add() and sdmdrv_cdev_del(), for the drivers that add devices of
 * their own in the region.
 */

#include <linux/module.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/proc_fs.h>
#include <linux/spinlock.h>
#include <linux/errno.h>

#include "sdmdrv.h"

/*
 * Parameters
 */

/* the major number of the driver's character devices */
static unsigned int major = 252;
module_param(major, uint, 0);

MODULE_LICENSE("Proprietary");
MODULE_AUTHOR("Sony Corporation");
MODULE_DESCRIPTION("SDM driver");

static int sdmdrv_proc_init(void);
static void sdmdrv_proc_cleanup(void);
static int sdmdrv_cdev_init(void);
static void sdmdrv_cdev_cleanup(void);

/*
 * The parts of the driver
 */

/**
 * struct sdmdrv_subsys - one part of the driver
 * @init: brings the part up; a negative errno on failure. NULL: nothing to do.
 * @exit: takes the part down. NULL: nothing to do.
 */
struct sdmdrv_subsys {
	int (*init)(void);
	void (*exit)(void);
};

/*
 * In the order they are brought up: a part may use the parts before it (every part uses
 * the character devices and /proc/sdmdrv; the devices use the SDM table, which sdm_linux
 * reads from the disks sdm_nblargs found in the boot loader's arguments).
 */
static const struct sdmdrv_subsys sdmdrv_subsys[] = {
	{
		.init	= sdmdrv_proc_init,
		.exit	= sdmdrv_proc_cleanup,
	},
	{
		.init	= sdmdrv_cdev_init,
		.exit	= sdmdrv_cdev_cleanup,
	},
	{
		.init	= sdm_nblargs_init,
		.exit	= sdm_nblargs_cleanup,
	},
	{
		.init	= sdm_linux_init,
		.exit	= sdm_linux_cleanup,
	},
	{
		.init	= sdm_sdmwl_init,
		.exit	= NULL,
	},
	{
		.init	= sdm_file_init,
		.exit	= sdm_file_cleanup,
	},
	{
		.init	= nblupdate_linux_init,
		.exit	= nblupdate_linux_cleanup,
	},
	{
		.init	= nblcfg_sdmwl_init,
		.exit	= nblcfg_sdmwl_cleanup,
	},
	{
		.init	= bootprof_linux_init,
		.exit	= bootprof_linux_cleanup,
	},
	{
		.init	= sdmregdrv_init,
		.exit	= sdmregdrv_exit,
	},
	{
		.init	= sdmlog_proc_init,
		.exit	= sdmlog_proc_exit,
	},
};

/*
 * /proc/sdmdrv
 */

static struct proc_dir_entry *sdmdrv_proc_root;

/*
 * Character devices
 */

/* the device added at each minor, NULL when the minor is free */
static struct cdev *sdmdrv_cdev[SDMDRV_NR_MINORS];

/* guards sdmdrv_cdev[] */
static DEFINE_SPINLOCK(sdmdrv_cdev_lock);

/*
 * Subsystems
 */

/**
 * sdmdrv_subsys_init - bring the parts of the driver up
 *
 * Calls every part's init in order. When one fails, the parts already up are taken down
 * again, in the reverse order, and its error is returned. A part without an init is
 * skipped.
 */
static int __init sdmdrv_subsys_init(void)
{
	int i;
	int ret;

	for (i = 0; i < ARRAY_SIZE(sdmdrv_subsys); i++) {
		if (sdmdrv_subsys[i].init != NULL) {
			ret = sdmdrv_subsys[i].init();
			if (ret < 0) {
				SDMDRV_ERR("failed to init()\n");

				/* the parts already up are taken down again */
				for (i--; i >= 0; i--) {
					if (sdmdrv_subsys[i].exit != NULL)
						sdmdrv_subsys[i].exit();
				}
				return ret;
			}
		}
	}

	return 0;
}

/**
 * sdmdrv_subsys_exit - take the parts of the driver down
 *
 * Calls every part's exit, in the reverse order of sdmdrv_subsys_init().
 */
static void __exit sdmdrv_subsys_exit(void)
{
	int i;

	for (i = ARRAY_SIZE(sdmdrv_subsys) - 1; i >= 0; i--) {
		if (sdmdrv_subsys[i].exit != NULL)
			sdmdrv_subsys[i].exit();
	}
}

/*
 * Character devices
 */

/**
 * sdmdrv_cdev_init - reserve the driver's character device region
 *
 * Minors 0 to SDMDRV_NR_MINORS - 1 of the major given by the "major" parameter. The parts
 * add their devices in the region with sdmdrv_cdev_add().
 *
 * Fails when the region is taken: the module was loaded with a "major" in use.
 */
static int __init sdmdrv_cdev_init(void)
{
	int ret;

	ret = register_chrdev_region(MKDEV(major, 0), SDMDRV_NR_MINORS, SDMDRV_NAME);
	if (ret < 0) {
		SDMDRV_ERR("failed to register_chrdev_region()\n");
		return ret;
	}

	return 0;
}

/**
 * sdmdrv_cdev_cleanup - release the driver's character device region
 */
static void __exit sdmdrv_cdev_cleanup(void)
{
	unregister_chrdev_region(MKDEV(major, 0), SDMDRV_NR_MINORS);
}

/**
 * sdmdrv_cdev_add - add a character device of the driver
 * @minor: its minor, below SDMDRV_NR_MINORS
 * @fops: its file operations
 *
 * Fails with -EBUSY when a device has the minor already; returns 0 or a negative errno.
 */
int sdmdrv_cdev_add(unsigned int minor, struct file_operations *fops)
{
	int ret;
	struct cdev *cdev;
	dev_t dev = MKDEV(major, minor);

	if (minor >= SDMDRV_NR_MINORS) {
		SDMDRV_ERR("invalid minor %d\n", minor);
		return -EINVAL;
	}

	/* the device, with the part's operations, held by this module */
	/* while it is open */
	cdev = cdev_alloc();
	if (cdev == NULL) {
		SDMDRV_ERR("failed to cdev_alloc()\n");
		return -ENOMEM;
	}

	cdev->ops = fops;
	cdev->owner = THIS_MODULE;

	/*
	 * live from here on: an open() of the device may reach the part's operations
	 */
	ret = cdev_add(cdev, dev, 1);
	if (ret < 0) {
		SDMDRV_ERR("failed to cdev_add()\n");
		cdev_del(cdev);
		return ret;
	}
	/*
	 * the minor: the first part to take it keeps it
	 */
	spin_lock(&sdmdrv_cdev_lock);
	if (sdmdrv_cdev[minor] != NULL) {
		spin_unlock(&sdmdrv_cdev_lock);
		SDMDRV_ERR("minor %u is used already\n", minor);
		cdev_del(cdev);
		return -EBUSY;
	}
	sdmdrv_cdev[minor] = cdev;
	spin_unlock(&sdmdrv_cdev_lock);

	return 0;
}
EXPORT_SYMBOL(sdmdrv_cdev_add);

/**
 * sdmdrv_cdev_del - remove a character device sdmdrv_cdev_add() added
 * @minor: its minor
 *
 * The minor is freed first, then the device is deleted: from here on no new open()
 * reaches the part, and the minor can be added again. A device that is open still
 * works until it is closed (cdev_del()).
 *
 * The part calls it from its exit, for the minor its init added:
 * sdmdrv_cdev_add() and sdmdrv_cdev_del() come in pairs.
 * A minor that holds no device is reported and left alone; so is a minor outside the
 * region.
 */
void sdmdrv_cdev_del(unsigned int minor)
{
	struct cdev *cdev;

	if (minor >= SDMDRV_NR_MINORS) {
		SDMDRV_ERR("invalid minor %d\n", minor);
		return;
	}

	/* free the minor */
	spin_lock(&sdmdrv_cdev_lock);
	cdev = sdmdrv_cdev[minor];
	if (cdev == NULL) {
		spin_unlock(&sdmdrv_cdev_lock);
		SDMDRV_ERR("minor %u isn't used yet\n", minor);
		return;
	}
	sdmdrv_cdev[minor] = NULL;
	spin_unlock(&sdmdrv_cdev_lock);

	cdev_del(cdev);
}
EXPORT_SYMBOL(sdmdrv_cdev_del);

/*
 * /proc/sdmdrv
 */

/* the driver's /proc directory, for the parts' entries */
struct proc_dir_entry *sdmdrv_proc_get_root(void)
{
	return sdmdrv_proc_root;
}

static int __init sdmdrv_proc_init(void)
{
	sdmdrv_proc_root = proc_mkdir(SDMDRV_NAME, NULL);
	if (sdmdrv_proc_root == NULL) {
		SDMDRV_ERR("failed to proc_mkdir()\n");
		return -ENOMEM;
	}
	sdmdrv_proc_root->owner = THIS_MODULE;

	return 0;
}

/**
 * sdmdrv_proc_cleanup - remove /proc/sdmdrv
 *
 * The last part down: every other part has removed its entries by then.
 */
static void __exit sdmdrv_proc_cleanup(void)
{
	remove_proc_entry(SDMDRV_NAME, NULL);
}

/*
 * Module
 *
 * sdmdrv_init() and sdmdrv_exit() are the module's init and exit: the parts come up when
 * the module is loaded and go down when it is unloaded.
 */

/**
 * sdmdrv_init - load the driver
 *
 * Prints the driver's version and brings its parts up. When a part fails, the parts
 * already up are taken down again (sdmdrv_subsys_init()) and the module does not load:
 * the error is the part's.
 */
static int __init sdmdrv_init(void)
{
	int ret;

	printk(KERN_INFO "sdmdrv : %s\n", SDMDRV_VERSION);

	ret = sdmdrv_subsys_init();
	if (ret < 0)
		SDMDRV_ERR("failed to sdmdrv_subsys_init()\n");

	return ret;
}

/**
 * sdmdrv_exit - unload the driver
 */
static void __exit sdmdrv_exit(void)
{
	sdmdrv_subsys_exit();
}

module_init(sdmdrv_init);
module_exit(sdmdrv_exit);
