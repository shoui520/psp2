/*
 * NGP/kermit/src/lib/net/netconfig.c
 *
 * Self-contained SceNetConfig WLAN diagnostic helpers
 * (sceNetConfigWlanDiagGetDeviceInfo / GetGpio / SetGpio)
 * mirroring factTest_3.50_sdk400_base.elf (0x8103392c..0x81033a14).
 */

#include "libpd.h"

#define NET_CTL_WLAN_DIAG_GET_DEV_INFO  0x10000105
#define NET_CTL_WLAN_DIAG_GPIO          0x10000108

extern int sceNetControlInternal(int ifIndex, int code, void *ptr, int len);

typedef struct WlanDiagGpioReq {
	SceUInt32 inSize;
	SceUInt32 outSize;
	SceUInt16 isWrite;
	SceUInt16 pin;
	SceUInt32 value;
} WlanDiagGpioReq;

int sceNetConfigWlanDiagGetDeviceInfo(int id, void *outInfo)
{
	SceUInt32 *hdr = (SceUInt32 *)outInfo;

	if (hdr == SCE_NULL)
		return (int)0x80410116u;

	hdr[0] = 0;
	hdr[1] = 24;
	return sceNetControlInternal(id, NET_CTL_WLAN_DIAG_GET_DEV_INFO, outInfo, 24);
}

int sceNetConfigWlanDiagSetGpio(int id, int pin, int val)
{
	WlanDiagGpioReq req;

	memset(&req, 0, sizeof(req));
	req.inSize  = sizeof(req);
	req.outSize = sizeof(req);
	req.isWrite = 1;
	req.pin     = (SceUInt16)pin;
	req.value   = (SceUInt32)val;
	return sceNetControlInternal(id, NET_CTL_WLAN_DIAG_GPIO, &req, (int)sizeof(req));
}

int sceNetConfigWlanDiagGetGpio(int id, int pin, SceUInt32 *outVal)
{
	WlanDiagGpioReq req;
	int ret;

	if (outVal == SCE_NULL)
		return (int)0x80410116u;

	memset(&req, 0, sizeof(req));
	req.inSize  = sizeof(req);
	req.outSize = sizeof(req);
	req.isWrite = 0;
	req.pin     = (SceUInt16)pin;
	ret = sceNetControlInternal(id, NET_CTL_WLAN_DIAG_GPIO, &req, (int)sizeof(req));
	if (ret >= 0)
		*outVal = req.value;
	return ret;
}
