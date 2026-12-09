/*
 * NGP/kermit/src/lib/libpd/prodEther.c
 *
 * Production jig wired Ethernet PHY / MAC / loopback test commands.
 */

#include "libpd.h"

int pdLibEtherGetLinkStatus(int *linkUp);
int pdLibEtherSetLoopback(int enable);

int pdProdEtherDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen)
{
	int ret;

	switch (cmdId & 0xFFu) {
	case 0x00:
		ret = pdLibEtherGetMac(res);
		if (ret >= 0) *resLen = 6;
		return ret;
	case 0x01: {
		int linkUp = 0;
		ret = pdLibEtherGetLinkStatus(&linkUp);
		if (ret >= 0) { memcpy(res, &linkUp, 4); *resLen = 4; }
		return ret;
	}
	case 0x02:
		return pdLibEtherSetLoopback((req != SCE_NULL && reqLen > 0) ? req[0] : 0);
	default:
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
