/*
 * NGP/kermit/src/lib/libpd/libpdserial.c
 *
 * Transport-agnostic factory serial interface dispatcher supporting:
 *   1 = UDCD USB virtual serial (udcd.c)
 *   2 = Network TCP/VSHNet (vshnet.c)
 *   3 = UART / Multi-connector / Micro-USB UART (uart.c)
 *   4 = USBD Jig Accessory (libpdusbdjigacc.c)
 */

#include "libpd.h"

extern const PdSerialOps g_pdUdcdSerialOps;
extern const PdSerialOps g_pdVshNetSerialOps;
extern const PdSerialOps g_pdUartSerialOps;
extern const PdSerialOps g_pdUsbdJigSerialOps;

static PdSerialContext s_serialCtx = { 0, 0, SCE_NULL };
PdSerialContext *g_pdSerialActiveCtx = SCE_NULL;

int pdLibSerialOpen(int ifType)
{
	const PdSerialOps *ops = SCE_NULL;
	int ret;

	switch (ifType) {
	case 1: ops = &g_pdUdcdSerialOps;    break;
	case 2: ops = &g_pdVshNetSerialOps;  break;
	case 3: ops = &g_pdUartSerialOps;    break;
	case 4: ops = &g_pdUsbdJigSerialOps; break;
	default:
		PD_LOG_ERR("libpdserial.c", 45, "invalid interface type=%d\n", ifType);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	if (s_serialCtx.isOpen)
		pdLibSerialClose();

	ret = ops->open(ifType);
	if (ret < 0)
		return ret;

	s_serialCtx.ifType = ifType;
	s_serialCtx.isOpen = 1;
	s_serialCtx.ops    = ops;
	g_pdSerialActiveCtx = &s_serialCtx;
	return SCE_OK;
}

int pdLibSerialClose(void)
{
	int ret = SCE_OK;
	if (s_serialCtx.isOpen && s_serialCtx.ops != SCE_NULL && s_serialCtx.ops->close != SCE_NULL)
		ret = s_serialCtx.ops->close();
	s_serialCtx.isOpen = 0;
	s_serialCtx.ifType = 0;
	s_serialCtx.ops    = SCE_NULL;
	g_pdSerialActiveCtx = SCE_NULL;
	return ret;
}

int pdLibSerialRead(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	if (!s_serialCtx.isOpen || s_serialCtx.ops == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ID;
	return s_serialCtx.ops->read(buf, len, timeoutMs);
}

int pdLibSerialWrite(const void *buf, SceSize len)
{
	if (!s_serialCtx.isOpen || s_serialCtx.ops == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ID;
	return s_serialCtx.ops->write(buf, len);
}
