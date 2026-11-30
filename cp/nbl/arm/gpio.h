/*
 * gpio.h - the EMMA Mobile GPIO block, as far as NBL reads and writes it: the registers and
 * pins by their names in the kernel's <asm/arch/gpio.h> (Sony's arch-mp200, which NBL
 * cannot include: it is the kernel's). Grover's pins are its <asm/arch/grover/board.h>
 */
#ifndef _NBL_GPIO_H_
#define _NBL_GPIO_H_

#define	GIO_BASE	0xe0050000	/* MP200_GPIO_BASE (0xc0050000), as NBL maps it */
#define	GIO_REG(off)	(*(volatile u_int32_t *)(GIO_BASE + (off)))

#define	GP_IL		0x0010	/* data input (0-31) */
#define	GP_IH		0x0050	/* data input (32-63) */
#define	GP_OLHH		0x0088	/* data output (64-79) */
#define	GP_IHH		0x0090	/* data input (64-95) */

#define	GPIO_P2		2
#define	GPIO_P52	52
#define	GPIO_P53	53
#define	GPIO_P55	55
#define	GPIO_P56	56
#define	GPIO_P73	73
#define	GPIO_P74	74
#define	GPIO_P78	78

/* a pin's bit in its data input register, and its level there (0 or 1) */
#define	GP_IN_BIT(pin)		(1 << ((pin) % 32))
#define	GP_IN(reg, pin)		((GIO_REG(reg) & GP_IN_BIT(pin)) >> ((pin) % 32))

/* a data output register's word that drives a pin high: its enable (the high half) and level */
#define	GP_OUT_HIGH(pin)	((1 << ((pin) % 16)) << 16 | 1 << ((pin) % 16))

#endif /* !_NBL_GPIO_H_ */
