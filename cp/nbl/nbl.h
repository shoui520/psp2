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

/* bootsel.c */
int	boot_select __P((int));
int	boot_recovery __P((void));
int	boot_normal __P((void));

/* initrd.c */
int	initrd_load __P((char *));

/* the banner: NBL's version, the machine and its RAM */
void	show_version __P((void));

/* main.c */
int	invoke_linux __P((char *, int));
int	nblcfg_get __P((int));
int	nblcfg_set __P((int, int));
void	nbl_reset __P((void));	/* the platform's reset (nbl_mach), if it has one */
int	target_info __P((int));

/* target_fdisk.c: the partitions fdisk -a makes */
struct dkpart;
int	get_default_partitions __P((int, struct dkpart *, int *));

#endif /* !_NBL_H_ */
