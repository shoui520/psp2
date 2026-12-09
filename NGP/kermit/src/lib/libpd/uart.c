/*
 * NGP/kermit/src/lib/libpd/uart.c
 *
 * Multi-connector / Micro-USB UART serial transport backend over ScePdUart.
 */

#include "libpd.h"

static int uart_open(int param)
{
	int ret;
	(void)param;
	ret = ScePdUart_8F9978AC(115200);
	if (ret < 0)
		PD_LOG_ERR("uart.c", 42, "scePdUartOpen failed: 0x%08x\n", ret);
	return ret;
}

static int uart_close(void)
{
	return ScePdUart_41B1EB51();
}

static int uart_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	return ScePdUart_641C378B(buf, len, timeoutMs);
}

static int uart_write(const void *buf, SceSize len)
{
	return ScePdUart_96172F5C(buf, len);
}

static int uart_flush(void)
{
	return ScePdUart_2723FC97();
}

const PdSerialOps g_pdUartSerialOps = {
	uart_open,
	uart_close,
	uart_read,
	uart_write,
	uart_flush,
};
