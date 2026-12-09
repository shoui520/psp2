/*
 * NGP/kermit/src/lib/libpd/prodHdmi.c
 *
 * Production jig HDMI output, AKSV, and CEC diagnostic commands.
 */

#include "libpd.h"

int pdLibHdmiDevTestCecPolling(void);

int pdLibJigCmdHdmiCecPolling(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("prodHdmi.c", 105, "invalid argument\n");
		return (int)0x80EE7001u;
	}
	if (*prmLen != 0u) {
		PD_LOG_ERR("prodHdmi.c", 112, "invalid argument length(%ld)\n", (long)*prmLen);
		*prmLen = 0;
		return (int)0x80EE7001u;
	}

	ret = pdLibHdmiDevTestCecPolling();
	if (ret < 0)
		PD_LOG_ERR("prodHdmi.c", 120, "ret=0x%08x\n", ret);
	*prmLen = 0;
	return ret;
}

int pdProdHdmiDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                       SceUInt8 *res, SceUInt32 *resLen)
{
	int ret;
	(void)req;
	(void)reqLen;

	switch (cmdId & 0xFFu) {
	case 0x00: {
		SceUInt32 devId = 0;
		ret = pdLibHdmiDevGetDeviceId(&devId);
		if (ret >= 0) { memcpy(res, &devId, 4); *resLen = 4; }
		return ret;
	}
	case 0x01:
		ret = pdLibHdmiDevCheckAksv(res);
		if (ret >= 0) *resLen = 5;
		return ret;
	case 0x02:
		return pdLibHdmiDevTestCecPolling();
	default:
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
