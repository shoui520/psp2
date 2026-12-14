/*
 * console.c - the console: the EMMA Mobile's UART 0 (dev/16550.c), its clock's divisor set
 * for 115200 bps
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dev/16550.h"
#include "em1/clock.h"
#include "platform.h"

#define	MP200_UART0_BASE	0x50000000	/* the kernel's name (arch-mp200/hardware.h) */

#define	CONSOLE_UNIT	0		/* uart16550's */
#define	CONSOLE_SPEED	115200
#define	UART_DIV	1		/* the UARTs' clock divisor */

static struct uart16550_port port;
static int unit;

int
console_getchar_nowait()
{

	return (uart16550_getc_nowait(unit));
}

int
console_getchar()
{

	return (uart16550_getc(unit));
}

void
console_putchar(c)
	int c;
{

	if (c == '\n')
		uart16550_putc(unit, '\r');
	uart16550_putc(unit, c);
}

/* the console's port, its FIFOs cleared and on */
void
uart_setup()
{
	u_int rate;

	if ((rate = em1_clock_set_div(EM1_CLOCK_U70, UART_DIV, EM1_CLOCK_EVEN)) == 0) {
#line 78
		NBL_ERR("Failed to set UART divisor(%d)\n", UART_DIV);
		return;
	}
	port.divisor = (rate + CONSOLE_SPEED * 8) / (CONSOLE_SPEED * 16);
	port.regs = (volatile u_int8_t *)MP200_UART0_BASE;
	unit = uart16550_init(CONSOLE_UNIT, &port);
	*(volatile u_int8_t *)(MP200_UART0_BASE + UART_FCR) = UART_FCR_CLEAR;
	*(volatile u_int8_t *)(MP200_UART0_BASE + UART_FCR) = UART_FCR_ENABLE;
}
