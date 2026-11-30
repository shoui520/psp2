/*
 * mp200reg.h - the EMMA Mobile 1's (MP200's) registers the start code sets up, by their
 * names in the kernel's <asm/arch/hardware.h>, <asm/arch/smu.h> and <asm/arch/gpio.h>
 * (Sony's arch-mp200), at their physical addresses: the start code runs before the MMU is on.
 * What the kernel does not name has the name of the Walkman U-Boot's board/mp200/em1/reg.h
 * (ASMU_*, AINT_*, AXI_*).
 */
#ifndef _NBL_EM1_MP200REG_H_
#define _NBL_EM1_MP200REG_H_

#define	MP200_AB0_BASE		0x2fff0000	/* the asynchronous bus' controller */
#define	MP200_UART0_BASE	0x50000000
#define	MP200_GPIO_BASE		0xc0050000
#define	MP200_SMU_BASE		0xc0110000	/* clocks, resets and power */
#define	MP200_CHG_BASE		0xc0140000	/* pin functions, pulls and drive */
#define	AXI_BASE		0xc00f0000
#define	AINT_BASE		0xcc01e000	/* the secure side's interrupts */

#define	MP200_REG(addr)		(*(volatile u_int32_t *)(addr))
#define	AB0_REG(off)		MP200_REG(MP200_AB0_BASE + (off))
#define	GIO_REG(off)		MP200_REG(MP200_GPIO_BASE + (off))
#define	SMU_REG(off)		MP200_REG(MP200_SMU_BASE + (off))
#define	CHG_REG(off)		MP200_REG(MP200_CHG_BASE + (off))
#define	AXI_REG(off)		MP200_REG(AXI_BASE + (off))
#define	AINT_REG(off)		MP200_REG(AINT_BASE + (off))

/* AB0 */
#define	AB0_FLASHCOMSET		0x0000
#define	AB0_CS0BASEADD		0x0100
#define	AB0_CS0BITCOMP		0x0104
#define	AB0_CS0WAITCTRL		0x0200
#define	AB0_CS0WAITCTRL_W	0x0204
#define	AB0_CS0READCTRL		0x0208
#define	AB0_CS0CONTROL		0x0210

/* GPIO: the pins 0-31 (L), 32-63 (H), 64-95 (HH) and 96-127 (HHH) */
#define	GP_E1L			0x0000
#define	GP_E0L			0x0004
#define	GP_OLL			0x0008
#define	GP_OHL			0x000c
#define	GP_IIAL			0x0014
#define	GP_IENL			0x0018
#define	GP_IDSL			0x001c
#define	GP_IIRL			0x0028
#define	GP_GSWL			0x003c
#define	GP_E1H			0x0040
#define	GP_E0H			0x0044
#define	GP_OLH			0x0048
#define	GP_OHH			0x004c
#define	GP_IH			0x0050
#define	GP_IIAH			0x0054
#define	GP_IENH			0x0058
#define	GP_IDSH			0x005c
#define	GP_IIRH			0x0068
#define	GP_GSWH			0x007c
#define	GP_E1HH			0x0080
#define	GP_E0HH			0x0084
#define	GP_OLHH			0x0088
#define	GP_OHHH			0x008c
#define	GP_IIAHH		0x0094
#define	GP_IENHH		0x0098
#define	GP_IDSHH		0x009c
#define	GP_IIRHH		0x00a8
#define	GP_GSWHH		0x00bc
#define	GP_IDT0L		0x0100
#define	GP_IDT1L		0x0104
#define	GP_IDT2L		0x0108
#define	GP_IDT3L		0x010c
#define	GP_IDT0H		0x0140
#define	GP_IDT1H		0x0144
#define	GP_IDT2H		0x0148
#define	GP_IDT3H		0x014c
#define	GP_IDT0HH		0x0180
#define	GP_IDT1HH		0x0184
#define	GP_IDT2HH		0x0188
#define	GP_IDT3HH		0x018c
#define	GP_E1HHH		0x0200
#define	GP_E0HHH		0x0204
#define	GP_OLHHH		0x0208
#define	GP_OHHHH		0x020c
#define	GP_IIAHHH		0x0214
#define	GP_IENHHH		0x0218
#define	GP_IDSHHH		0x021c
#define	GP_IIRHHH		0x0228
#define	GP_GSWHHH		0x023c
#define	GP_IDT0HHH		0x0300
#define	GP_IDT1HHH		0x0304
#define	GP_IDT2HHH		0x0308
#define	GP_IDT3HHH		0x030c

