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
};

extern struct nbl_mach nbl_mach;

u_int	get_msec __P((void));
void	udelay __P((u_int));

/* platform.c's */
int	platform_check_target __P((int));
int	is_valid_addr __P((u_long));
int	is_valid_range __P((u_long, u_long));

/* the board's ethernet address of interface `unit' (wrappers of if_lan9118.c's) */
int	read_macaddr __P((u_char *, int));
int	write_macaddr __P((u_char *, int));
int	verify_macaddr __P((u_char *, int));

#endif /* !_NBL_MACH_H_ */
