/*
 * uart.c - UART0, for the miniboot's error messages
 */
#include "mp200.h"
#include "miniboot.h"

#define UART_LSR_TEMT		0x40		/* the transmitter is empty */
#define UART_LCR_DLAB		0x80
#define UART_LCR_8N1		0x03
#define UART_FCR_ENABLE		0x01
#define UART_FCR_CLEAR		0x07		/* enable, clear both FIFOs */
#define UART_DIVISOR		124		/* 115200 baud */

static inline unsigned char readb(unsigned long addr)
{
	return *(volatile unsigned char *)addr;
}

static inline void writeb(unsigned char value, unsigned long addr)
{
	*(volatile unsigned char *)addr = value;
}

void uart_putc_raw(int c)
{
	while ((readb(MP200_UART0_BASE + MP200_UART_LSR) & UART_LSR_TEMT) == 0)
		;
	writeb(c, MP200_UART0_BASE + MP200_UART_TX);
}

void uart_putc(int c)
{
	if (c == '\n')
		uart_putc_raw('\r');
	uart_putc_raw(c);
}

int uart_init(void)
{
	writeb(0, MP200_UART0_BASE + MP200_UART_IER);
	writeb(0, MP200_UART0_BASE + MP200_UART_MCR);
	writeb(UART_LCR_DLAB, MP200_UART0_BASE + MP200_UART_LCR);
	writeb(UART_DIVISOR & 0xff, MP200_UART0_BASE + MP200_UART_DLL);
	writeb(UART_DIVISOR >> 8, MP200_UART0_BASE + MP200_UART_DLM);
	writeb(UART_LCR_8N1, MP200_UART0_BASE + MP200_UART_LCR);
	writeb(UART_FCR_ENABLE, MP200_UART0_BASE + MP200_UART_FCR);
	writeb(UART_FCR_CLEAR, MP200_UART0_BASE + MP200_UART_FCR);
	writeb(UART_FCR_ENABLE, MP200_UART0_BASE + MP200_UART_FCR);
	writeb(UART_FCR_CLEAR, MP200_UART0_BASE + MP200_UART_FCR);
	writeb(UART_FCR_ENABLE, MP200_UART0_BASE + MP200_UART_FCR);
	return 1;
}
