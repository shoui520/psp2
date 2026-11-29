/*
 * nbl.h - NBL's boot and target code (boot_time.c, main.c, bootsel.c, initrd.c,
 * target_fdisk.c), for the shell's commands
 */
#ifndef _NBL_H_
#define _NBL_H_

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

/* the banner: NBL's version, the machine and its RAM */
void	show_version __P((void));

/* target_info(TARGET_BOOT): how the target boots (bootsel) */
#define	TARGET_BOOT		1
#define	TARGET_BOOT_USER	1	/* the user program */
#define	TARGET_BOOT_RECOVERY	2	/* the recovery kernel */
#define	TARGET_BOOT_NORMAL	3	/* the normal kernel */
#define	TARGET_BOOT_SELECT	4	/* boot_select(), with force */

/* main.c */
int	invoke_linux __P((char *, int));
void	nbl_fatal __P((const char *));	/* "# FATAL error: %s", after the platform's hook */
void	nbl_normal_mode __P((void));	/* the platform's hooks for the kernel it boots */
void	nbl_recovery_mode __P((void));
int	console_requested __P((void));	/* the environment's console=on */
void	console_enable __P((void));	/* the console on, and the banner */
int	nblcfg_get __P((int));
int	nblcfg_set __P((int, int));
void	nbl_reset __P((void));	/* the platform's reset (nbl_mach), if it has one */
int	target_info __P((int));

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
