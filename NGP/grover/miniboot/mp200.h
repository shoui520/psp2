/*
 * mp200.h - the EMMA Mobile1 (MP200) registers the miniboot uses
 *
 * The names and addresses are those of Sony's Linux for the board
 * (include/asm-arm/arch-mp200/{hardware,smu,gpio,uart}.h and
 * drivers/mmc/host/mp200_mmc.h, in build/secure/linux/5_0_GROVER/kernel26), at their
 * physical addresses: the miniboot runs without the MMU. The memory controller (MEMC) has
 * no register names there; its registers are named here by what the miniboot writes.
 */
#ifndef MP200_H
#define MP200_H

/* banks */
#define MP200_BANK5_BASE	0x50000000	/* ASYNC1: peripherals */
#define MP200_BANK10_BASE	0xa0000000	/* SRAM */
#define MP200_BANK12_BASE	0xc0000000	/* APB1 */

#define MP200_SSRAM_BASE	MP200_BANK10_BASE
#define MP200_SSRAM_SIZE	0x00020000

#define MP200_UART0_BASE	(MP200_BANK5_BASE + 0x00000000)
#define MP200_MMC_BASE		(MP200_BANK5_BASE + 0x00090000)	/* SDIC: the eMMC */
#define MP200_WDT0_BASE		(MP200_BANK12_BASE + 0x00001000)
#define MP200_GPIO_BASE		(MP200_BANK12_BASE + 0x00050000)
#define MP200_MEMC_BASE		(MP200_BANK12_BASE + 0x000a0000)
#define MP200_SMU_BASE		(MP200_BANK12_BASE + 0x00110000)
#define MP200_CHG_BASE		(MP200_BANK12_BASE + 0x00140000)

/* SMU: clocks */
#define SMU_CLK_MODE_SEL	(MP200_SMU_BASE + 0x0080)
#define SMU_PLL1CTRL0		(MP200_SMU_BASE + 0x0084)
#define SMU_PLL1CTRL1		(MP200_SMU_BASE + 0x0088)
#define SMU_NORMALA_DIV		(MP200_SMU_BASE + 0x00f0)
#define SMU_AHBCLKCTRL1		(MP200_SMU_BASE + 0x01a4)
#define SMU_CLKCTRL		(MP200_SMU_BASE + 0x01b0)
#define SMU_MEMCCLK270_SEL	(MP200_SMU_BASE + 0x01fc)

/* CHG: boot mode, pins */
#define CHG_BOOT_MODE		(MP200_CHG_BASE + 0x0000)
#define CHG_L1_HOLD		(MP200_CHG_BASE + 0x0004)
#define CHG_PULL_G48		(MP200_CHG_BASE + 0x0318)
#define CHG_PULL_G56		(MP200_CHG_BASE + 0x031c)
#define CHG_PULL_G64		(MP200_CHG_BASE + 0x0320)
#define CHG_PULL_G72		(MP200_CHG_BASE + 0x0324)
#define CHG_PULL0		(MP200_CHG_BASE + 0x0380)
#define CHG_DRIVE0		(MP200_CHG_BASE + 0x0400)

/* GPIO */
#define GP_IH			(MP200_GPIO_BASE + 0x0050)	/* data input (63-32) */
#define GP_E1HH			(MP200_GPIO_BASE + 0x0080)	/* set output (95-64) */
#define GP_OLHH			(MP200_GPIO_BASE + 0x0088)	/* data output (79-64) */
#define GP_IHH			(MP200_GPIO_BASE + 0x0090)	/* data input (95-64) */

/* WDT0's set register: kept over a reset, the miniboot's boot flags */
#define WDT0_TM_SET		(MP200_WDT0_BASE + 0x0008)

/* UART0, a 16550 with its registers 4 bytes apart */
#define MP200_UART_TX		(0 << 2)
#define MP200_UART_IER		(1 << 2)
#define MP200_UART_FCR		(3 << 2)
#define MP200_UART_LCR		(4 << 2)
#define MP200_UART_MCR		(5 << 2)
#define MP200_UART_LSR		(6 << 2)
#define MP200_UART_DLL		(9 << 2)
#define MP200_UART_DLM		(10 << 2)

/* SDIC */
#define MP200_MMC_CMD		(MP200_MMC_BASE + 0x00)
#define MP200_MMC_ARG0		(MP200_MMC_BASE + 0x08)
#define MP200_MMC_ARG1		(MP200_MMC_BASE + 0x0c)
#define MP200_MMC_STOP		(MP200_MMC_BASE + 0x10)
#define MP200_MMC_SECCNT	(MP200_MMC_BASE + 0x14)
#define MP200_MMC_INFO1		(MP200_MMC_BASE + 0x38)
#define MP200_MMC_INFO2		(MP200_MMC_BASE + 0x3c)
#define MP200_MMC_CLK_CTRL	(MP200_MMC_BASE + 0x48)
#define MP200_MMC_SIZE		(MP200_MMC_BASE + 0x4c)
#define MP200_MMC_OPTION	(MP200_MMC_BASE + 0x50)
#define MP200_MMC_BUF0		(MP200_MMC_BASE + 0x60)

#define MMC_STOP_MULTI		(1 << 8)

/* INFO1's bits, and INFO2's 16 above them (INFO2 itself holds them >> 16) */
#define MMC_INFO_EOC		(1 << 0)	/* response end */
#define MMC_INFO_RWEND		(1 << 2)	/* access end */
#define MMC_INFO_DAT0		(1 << (7+16))	/* the card is not busy */
#define MMC_INFO_BRE		(1 << (8+16))	/* the buffer can be read */
#define MMC_INFO_ALLERR		0x807F0000

/* MEMC: the DDR controller */
#define MEMC_CONFIG		(MP200_MEMC_BASE + 0x0000)
#define MEMC_TIMING		(MP200_MEMC_BASE + 0x0008)
#define MEMC_AUTO_REFRESH	(MP200_MEMC_BASE + 0x1000)
#define MEMC_DDR_MODE		(MP200_MEMC_BASE + 0x2000)
#define MEMC_DDR_TIMING0	(MP200_MEMC_BASE + 0x2004)
#define MEMC_DDR_TIMING1	(MP200_MEMC_BASE + 0x2008)
#define MEMC_DDR_TIMING2	(MP200_MEMC_BASE + 0x200c)
#define MEMC_DDR_CTRL		(MP200_MEMC_BASE + 0x2010)
#define MEMC_DDR_MRS		(MP200_MEMC_BASE + 0x2014)
#define MEMC_DDR_EMRS		(MP200_MEMC_BASE + 0x2018)
#define MEMC_DDR_EMRS2		(MP200_MEMC_BASE + 0x201c)
#define MEMC_DLL_CTRL		(MP200_MEMC_BASE + 0x2020)
#define MEMC_DQS_DELAY		(MP200_MEMC_BASE + 0x2024)	/* a byte per lane */

/* a register in the SRAM bank the start code clears */
#define SSRAM_CTRL		(MP200_BANK10_BASE + 0x000f0000)

#ifndef __ASSEMBLY__
static inline unsigned int readl(unsigned long addr)
{
	return *(volatile unsigned int *)addr;
}

static inline void writel(unsigned int value, unsigned long addr)
{
	*(volatile unsigned int *)addr = value;
}
#endif /* __ASSEMBLY__ */

#endif /* MP200_H */
