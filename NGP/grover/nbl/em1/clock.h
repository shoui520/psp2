/*
 * clock.h - the EMMA Mobile 1's clocks (clock.c): a module's rate, and its divider set for a
 * rate or a division
 */
#ifndef _NBL_EM1_CLOCK_H_
#define _NBL_EM1_CLOCK_H_

/* the clock modules */
#define	EM1_CLOCK_MSP	0	/* the Memory Stick interface's (em1_clock_set_msp_rate) */
#define	EM1_CLOCK_SP0	1	/* SP0's (em1_clock_set_sp0_rate) */
#define	EM1_CLOCK_TIM	2	/* the timers' (em1_clock_set_tim_rate) */
#define	EM1_CLOCK_CPU	3
#define	EM1_CLOCK_U70	4	/* the UARTs' (em1_clock_set_u70_div) */
#define	EM1_CLOCK_SDI	5	/* the SD interfaces' */

/* the flags of a divider set */
#define	EM1_CLOCK_EVEN	0x1	/* an even division (but 1) */

u_int	em1_clock_get_rate __P((u_int));	/* Hz, or 0 for a module it has no rate for */

/* the division of at least `div' set, with EM1_CLOCK_* flags: the rate, or 0 */
u_int	em1_clock_set_div __P((u_int, u_int, int));

/* the rate of at most `rate' (Hz) set, with EM1_CLOCK_* flags: the rate, or 0 */
u_int	em1_clock_set_rate __P((u_int, u_int, int));

#endif /* !_NBL_EM1_CLOCK_H_ */
