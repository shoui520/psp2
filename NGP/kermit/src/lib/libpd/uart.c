/*
 * NGP/kermit/src/lib/libpd/uart.c
 *
 * Multi-connector / Micro-USB UART serial transport backend over ScePdUart.
 */

#include "libpd.h"

#define PD_SER_ERR_PARAM   ((int)0x80EE6E01)
#define PD_SER_ERR_TIMEOUT ((int)0x80EE6E03)
#define PD_SER_ERR_OPENED  ((int)0x80EE6E04)

static int s_uartState = 0;

static int uart_open(int param)
{
	SceUInt32 cfg[5];
	int ret = SCE_OK;
	(void)param;

	if (s_uartState == 6) {
		PD_LOG_ERR("uart.c", 88, "already opened\n");
		return PD_SER_ERR_OPENED;
	}

	if ((ScePdPower_0C1BD4E1() & 8) == 0) {
		ret = ScePdUart_7314701F(1);
		if (ret < 0) {
			PD_LOG_ERR("uart.c", 100, "select port failed\n");
			return ret;
		}
	}

	memset(cfg, 0, sizeof(cfg));
	cfg[0] = 0x1001Au; /* 65562: 115200 8N1 */
	cfg[1] = 3u;
	ScePdUart_41B1EB51(0, cfg);
	s_uartState = 6;
	PD_LOG_DBG("uart.c", 120, "Serial communication start ...\n");
	return ret;
}

static int uart_close(void)
{
	ScePdUart_641C378B(0);
	s_uartState = 0;
	return SCE_OK;
}

static int uart_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	SceUInt32 timeoutUs = (timeoutMs > 0u) ? (timeoutMs * 1000u) : 90000000u;
	int ret;

	if (buf == SCE_NULL || len > 0x20018u)
		return SCE_PD_ERROR_INVALID_ARG;

	ret = ScePdUart_96172F5C(0, buf, len, &timeoutUs);
	if (ret < 0) {
		PD_LOG_ERR("uart.c", 163, "Cannot read (ret = %08x)\n", ret);
		return ret;
	}
	if (ret == 0)
		return PD_SER_ERR_TIMEOUT;
	return ret;
}

static int uart_write(const void *buf, SceSize len)
{
	int ret;

	if (buf == SCE_NULL)
		return PD_SER_ERR_PARAM;
	ret = ScePdUart_8F9978AC(0, buf, len);
	if (ret < 0)
		PD_LOG_ERR("uart.c", 211, "uart read failed (%08x)\n", ret);
	return ret;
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
