/*
 * board.c - the grover board: its boot switch, its id and its DDR settings
 */
#include "mp200.h"
#include "miniboot.h"

#define GPIO_BOOT_SWITCH	(1 << 10)	/* GPIO 74 */

/* the boot switch's pin as an input with its pull-up; 1: boot stage 2 */
int board_boot_switch(void)
{
	writel((readl(CHG_PULL_G72) & ~0xf00) | 0x400, CHG_PULL_G72);
	if (readl(GP_IHH) & GPIO_BOOT_SWITCH)
		return 1;
	return 0;
}

/*
 * board_id - the board's strapping pins, the parameter block's seed
 *
 * The revision pins (GPIO 52-55) first; a board without a revision has id 0. Otherwise
 * eight more pins make the id.
 */
unsigned int board_id(void)
{
	unsigned int rev, low, high;

	writel(readl(CHG_PULL_G48) | 0x40440000, CHG_PULL_G48);
	writel(readl(CHG_PULL_G56) | 0x00000004, CHG_PULL_G56);
	low = readl(GP_IH);
	rev = ((low >> 21) & 0xc) | ((low << 10) >> 30);
	if (rev == 0)
		return 0;

	writel(readl(CHG_PULL_G56) | 0x44404000, CHG_PULL_G56);
	writel(readl(CHG_PULL_G64) | 0x00044044, CHG_PULL_G64);
	low = readl(GP_IH);
	high = readl(GP_IHH);
	return ((high & 3) << 1) | (low >> 31) | (high & 0x18) | ((low >> 23) & 0xc0) |
	       ((low >> 22) & 0x20);
}

const struct memc_param *(*const board_memc_param)(void) = memc_param;