/* SMU */
#define	SMU_RESETREQ0		0x0004
#define	SMU_RESETREQ0ENA	0x0008
#define	SMU_RESETREQ1		0x000c
#define	SMU_RESETREQ1ENA	0x0010
#define	SMU_RESETREQ2		0x0018
#define	SMU_RESETREQ2ENA	0x001c
#define	SMU_AUTO_MODE_EN	0x007c
#define	SMU_PLL2CTRL0		0x008c
#define	SMU_PLL2CTRL1		0x0090
#define	SMU_PLL3CTRL0		0x0094
#define	SMU_PLL3CTRL1		0x0098
#define	SMU_PLLLOCKTIME		0x009c
#define	SMU_PLLVDDWAIT		0x00b4
#define	SMU_NORMALB_DIV		0x00f4
#define	SMU_NORMALC_DIV		0x00f8
#define	SMU_NORMALD_DIV		0x00fc
#define	SMU_ECONOMY_DIV		0x0100
#define	SMU_STANDBY_DIV		0x0104
#define	SMU_POWERON_DIV		0x0108
#define	SMU_DIVLCDLCLK		0x0130
#define	SMU_AHBCLKCTRL0		0x01a0
#define	SMU_AHBCLKCTRL1		0x01a4
#define	SMU_APBCLKCTRL0		0x01a8
#define	SMU_APBCLKCTRL1		0x01ac
#define	SMU_CLKCTRL		0x01b0
#define	SMU_GCLKCTRL0		0x01b4
#define	SMU_GCLKCTRL0ENA	0x01b8
#define	SMU_GCLKCTRL1		0x01bc
#define	SMU_GCLKCTRL1ENA	0x01c0
#define	SMU_GCLKCTRL2		0x01c4
#define	SMU_GCLKCTRL2ENA	0x01c8
#define	SMU_GCLKCTRL3		0x01cc
#define	SMU_GCLKCTRL3ENA	0x01d0
#define	SMU_AUTO_FRQ_CHANGE	0x01dc
#define	SMU_AUTO_FRQ_MASK0	0x01e0
#define	SMU_AUTO_FRQ_MASK1	0x01e4
#define	SMU_DFS_HALFMODE	0x01e8
#define	SMU_QR_CLKDIV		0x0224
#define	SMU_POWERSW_STATUS	0x023c
#define	SMU_POWERSW_ENA		0x0240
#define	SMU_ADSP_BUB		0x0254
#define	SMU_POWERSW_ACTRL_EN	0x025c
#define	SMU_ADSPSW_ACTRL	0x0264
#define	SMU_AB1_U70WAITCTRL	0x03c0
#define	SMU_AB1_U71WAITCTRL	0x03c4
#define	SMU_AB1_U72WAITCTRL	0x03c8
#define	SMU_AB1_IICWAITCTRL	0x03d0
#define	SMU_AB1_U70READCTRL	0x03d4
#define	SMU_AB1_U71READCTRL	0x03d8
#define	SMU_AB1_U72READCTRL	0x03dc
#define	SMU_AB1_IICREADCTRL	0x03e4
#define	SMU_AB1_SDIBWAITCTRL	0x03e8
#define	SMU_AB1_SDIBREADCTRL	0x03ec
#define	SMU_AB1_SDICWAITCTRL	0x03f0
#define	SMU_AB1_SDICREADCTRL	0x03f4
#define	SMU_LOG3SW_ACTRLEN	0x0510
#define	SMU_LOG3SW_ACTRL	0x0514
#define	SMU_RESETREQ3		0x083c
#define	SMU_RESETREQ3ENA	0x0840
#define	SMU_APBCLKCTRL2		0x0848
#define	SMU_GCLKCTRL4		0x084c
#define	SMU_GCLKCTRL4ENA	0x0850
#define	SMU_AUTO_FRQ_MASK3	0x0860
#define	SMU_CLKCTRL1		0x088c
#define	SMU_AB1_SDIAWAITCTRL	0x0890
#define	SMU_AB1_SDIAREADCTRL	0x0894
#define	ASMU_PWRCNT		0x00c0
#define	ASMU_SEL_BIGWEST	0x08b8		/* the USB core */

/* CHG */
#define	CHG_CTRL_AB0_BOOT	0x0108
#define	CHG_PINSEL_G00		0x0200
#define	CHG_PINSEL_G16		0x0204
#define	CHG_PINSEL_G32		0x0208
#define	CHG_PINSEL_G48		0x020c
#define	CHG_PINSEL_G64		0x0210
#define	CHG_PINSEL_G80		0x0214
#define	CHG_PINSEL_G96		0x0218
#define	CHG_PINSEL_G112		0x021c
#define	CHG_PINSEL_SP0		0x0280
#define	CHG_PINSEL_DTV		0x0284
#define	CHG_PINSEL_SD0		0x0288
#define	CHG_PINSEL_SD1		0x028c
#define	CHG_PINSEL_IIC2		0x0290
#define	CHG_PINSEL_REFCLK0	0x0294
#define	CHG_PULL_G00		0x0300
#define	CHG_PULL_G08		0x0304
#define	CHG_PULL_G16		0x0308
#define	CHG_PULL_G24		0x030c
#define	CHG_PULL_G32		0x0310
#define	CHG_PULL_G40		0x0314
#define	CHG_PULL_G48		0x0318
#define	CHG_PULL_G56		0x031c
#define	CHG_PULL_G64		0x0320
#define	CHG_PULL_G72		0x0324
#define	CHG_PULL_G80		0x0328
#define	CHG_PULL_G88		0x032c
#define	CHG_PULL_G96		0x0330
#define	CHG_PULL_G104		0x0334
#define	CHG_PULL_G112		0x0338
#define	CHG_PULL0		0x0380
#define	CHG_PULL1		0x0384
#define	CHG_PULL2		0x0388
#define	CHG_PULL3		0x038c
#define	CHG_DRIVE0		0x0400
#define	CHG_DRIVE1		0x0404
#define	CHG_DRIVE2		0x0408

/* AINT: the secure interrupt mask */
#define	AINT_IT0_IENS0		0x0200
#define	AINT_IT0_IENS1		0x0204
#define	AINT_IT0_IENS2		0x0208

/* AXI */
#define	AXI_LAZY_LOCK		0x0108

/* UART0, a 16550 with its registers 4 bytes apart */
#define	UART_THR		0x00
#define	UART_LSR		0x18
#define	UART_LSR_TEMT		0x40		/* the transmitter is empty */

#endif /* !_NBL_EM1_MP200REG_H_ */
