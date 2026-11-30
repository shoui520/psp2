/*
 * clock.h - the EMMA Mobile 1's clocks (clock.c): a module's rate, and its divisor or rate set
 */
#ifndef _NBL_EM1_CLOCK_H_
#define _NBL_EM1_CLOCK_H_

/* the clock modules */
#define	EM1_CLOCK_TIM	2	/* the timers' (em1_clock_set_tim_rate) */
#define	EM1_CLOCK_CPU	3
#define	EM1_CLOCK_U70	4	/* the UARTs' (em1_clock_set_u70_div) */
#define	EM1_CLOCK_SDI	5	/* the SD interfaces' */

u_int	em1_clock_get_rate __P((int));	/* Hz, or 0 for a module it has no rate for */

/* the divisor nearest `div' set, an even one if `even' and it is not 1: the rate, or 0 */
u_int	em1_clock_set_div __P((int, u_int, int));

/* the rate nearest `rate' (Hz) set, an even divisor's if `even': the rate, or 0 */
u_int	em1_clock_set_rate __P((int, u_int, int));

#endif /* !_NBL_EM1_CLOCK_H_ */
