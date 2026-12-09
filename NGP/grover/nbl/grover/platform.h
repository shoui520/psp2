/*
 * platform.h - Grover's platform (platform.c), the calls it fills nbl_mach with, and its
 * console (console.c)
 */
#ifndef _NBL_PLATFORM_H_
#define _NBL_PLATFORM_H_

/* a device's physical address as NBL maps it, the kernel's IO_ADDRESS: bank 12 at 0xe0000000 */
#define	IO_ADDRESS(pa)	\
	(((pa) & 0xf0000000) == 0xc0000000 ? ((pa) & 0x0fffffff) + 0xe0000000 : (pa))

/* RAM's physical address of a NBL address (the kernel's PHYS_OFFSET) */
#define	PHYS_OFFSET	0x30000000
#define	VIRT_TO_PHYS(va)	(((va) & 0x0fffffff) | PHYS_OFFSET)

/* platform.c */
void	platform_init __P((void));		/* NBL's start, from the start code */
u_long	platform_io_address __P((u_long));	/* IO_ADDRESS */
void	platform_timer_init __P((void));	/* timer 0 counting at 11.4688 MHz */

/* console.c: the console on UART 0, at 115200 bps */
int	console_getchar_nowait __P((void));	/* a character, or -1 */
int	console_getchar __P((void));
void	console_putchar __P((int));		/* '\n' as "\r\n" */
void	uart_setup __P((void));

#endif /* !_NBL_PLATFORM_H_ */
