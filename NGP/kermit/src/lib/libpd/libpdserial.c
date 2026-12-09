/*
 * NGP/kermit/src/lib/libpd/libpdserial.c
 *
 * Transport-agnostic factory serial interface dispatcher supporting:
 *   0 = UDCD USB virtual serial (udcd.c)
 *   1 = UART / Multi-connector / Micro-USB UART (uart.c)
 *   2 = USB-Ether TCP (vshnet.c)
 *   3 = WLAN TCP (vshnet.c)
 *   4 = VSHNet TCP / USBD Jig (vshnet.c)
 */

#include "libpd.h"

extern const PdSerialOps g_pdUdcdSerialOps;
extern const PdSerialOps g_pdVshNetSerialOps;
extern const PdSerialOps g_pdUartSerialOps;
void pdLibVshNetSetConfig(const PdJigNetConfig *cfg);

static PdSerialContext s_serialCtx = { 0, 0, SCE_NULL };
PdSerialContext *g_pdSerialActiveCtx = SCE_NULL;

static const PdSerialOps *select_ops(int ifType)
{
	switch (ifType) {
	case 0: return &g_pdUdcdSerialOps;
	case 1: return &g_pdUartSerialOps;
	case 2:
	case 3:
	case 4: return &g_pdVshNetSerialOps;
	default: return SCE_NULL;
	}
}

PdSerialContext *pdLibSerialNew(int ifType, const PdJigNetConfig *netCfg)
{
	const PdSerialOps *ops = select_ops(ifType);
	PdSerialContext *ctx;

	if (ops == SCE_NULL) {
		PD_LOG_ERR("libpdserial.c", 99, "invalit argument\n");
		return SCE_NULL;
	}

	ctx = (PdSerialContext *)malloc(sizeof(PdSerialContext));
	if (ctx == SCE_NULL) {
		PD_LOG_ERR("libpdserial.c", 58, "malloc failed\n");
		return SCE_NULL;
	}
	memset(ctx, 0, sizeof(*ctx));
	ctx->ifType = ifType;
	ctx->isOpen = 0;
	ctx->ops    = ops;

	if (netCfg != SCE_NULL)
		pdLibVshNetSetConfig(netCfg);
	return ctx;
}

void pdLibSerialDelete(PdSerialContext *ctx)
{
	if (ctx != SCE_NULL) {
		if (ctx->ifType == 2 || ctx->ifType == 3)
			pdLibNetFinalize();
		free(ctx);
	}
}

int pdLibSerialOpen(int ifType)
{
	const PdSerialOps *ops = select_ops(ifType);
	int ret;

	if (ops == SCE_NULL) {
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
