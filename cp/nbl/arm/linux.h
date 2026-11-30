/*
 * linux.h - Linux's boot on ARM: the tagged list of boot parameters (Linux's <asm/setup.h>),
 * and the kernel's entry with the MMU off
 */
#ifndef _NBL_LINUX_H_
#define _NBL_LINUX_H_

#include <asm/setup.h>

/* what arm_invoke_linux() enters the kernel with; physical addresses */
struct linux_boot {
	void	(*entry) __P((int, u_long, u_long));	/* the kernel's: 0, machine, atags */
	u_long	atags;		/* the tag list */
	u_long	machine;	/* the machine type */
	u_int	control_set;	/* the CP15 control register's bits to set, */
	u_int	control_clear;	/* and to clear, with the MMU's */
};

struct tag	*arm_set_atag_core __P((struct tag *));
struct tag	*arm_set_atag_none __P((struct tag *));
struct tag	*arm_set_atag_mem __P((struct tag *, u_long, u_long));
struct tag	*arm_set_atag_initrd2 __P((struct tag *, u_long, u_long));
struct tag	*arm_set_atag_revision __P((struct tag *, u_long));
struct tag	*arm_set_atag_cmdline __P((struct tag *, const char *));
void	arm_invoke_linux __P((struct linux_boot *));

#endif /* _NBL_LINUX_H_ */
