/*
 * 16550.c - the console's UART: an EMMA Mobile 16550, polled
 *
 * The platform hands each port to uart16550_init(), which sets its line up (8N1, the
 * FIFOs on and cleared) and keeps it by its unit.
 */
#include <sys/types.h>

#include "stand.h"
#include "16550.h"

static struct uart16550_port *uart16550[UART16550_NPORTS];

int
uart16550_getc_nowait(int unit)
{
	struct uart16550_port *port;

	if (unit < UART16550_NPORTS && (port = uart16550[unit]) != NULL &&
	    (port->regs[UART_LSR] & UART_LSR_DR) != 0)
		return (port->regs[UART_RBR]);
	return (-1);
}

int
uart16550_getc(int unit)
{
	int c;

	if (unit >= UART16550_NPORTS || uart16550[unit] == NULL)
		return (-1);
	do
		c = uart16550_getc_nowait(unit);
	while (c < 0);
	return (c);
}

int
uart16550_tstc(int unit)
{
	struct uart16550_port *port;

	if (unit >= UART16550_NPORTS || (port = uart16550[unit]) == NULL)
		return (-1);
	return (port->regs[UART_LSR] & UART_LSR_DR);
}

int
uart16550_init(int unit, struct uart16550_port *port)
{

	if (unit >= UART16550_NPORTS)
		return (-1);
	if (uart16550[unit] != NULL) {
#line 37
		NBL_ERR("Override uart16550[%d]\n", unit);
	}
	port->regs[UART_IER] = 0;
	port->regs[UART_MCR] = 0;
	port->regs[UART_LCR] = UART_LCR_DLAB;
	port->regs[UART_DLL] = port->divisor;
	port->regs[UART_DLM] = port->divisor >> 8;
	port->regs[UART_LCR] = UART_LCR_8N1;
	port->regs[UART_FCR] = UART_FCR_ENABLE;
	port->regs[UART_FCR] = UART_FCR_CLEAR;
	port->regs[UART_FCR] = UART_FCR_ENABLE;
	uart16550[unit] = port;
	return (unit);
}

void
uart16550_putc(int unit, int c)
{
	volatile u_int8_t *regs;

	if (unit >= UART16550_NPORTS || uart16550[unit] == NULL)
		return;
	regs = uart16550[unit]->regs;
	while ((regs[UART_LSR] & UART_LSR_TEMT) == 0)
		;
	regs[UART_THR] = (u_char)c;
}

int
uart16550_setbaud(int unit, u_int16_t divisor)
{
	struct uart16550_port *port;
	volatile u_int8_t *regs;
	int ret;

	if (unit >= UART16550_NPORTS || (port = uart16550[unit]) == NULL) {
		ret = -1;
	} else {
		regs = port->regs;
		port->divisor = divisor;
		while ((regs[UART_LSR] & UART_LSR_TEMT) == 0)
			;
		regs[UART_LCR] = UART_LCR_DLAB;
		port->regs[UART_DLL] = port->divisor;
		port->regs[UART_DLM] = port->divisor >> 8;
		port->regs[UART_LCR] = UART_LCR_8N1;
		port->regs[UART_FCR] = UART_FCR_ENABLE;
		port->regs[UART_FCR] = UART_FCR_CLEAR;
		port->regs[UART_FCR] = UART_FCR_ENABLE;
		ret = 0;
	}
	return (ret);
}
