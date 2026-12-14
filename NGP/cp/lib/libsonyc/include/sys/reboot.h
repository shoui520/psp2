/*
 * libsonyc: <sys/reboot.h>, Linux's reboot() and its commands.
 */
#ifndef _SYS_REBOOT_H_
#define _SYS_REBOOT_H_

#include <sys/cdefs.h>

#define RB_AUTOBOOT	0x01234567	/* restart */
#define RB_HALT_SYSTEM	0xcdef0123	/* halt */
#define RB_ENABLE_CAD	0x89abcdef	/* Ctrl-Alt-Del restarts at once */
#define RB_DISABLE_CAD	0		/* Ctrl-Alt-Del signals init */
#define RB_POWER_OFF	0x4321fedc	/* halt and switch off */

__BEGIN_DECLS
int	reboot(int);
__END_DECLS

#endif /* _SYS_REBOOT_H_ */
