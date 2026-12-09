/*
 * target.h - the target's part of the platform (target.c): Grover's board, its switches and
 * pins, and the hooks the platform calls at each of its steps. The board's type
 * (target_get_type) is in nbl_mach.h, where the images may load (target_fsimage_*) in nbl.h
 */
#ifndef _NBL_TARGET_H_
#define _NBL_TARGET_H_

int	target_get_verify_key __P((const u_char **, int *));	/* scrambled */
int	target_get_boot __P((void));		/* TARGET_BOOT_* */
int	target_get_info __P((int));		/* nbl_mach.target_info: TARGET_* */
void	target_read_dipsw __P((void));		/* DIPSW1 on: diag mode */
char	*target_default_passwd __P((void));

/* sdi.c's: the card slot's power, voltage and bus lock, none on Grover */
int	target_sdi_set_power __P((void));
int	target_sdi_set_vdd __P((void));
int	target_sdi_lock __P((void));

u_long	target_get_ram_size __P((void));
int	target_get_revision __P((void));	/* Linux's ATAG_REVISION */

/* the platform's steps: none to do on Grover but these */
void	target_init_early __P((void));		/* not called */
void	target_init __P((void));
void	target_init_late __P((void));
void	target_hw_setup __P((void));
void	target_user_prepare __P((void));
void	target_user_start __P((void));
void	target_user_end __P((void));
void	target_fatal __P((void));
void	target_invoke_linux __P((void));
void	target_hw_setup_early __P((void));
/* the file systems checked, the LAN controller out of reset */
void	target_hw_setup_late __P((void));

u_long	target_get_linux_mem_size __P((void));	/* Linux's ATAG_MEM */

#endif /* !_NBL_TARGET_H_ */
