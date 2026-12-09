/*
 * NGP/kermit/src/lib/libpd/prodHdmi.c
 *
 * Production jig HDMI output, AKSV, and CEC diagnostic commands.
 */

#include "libpd.h"

int pdLibHdmiDevTestCecPolling(void);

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
