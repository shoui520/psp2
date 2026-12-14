/*
 * nbl.h - NBL's boot and target code (boot_time.c, log.c, main.c, bootsel.c, initrd.c,
 * target_fdisk.c), for the shell's commands
 */
#ifndef _NBL_H_
#define _NBL_H_

#include "nbl_mach.h"

/* the items of the boot configuration (nblcfg_get, nblcfg_set) */
#define	NBLCFG_BOOT	1	/* booting or bootdone */
#define	NBLCFG_KERNEL	2	/* the recovery or the normal kernel */
#define	NBLCFG_RETRY	3	/* the boot retries left */

/* NBLCFG_BOOT's values */
#define	NBLCFG_BOOTING	1
#define	NBLCFG_BOOTDONE	2

/* NBLCFG_KERNEL's values */
#define	NBLCFG_RECOVERY	1
#define	NBLCFG_NORMAL	2

/* boot_time.c: the boot time log the kernel keeps on (Sony's snsc_boot_time) */
void	boot_time_init __P((void));
void	boot_time_add __P((char *));

/* bootprof_auth.c: a boot profile's signature */
int	bootprof_auth __P((const char *));

/*
 * the check of a signature (sign, signlen bytes) over data and the file path, with
 * exec_enabled()
 */
int	verify_signature __P((const void *, int, const u_char *, int, const char *));

/* bootsel.c: the kernel to boot, by the boot configuration or the target */
#define	BOOTMODE_NONE		(-1)	/* not decided yet */
#define	BOOTMODE_RECOVERY	0
#define	BOOTMODE_NORMAL		1

int	get_bootmode __P((void));
int	boot_select __P((int));
int	boot_recovery __P((void));
int	boot_normal __P((void));
void	bootsel __P((int));

/* fsimage.c: the file system images a profile loads, for the kernel's command line */
int	fsimage_load __P((char *));
int	fsimage_get_image_num __P((void));
int	fsimage_get_image_param __P((int, char *, u_int));

/* initrd.c */
int	initrd_load __P((char *));

/* the banner: NBL's version, the machine and its RAM (main.c) */
void	show_version __P((void));

/* nblver_nblargs.c: NBL's version for Linux, in NBLArgs */
int	nblver_nblargs_add __P((void));

/* sdm_nblargs.c: the SDM table and disks for Linux, in NBLArgs ("sdminfo") */
int	sdm_nblargs_add __P((void));

/* sdm_file.c: the eMMC's partition as the SDM disk "file0" */
struct sdm_disk_info;
int	sdm_file_create_disk_info __P((struct sdm_disk_info *, int));
int	sdm_file_cleanup_disk_info __P((int));

/* sdm_flash.c: the SDM disk and its target's images */
int	sdm_register_flash __P((void));
int	sdm_unregister_flash __P((void));

/* what target_info() tells */
#define	TARGET_BOOT		1	/* how the target boots (bootsel) */
#define	TARGET_CONSOLE		2	/* 1: the console may be on (console_requested) */
#define	TARGET_DIAG_MODE	4	/* 1: in diag mode */
#define	TARGET_SD_PROGRAM	6	/* 1: run the SD card's program first (loader) */

/* TARGET_BOOT's values */
#define	TARGET_BOOT_USER	1	/* the user program */
#define	TARGET_BOOT_RECOVERY	2	/* the recovery kernel */
#define	TARGET_BOOT_NORMAL	3	/* the normal kernel */
#define	TARGET_BOOT_SELECT	4	/* boot_select(), with force */

/* nbl_sdmwl.c: SDM's images as sdmwl's device */
int	nbl_sdmwl_init __P((void));

/* log.c */
int	nbl_sdmlog_open __P((void));
int	nbl_sdmlog_add_async __P((const char *, ...));
int	nbl_sdmlog_add_intr __P((const char *, ...));	/* printed, and in the SDM log */
int	nbl_sdmlog_sync __P((void));

/* nbl_exec.c: the SD card's program; 1 when it ran */
int	exec_sd_program __P((void));

/* main.c */
void	loader __P((void));	/* NBL after the platform's start; does not return */
int	nbl_get_bootmode __P((void));
int	console_requested __P((void));	/* the environment's console=on */
void	console_enable __P((void));	/* the console on, and the banner */
int	nbl_shutdown __P((void));	/* before Linux: the environment, log, network, flash */
int	invoke_linux __P((char *, int));

/* target.c: where the file system images may load (physical addresses) */
u_long	target_fsimage_start __P((void));
u_long	target_fsimage_end __P((void));

/* the RAM, at RAM_PHYS_BASE; NBL sees it at RAM_VIRT_BASE, as the kernel does */
#define	RAM_PHYS_BASE		0x30000000
#define	RAM_VIRT_BASE		0xc0000000
#define	PHYS_TO_VIRT(pa)	((pa) - RAM_PHYS_BASE + RAM_VIRT_BASE)

/* target_fdisk.c: the partitions fdisk -a makes */
struct dkpart;
int	get_default_partitions __P((int, struct dkpart *, int *));

#endif /* !_NBL_H_ */
