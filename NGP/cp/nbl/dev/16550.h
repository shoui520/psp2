/*
 * 16550.h - the EMMA Mobile's 16550 UARTs
 *
 * A port is its registers, 4 bytes apart (the divisor latches at 0x24 and 0x28, past the
 * scratch register, not under DLAB), and its divisor (the clock / (16 * baud rate)).
 */
#ifndef _NBL_16550_H_
#define _NBL_16550_H_

#define	UART16550_NPORTS	4

/* the registers, by their offsets */
#define	UART_RBR	0x00	/* receive buffer (read) */
#define	UART_THR	0x00	/* transmit holding (write) */
#define	UART_IER	0x04	/* interrupt enable */
#define	UART_FCR	0x0c	/* FIFO control */
#define	UART_LCR	0x10	/* line control */
#define	UART_MCR	0x14	/* modem control */
#define	UART_LSR	0x18	/* line status */
#define	UART_DLL	0x24	/* divisor latch, low byte */
#define	UART_DLM	0x28	/* divisor latch, high byte */

#define	UART_FCR_ENABLE	0x01	/* the FIFOs on */
#define	UART_FCR_CLEAR	0x07	/* on, both cleared */
#define	UART_LCR_8N1	0x03	/* 8 bits, no parity, 1 stop bit */
#define	UART_LCR_DLAB	0x80	/* the divisor latches' access */
#define	UART_LSR_DR	0x01	/* a character received */
#define	UART_LSR_TEMT	0x40	/* the transmitter empty */

struct uart16550_port {
	volatile u_int8_t	*regs;
	u_int16_t		divisor;
};

int	uart16550_getc_nowait __P((int));	/* a character, or -1 */
int	uart16550_getc __P((int));		/* waits for a character; -1 if no port */
int	uart16550_tstc __P((int));		/* a character waits: 1, else 0 (-1: no port) */
int	uart16550_init __P((int, struct uart16550_port *));	/* unit, or -1 */
void	uart16550_putc __P((int, int));
int	uart16550_setbaud __P((int, u_int16_t));	/* a new divisor: 0, or -1 */

#endif /* !_NBL_16550_H_ */
