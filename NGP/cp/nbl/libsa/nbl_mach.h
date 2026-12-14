/*
 * nbl_mach.h - the machine: its parameters and the calls the platform fills in
 * (nbl_mach), and the calls that make them, each of which stops NBL when its member is
 * NULL ("nbl_mach.<member> is NULL").
 *
 * The members are named as far as they are mapped; the rest follow with the machine's file.
 */
#ifndef _NBL_MACH_H_
#define _NBL_MACH_H_

/* a timer reading (get_timestamp), converted by timestamp_to_usec */
struct timestamp {
	u_long	count_lo;
	u_long	count_hi;
};

/* NBL's version, for the programs it runs (nbl_get_version) and Linux (nblver_nblargs.c) */
struct nbl_version {
	const char	*base;		/* the release it is built on: "5.0-GROVER_20100930" */
	const char	*rel;		/* "Build #4" */
	const char	*extra;		/* not set */
};

struct nbl_mach {
	u_long	cpu_mhz;	/* the CPU's clock */
	u_long	fs_word;	/* the programs' through the BIOS (bios.c), among its file
				   system calls; 0 */
	u_long	update_word;	/* the same, beside its update call; 0 */
	u_long	ram_size;	/* the board's RAM, bytes */
	u_long	ram_start;	/* "RAM: 0x%08x-0x%08x available": where images load */
	u_long	ram_end;
	u_long	sysmem_top;	/* where the system memory (sysmem.c) ends: NBL's start */
	char	name[32];	/* "Machine: %s" */
	u_long	kernel_addr;	/* where the kernel loads */
	u_long	initrd_addr;	/* where initrd.c loads the initrd */
	u_long	initrd_size;	/* the largest initrd ("too large initrd size") */
	void	*boottime_addr;	/* the boot time log (boot_time.c), reserved by platform.c */
	u_long	boottime_size;
	struct nbl_version version;	/* set by loader() */

	/* the platform's calls; a NULL one is done without, or stops NBL */
	void	(*hw_setup) __P((void));
	void	(*reset) __P((void));
	void	(*halt) __P((void));
	void	(*invoke_user) __P((void));
	void	(*invoke_linux) __P((u_long, char *));	/* the kernel's entry, its cmdline */
	int	(*nblcfg_get) __P((int));
	void	(*nblcfg_set) __P((int, int));
	int	(*target_info) __P((int));
	void	(*set_boot_timeout) __P((int));	/* the kernel's time to boot, seconds */
	void	(*putchar) __P((int));
	int	(*getchar) __P((void));
	int	(*getchar_nowait) __P((void));
	int	(*is_valid_addr) __P((u_long));
	int	(*is_valid_range) __P((u_long, u_long));
	u_long	(*virt_to_phys) __P((u_long));
	u_long	(*virt_to_bus) __P((u_long));
	void	(*cache_disable) __P((void));
	void	(*cache_enable) __P((void));
	void	(*dcache_inv_all) __P((void));
	void	(*dcache_wb_all) __P((void));
	void	(*icache_sync_all) __P((void));
	void	(*icache_sync_range) __P((u_long, u_long));
	void	(*dcache_wbinv_all) __P((void));
	void	(*dcache_wbinv_range) __P((u_long, u_long));
	void	(*udelay) __P((u_int));
	void	(*get_timestamp) __P((struct timestamp *));
	int	(*timestamp_to_usec) __P((struct timestamp *));
	int	(*get_msec) __P((void));
	u_int	(*get_sec) __P((void));
	void	(*normal_mode) __P((void));	/* the platform's hooks for the kernel booted */
	void	(*recovery_mode) __P((void));
	void	(*fatal) __P((void));		/* before nbl_fatal() stops */
	u_long	(*query) __P((void));		/* a word of the platform's, by nbl_query() */
};

extern struct nbl_mach nbl_mach;

/*
 * nbl_mach.c: the calls of nbl_mach. Those the platform may leave out are done without
 * (the cache calls fall back to the whole cache) or have a default; the others stop NBL.
 * The console's calls, cnputc, cngetc and cnischar, are libsa's (stand.h)
 */
void	nbl_hw_setup __P((void));
void	nbl_reset __P((void));
void	nbl_halt __P((void)) __attribute__((__noreturn__));	/* else a loop */
int	nblcfg_get __P((int));
void	nblcfg_set __P((int, int));
int	target_info __P((int));
void	nbl_set_boot_timeout __P((int));
void	cache_disable __P((void));
void	cache_enable __P((void));
void	dcache_inv_all __P((void));
void	dcache_wb_all __P((void));
void	icache_sync_all __P((void));
void	icache_sync_range __P((u_long, u_long));	/* the instructions written there */
void	dcache_wbinv_all __P((void));	/* write back and invalidate the data cache */
void	dcache_wbinv_range __P((u_long, u_long));
void	nbl_normal_mode __P((void));	/* the platform's hooks for the kernel it boots */
void	nbl_recovery_mode __P((void));
int	nbl_query __P((u_long *));
struct nbl_version *nbl_get_version __P((void));
void	nbl_fatal __P((const char *));	/* "# FATAL error: %s", after the platform's hook */
u_int	get_sec __P((void));
int	get_msec __P((void));
int	timestamp_to_usec __P((struct timestamp *));
void	get_timestamp __P((struct timestamp *));
u_long	virt_to_bus __P((u_long));
u_long	virt_to_phys __P((u_long));
int	is_valid_range __P((u_long, u_long));
int	is_valid_addr __P((u_long));
void	udelay __P((u_int));
void	nbl_invoke_linux __P((u_long, char *));
void	nbl_invoke_user __P((void));

/* sysmem.c: the system memory below sysmem_top, which the platform reserves from */
void	*sysmem_alloc __P((u_long, u_long));	/* size, alignment: NULL when full */
void	sysmem_init __P((u_long));		/* its size */

/* target.c's: the board's type (0 and 1 have the LAN9118) */
int	target_get_type __P((void));

/* target_update.c's: an update image's target minor is the target's */
int	target_check_update __P((int));

/* the board's ethernet address of interface `unit' (wrappers of if_lan9118.c's) */
int	read_macaddr __P((u_char *, int));
int	write_macaddr __P((u_char *, int));
int	verify_macaddr __P((u_char *, int));

#endif /* !_NBL_MACH_H_ */
