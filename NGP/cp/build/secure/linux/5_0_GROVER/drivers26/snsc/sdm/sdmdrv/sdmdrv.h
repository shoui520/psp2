/*
 * sdmdrv.h - interfaces shared by the parts of the SDM driver
 *
 * The SDM driver (sdmdrv.ko) carries the Linux side of the boot loader's storage manager:
 * the SDM table and its disks, the NBL update and boot config devices, boot profiles,
 * the SDM registry and the SDM log. sdmdrv_module.c brings the parts up in order.
 */
#ifndef SDMDRV_H
#define SDMDRV_H

#ifdef __KERNEL__
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#else
#include "stand.h"
#endif

#define SDMDRV_NAME		"sdmdrv"
#define SDMDRV_VERSION		"5.0-GROVER_20100930"
#define SDMDRV_NR_MINORS	9

#ifdef __KERNEL__
#define SDMDRV_ERR(fmt, args...) \
	printk(KERN_ERR " # [%s] %s():%d: " fmt, __FILE__, __FUNCTION__, __LINE__, ##args)
#else
/* the driver's files NBL builds: NBL's message, and printf() for printk() */
#define SDMDRV_ERR(fmt, args...)	NBL_ERR(fmt, ##args)
#define printk				printf
#define KERN_WARNING			""
#endif

#ifdef __KERNEL__
/* sdmdrv_module.c */
struct proc_dir_entry *sdmdrv_proc_get_root(void);
int sdmdrv_cdev_add(unsigned int minor, struct file_operations *fops);
void sdmdrv_cdev_del(unsigned int minor);

/* the parts, in the order sdmdrv_init() brings them up */
int sdm_nblargs_init(void);
void sdm_nblargs_cleanup(void);
int sdm_linux_init(void);
void sdm_linux_cleanup(void);
int sdm_sdmwl_init(void);
int sdm_file_init(void);
void sdm_file_cleanup(void);
int nblupdate_linux_init(void);
void nblupdate_linux_cleanup(void);
int nblcfg_sdmwl_init(void);
void nblcfg_sdmwl_cleanup(void);
int bootprof_linux_init(void);
void bootprof_linux_cleanup(void);
int sdmregdrv_init(void);
void sdmregdrv_exit(void);
int sdmlog_proc_init(void);
void sdmlog_proc_exit(void);
#endif /* __KERNEL__ */

#endif /* SDMDRV_H */
