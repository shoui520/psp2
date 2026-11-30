/*
 * fatal.c - the start code's fatal error: "#<part>:<step>" on UART0, the step as a letter,
 * the error LED lit, and a stop, like the miniboot's
 */
#include <sys/param.h>

void	uart_putc __P((int));
void	board_error();		/* startup.c; it shows no more than that there is an error */
void	fatal __P((int, int)) __attribute__((__noreturn__));

void
fatal(part, step)
	int part, step;
{
	int letter;

	uart_putc('\n');
	uart_putc('#');
	uart_putc(part);
	uart_putc(':');
	if (step <= 0)
		letter = '?';
	else if (step <= 26)
		letter = 'a' + step - 1;
	else
		letter = '?';
	uart_putc(letter);
	uart_putc('\n');
	board_error(part, step);
	for (;;)
		;
}
