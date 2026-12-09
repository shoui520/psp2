/*
 * clock.c - the EMMA Mobile 1's clocks: the CPU's and the SD interfaces' rates, and the
 * dividers from PLL3 of the MSP's, SP0's, the timers' and the UARTs' clocks, set for a rate
 * or a division
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "grover/platform.h"
#include "clock.h"

/* the system management unit's registers (the kernel's arch-mp200 names) */
#define	MP200_SMU_BASE		0xc0110000
#define	SMU_REG(off)		(*(volatile u_int32_t *)(IO_ADDRESS(MP200_SMU_BASE) + (off)))
#define	SMU_PLL3CTRL0		0x0094
#define	SMU_DIVMSPSCLK		0x0114
#define	SMU_DIVSP0SCLK		0x0118
#define	SMU_DIVTIMTIN		0x014c
#define	SMU_DIVU70SCLK		0x0158

/* PLL3: its multiplier (PLL3CTRL0's low 7 bits, plus 1) times 4.096 MHz */
#define	PLL3_STEP		4096000
#define	PLL3_RATE()		(((SMU_REG(SMU_PLL3CTRL0) & 0x7f) + 1) * PLL3_STEP)

/* a divider: a prescaler of 1 << 0..4, then a division of 1..16 */
#define	PRESCALE_MAX		4
#define	DIVISION_MAX		16
#define	DIV_VALUE(pre, div)	(((pre) & 7) | ((div) & 0xf) << 4)

#define	CPU_RATE		499712000
#define	SDI_RATE		83285333

/*
 * A division of at least `div', as the least prescaler from `pre_min' with a division of at
 * most 16: the division made, its prescaler and division (less 1) into `pre' and `division';
 * 0 for none
 */
static u_int
em1_clock_calc_div(div, pre_min, flags, pre, division)
	u_int div;
	int pre_min, flags;
	u_int *pre, *division;
{
	u_int scale, n;
	int i;

	for (i = pre_min; i <= PRESCALE_MAX; i++) {
		scale = 1 << i;
		n = howmany(div, scale);
		if (n > DIVISION_MAX)
			continue;
		if (flags & EM1_CLOCK_EVEN) {
			if (n != 1 && (n & 1))
				n++;
		}
		*pre = i;
		*division = n - 1;
		return (scale * n);
	}
	return (0);
}

/* PLL3 divided to at most `rate': the rate made, or 0 */
static u_int
em1_clock_calc_rate(rate, pre_min, flags, pre, division)
	u_int rate;
	int pre_min, flags;
	u_int *pre, *division;
{
	u_int pll, div;

	if (rate == 0)
		return (0);
	pll = PLL3_RATE();
	if ((div = em1_clock_calc_div(howmany(pll, rate), pre_min, flags, pre, division)) == 0)
		return (0);
	return (pll / div);
}

static u_int
em1_clock_set_msp_rate(rate, flags)
	u_int rate;
	int flags;
{
	u_int pre, division, made;

	if ((made = em1_clock_calc_rate(rate, 1, flags, &pre, &division)) == 0) {
#line 167
		NBL_ERR("invalid rate %u\n", rate);
		return (0);
	}
	SMU_REG(SMU_DIVMSPSCLK) = DIV_VALUE(pre, division);
	return (made);
}

static u_int
em1_clock_set_sp0_rate(rate, flags)
	u_int rate;
	int flags;
{
	u_int pre, division, made;

	if ((made = em1_clock_calc_rate(rate, 0, flags, &pre, &division)) == 0) {
#line 191
		NBL_ERR("invalid rate %u\n", rate);
		return (0);
	}
	SMU_REG(SMU_DIVSP0SCLK) = DIV_VALUE(pre, division);
	return (made);
}

static u_int
em1_clock_set_tim_rate(rate, flags)
	u_int rate;
	int flags;
{
	u_int pre, division, made;

	if ((made = em1_clock_calc_rate(rate, 1, flags, &pre, &division)) == 0) {
#line 216
		NBL_ERR("invalid rate %u\n", rate);
		return (0);
	}
	SMU_REG(SMU_DIVTIMTIN) = DIV_VALUE(pre, division);
	return (made);
}

static u_int
em1_clock_set_u70_div(div, flags)
	u_int div;
	int flags;
{
	u_int pre, division, made, rate;

	rate = 0;
	if (div != 0 && (made = em1_clock_calc_div(div, 0, flags, &pre, &division)) != 0)
		rate = PLL3_RATE() / made;
	if (rate == 0) {
#line 240
		NBL_ERR("invalid divisor %u\n", rate);
		return (0);
	}
	SMU_REG(SMU_DIVU70SCLK) = DIV_VALUE(pre, division);
	return (rate);
}

u_int
em1_clock_get_rate(module)
	u_int module;
{

	switch (module) {
	case EM1_CLOCK_CPU:
		return (CPU_RATE);
	case EM1_CLOCK_SDI:
		return (SDI_RATE);
	default:
#line 268
		NBL_ERR("unknown clock module %d\n", module);
		return (0);
	}
}

u_int
em1_clock_set_rate(module, rate, flags)
	u_int module;
	u_int rate;
	int flags;
{

	switch (module) {
	case EM1_CLOCK_MSP:
		return (em1_clock_set_msp_rate(rate, flags));
	case EM1_CLOCK_SP0:
		return (em1_clock_set_sp0_rate(rate, flags));
	case EM1_CLOCK_TIM:
		return (em1_clock_set_tim_rate(rate, flags));
	default:
#line 292
		NBL_ERR("unknown clock module %d\n", module);
		return (0);
	}
}

u_int
em1_clock_set_div(module, div, flags)
	u_int module;
	u_int div;
	int flags;
{

	switch (module) {
	case EM1_CLOCK_U70:
		return (em1_clock_set_u70_div(div, flags));
	default:
#line 310
		NBL_ERR("unknown clock module %d\n", module);
		return (0);
	}
}
