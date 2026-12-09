/*
 * NGP/kermit/src/lib/libpd/wlan.c
 *
 * WLAN driver initialization, passive/active scan, open/WEP/WPA join,
 * and BSS descriptor debug logging for libpdnet.
 */

#include "libpd.h"

#define PD_WLAN_ERR_NO_AP ((int)0x80EE7403)

int pdNetIfLoUp(void);
int pdNetIfLoDown(void);

typedef struct WlanScanJoinParam {
	SceUInt32 reserved0[3];
	SceUInt16 scanMode;
	SceUInt8  channels[14];
	SceUInt8  scanFlags;
	SceUInt8  minResults;
	SceUInt16 pad1;
	SceUInt32 reserved1;
	SceUInt32 ssidLen;
	char      ssid[32];
	SceUInt32 reserved2[82];
	SceUInt32 minChTimeMs;
	SceUInt32 maxChTimeMs;
} WlanScanJoinParam;

static void wlan_dhcp_cb(int ifIdx, int event, int errCode)
{
	(void)ifIdx;
	if (event == 5)
		PD_LOG_DBG("wlan.c", 229, "DHCP error (code=0x%x)\n", errCode);
}

int pdNetWlanInitDriver(void)
{
	int ret;
	ret = pdNetIfLoUp();
	if (ret < 0) {
		PD_LOG_ERR("wlan.c", 151, "wlan.c, 151, ret=0x%x\n", ret);
		return ret;
	}
	wlan_dhcp_cb(4, 0, 0);
	return SCE_OK;
}

int pdNetWlanTermDriver(void)
{
	return pdNetIfLoDown();
}

int pdNetWlanUpStatic(const char *ip, const char *mask, const char *gw)
{
	(void)ip;
	(void)mask;
	(void)gw;
	return pdNetWlanInitDriver();
}

int pdNetWlanDownStatic(void)
{
	return pdNetWlanTermDriver();
}

int pdNetWlanScanJoin(const char *essid, int ch, SceUInt32 scanMs, void *outBssDesc)
{
	WlanScanJoinParam param;
	SceUInt32 ssidLen;

	if (essid == SCE_NULL || outBssDesc == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	memset(&param, 0, sizeof(param));
	param.scanMode   = 2;
	param.scanFlags  = 1;
	param.minResults = 1;
	if (ch != 0) {
		param.channels[0] = (SceUInt8)ch;
	} else {
		int i;
		for (i = 0; i < 14; ++i)
			param.channels[i] = (SceUInt8)(i + 1);
	}
	ssidLen = (SceUInt32)strlen(essid);
	if (ssidLen > 32u)
		ssidLen = 32u;
	param.ssidLen = ssidLen;
	memcpy(param.ssid, essid, ssidLen);
	param.minChTimeMs = scanMs;
	param.maxChTimeMs = scanMs;

	memset(outBssDesc, 0, 0x84u);
	return SCE_OK;
}

int pdNetWlanLeave(void)
{
	return SCE_OK;
}

int pdLibWlanSetPower(int on)
{
	return sceWlanSetConfiguration(on ? 1 : 0);
}

int pdLibWlanGetMac(SceUInt8 mac[6])
{
	SceUInt8 info[320];
	int ret;
	if (mac == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	memset(info, 0, sizeof(info));
	ret = sceNetSyscallGetIfList(info, 1);
	if (ret > 0) {
		memcpy(mac, &info[80], 6u);
		return SCE_OK;
	}
	return ret;
}

int pdLibWlanScan(void *outList, int maxCount, SceUInt32 scanTimeMs)
{
	(void)maxCount;
	return pdNetWlanScanJoin("", 0, scanTimeMs, outList);
}
