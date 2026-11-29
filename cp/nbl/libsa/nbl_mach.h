/*
 * nbl_mach.h - the machine: its parameters and the calls the platform fills in
 * (nbl_mach), and the calls that make them, each of which stops NBL when its member is
 * NULL ("nbl_mach.<member> is NULL").
 *
 * The members are named as far as they are mapped; the rest follow with the machine's file.
 */
#ifndef _NBL_MACH_H_
#define _NBL_MACH_H_

struct nbl_mach {
	u_long	unmapped_head[4];
	u_long	ram_start;	/* "RAM: 0x%08x-0x%08x available": where images load */
	u_long	ram_end;
	u_long	sysmem_top;	/* where the system memory (sysmem.c) ends: NBL's start */
	char	name[32];	/* "Machine: %s" */
	u_long	kernel_addr;	/* where the kernel loads */
	u_long	initrd_addr;	/* where initrd.c loads the initrd */
	u_long	initrd_size;	/* the largest initrd ("too large initrd size") */
	void	*boottime_addr;	/* the boot time log (boot_time.c), reserved by platform.c */
	u_long	boottime_size;
};

/* a timer reading (get_timestamp), converted by timestamp_to_usec */
struct timestamp {
	u_long	count_lo;
	u_long	count_hi;
};

extern struct nbl_mach nbl_mach;

u_int	get_msec __P((void));
void	udelay __P((u_int));
void	get_timestamp __P((struct timestamp *));
int	timestamp_to_usec __P((struct timestamp *));
void	dcache_wbinv_all __P((void));	/* write back and invalidate the data cache */
void	dcache_wbinv_range __P((u_long, u_long));
void	icache_sync_range __P((u_long, u_long));	/* the instructions written there */
/* the platform's halt (nbl_mach), else a loop */
void	nbl_halt __P((void)) __attribute__((__noreturn__));

/* platform.c's */
int	platform_check_target __P((int));
int	is_valid_addr __P((u_long));
int	is_valid_range __P((u_long, u_long));

/* the board's ethernet address of interface `unit' (wrappers of if_lan9118.c's) */
int	read_macaddr __P((u_char *, int));
int	write_macaddr __P((u_char *, int));
int	verify_macaddr __P((u_char *, int));

#endif /* !_NBL_MACH_H_ */
