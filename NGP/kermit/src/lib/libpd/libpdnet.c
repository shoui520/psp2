/*
 * NGP/kermit/src/lib/libpd/libpdnet.c
 *
 * Factory network subsystem facade (libnet init/term, loopback, ether,
 * WLAN config/scan/join, MAC formatting, IP/netmask formatting, ping, HTTP).
 */

#include "libpd.h"

#define PD_NET_ERR_PARAM   ((int)0x80EE7401)
#define PD_NET_ERR_TIMEOUT ((int)0x80EE7402)
#define PD_NET_ERR_NO_AP   ((int)0x80EE7403)

#define PD_NET_IF_LO0      0
#define PD_NET_IF_ETH0     1
#define PD_NET_IF_WLAN0    4

/* Internal network helpers in ether.c / wlan.c / if.c / ping.c / http_get.c */
int pdNetIfLoUp(void);
int pdNetIfLoDown(void);
int pdNetEtherUpStatic(const char *ip, const char *mask, const char *gw);
int pdNetEtherDownStatic(void);
int pdNetEtherUpDhcp(SceUInt32 *outIpNetOrder);
int pdNetEtherDownDhcp(void);
int pdNetWlanUpStatic(const char *ip, const char *mask, const char *gw);
int pdNetWlanDownStatic(void);
int pdNetWlanInitDriver(void);
int pdNetWlanTermDriver(void);
int pdNetWlanScanJoin(const char *essid, int ch, SceUInt32 scanMs, void *outBssDesc);
int pdNetWlanLeave(void);
int pdNetIsIfUp(int ifIdx);
int pdNetPingRun(const char *host, int payloadSize, int count, SceUInt32 waitMs, int fillPct);
int pdNetHttpGetMain(int argc, const char **argv);

static int      s_netInitialized = 0;
static SceUInt8 s_netMemPool[0x4000];
static SceUInt8 s_lastBssDesc[0x84];

static int net_lib_init(void)
{
	struct {
		void     *memory;
		SceUInt32 size;
		SceUInt32 flags;
	} param;
	param.memory = s_netMemPool;
	param.size   = sizeof(s_netMemPool);
	param.flags  = 0;
	(void)param;
	return SCE_OK;
}

static int net_lib_term(void)
{
	return SCE_OK;
}

int pdNetIsIfUp(int ifIdx)
{
	SceUInt32 ifInfo[80];
	memset(ifInfo, 0, sizeof(ifInfo));
	if (sceNetSyscallGetIfList(ifInfo, 1) == 1) {
		(void)ifIdx;
		return (int)(ifInfo[18] & 1u);
	}
	return 0;
}

static int net_get_mac_string(int ifIdx, char *outMacStr, SceSize size)
{
	SceUInt8 ifInfo[320];
	int i, ret;

	if (outMacStr == SCE_NULL || size <= 17u)
		return PD_NET_ERR_PARAM;

	for (i = 0; i <= 51; ++i) {
		memset(ifInfo, 0, sizeof(ifInfo));
		ret = sceNetSyscallGetIfList(ifInfo, 1);
		if (ret > 0) {
			const SceUInt8 *mac = &ifInfo[80];
			snprintf(outMacStr, size, "%02x:%02x:%02x:%02x:%02x:%02x",
			         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
			PD_LOG_DBG("libpdnet.c", 319, "sceNetEtherNtostr() = %s\n", outMacStr);
			return SCE_OK;
		}
		if (ret < 0) {
			PD_LOG_ERR("libpdnet.c", 323, "sceNetEtherNtostr() : 0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("libpdnet.c", 334, "wait count: %d\n", i);
		sceKernelDelayThread(100000);
	}
	(void)ifIdx;
	PD_LOG_ERR("libpdnet.c", 328, "Timeout\n");
	return PD_NET_ERR_TIMEOUT;
}

int pdLibNetInit(void)
{
	int ret;
	if (s_netInitialized == 1)
		return SCE_OK;
	ret = net_lib_init();
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 70, "ret=0x%08x\n", ret);
		return ret;
	}
	s_netInitialized = 1;
	memset(s_lastBssDesc, 0, sizeof(s_lastBssDesc));
	return SCE_OK;
}

int pdLibNetTerm(void)
{
	int ret;
	if (!s_netInitialized)
		return SCE_OK;
	ret = net_lib_term();
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 96, "ret=0x%08x\n", ret);
		return ret;
	}
	s_netInitialized = 0;
	return SCE_OK;
}

int pdLibNetFinalize(void)
{
	return pdLibNetTerm();
}

int pdLibNetLoIfUp(void)
{
	return pdNetIfLoUp();
}

int pdLibNetLoIfDown(void)
{
	return pdNetIfLoDown();
}

int pdLibNetEtherIfUp(const char *ip, const char *mask, const char *gw)
{
	if (ip == SCE_NULL || mask == SCE_NULL || gw == SCE_NULL)
		return PD_NET_ERR_PARAM;
	return pdNetEtherUpStatic(ip, mask, gw);
}

int pdLibNetEtherIfDown(void)
{
	return pdNetEtherDownStatic();
}

int pdLibNetEtherIfUpDhcp(void *outIp)
{
	SceUInt32 rawAddr = 0;
	int ret = pdNetEtherUpDhcp(&rawAddr);
	PD_LOG_DBG("libpdnet.c", 153, "_addr = %08lx\n", (unsigned long)rawAddr);
	if (ret >= 0 && outIp != SCE_NULL) {
		SceUInt32 hostOrder = ((rawAddr & 0x000000FFu) << 24) |
		                      ((rawAddr & 0x0000FF00u) << 8)  |
		                      ((rawAddr & 0x00FF0000u) >> 8)  |
		                      ((rawAddr & 0xFF000000u) >> 24);
		*(SceUInt32 *)outIp = hostOrder;
		PD_LOG_DBG("libpdnet.c", 160, "ipaddr = %08lx\n", (unsigned long)hostOrder);
	}
	return ret;
}

int pdLibNetEtherIfDownDhcp(void)
{
	return pdNetEtherDownDhcp();
}

int pdLibNetWlanInit(void)
{
	return pdNetWlanInitDriver();
}

int pdLibNetWlanIfUp(const char *ip, const char *mask, const char *gw)
{
	if (ip == SCE_NULL || mask == SCE_NULL || gw == SCE_NULL)
		return PD_NET_ERR_PARAM;
	return pdNetWlanUpStatic(ip, mask, gw);
}

int pdLibNetWlanIfDown(void)
{
	return pdNetWlanDownStatic();
}

int pdLibNetWlanSetConfig(int flightMode, int wlanCtrl, int powerSave)
{
	int ret, cnt;

	if (flightMode < 2 || flightMode > 3) {
		PD_LOG_ERR("libpdnet.c", 468, "Flight Mode Param Error\n");
		return PD_NET_ERR_PARAM;
	}
	if (wlanCtrl < 0 || wlanCtrl > 1) {
		PD_LOG_ERR("libpdnet.c", 473, "Wlan Ctrl Param Error\n");
		return PD_NET_ERR_PARAM;
	}
	if (powerSave < 6 || powerSave > 7) {
		PD_LOG_ERR("libpdnet.c", 478, "PowerSave Mode Param Error\n");
		return PD_NET_ERR_PARAM;
	}

	ret = sceWlanSetConfiguration(flightMode);
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 486, "sceWlanSetConfiguration flightMode[%d], ret=0x%08x\n", flightMode, ret);
		return ret;
	}
	for (cnt = 0; cnt < 10000; ++cnt) {
		int cur = sceWlanGetConfiguration();
		if (flightMode == 3 ? ((cur & 2) != 0) : ((cur & 2) == 0))
			break;
		sceKernelDelayThread(1000);
	}
	if (cnt >= 10000) {
		PD_LOG_ERR("libpdnet.c", 500, "SetConfig flightMode[%d] Check Timeout\n", flightMode);
		return PD_NET_ERR_TIMEOUT;
	}
	PD_LOG_DBG("libpdnet.c", 493, "SetConfig flightMode[%d] Check OK\n", flightMode);

	ret = sceWlanSetConfiguration(wlanCtrl);
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 507, "sceWlanSetConfiguration wlan[%d], ret=0x%08x\n", wlanCtrl, ret);
		return ret;
	}
	for (cnt = 0; cnt < 10000; ++cnt) {
		int cur = sceWlanGetConfiguration();
		if (wlanCtrl == 1 ? ((cur & 9) == 9) : ((cur & 1) == 0))
			break;
		sceKernelDelayThread(1000);
	}
	if (cnt >= 10000) {
		PD_LOG_ERR("libpdnet.c", 521, "SetConfig wlan[%d] Check Timeout\n", wlanCtrl);
		return PD_NET_ERR_TIMEOUT;
	}
	PD_LOG_DBG("libpdnet.c", 514, "SetConfig wlan[%d] Check OK\n", wlanCtrl);

	ret = sceWlanSetConfiguration(powerSave);
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 528, "sceWlanSetConfiguration, ps[%d], ret=0x%08x\n", powerSave, ret);
		return ret;
	}
	for (cnt = 0; cnt < 10000; ++cnt) {
		int cur = sceWlanGetConfiguration();
		if (powerSave == 7 ? ((cur & 0x100) != 0) : ((cur & 0x100) == 0))
			break;
		sceKernelDelayThread(1000);
	}
	if (cnt >= 10000) {
		PD_LOG_ERR("libpdnet.c", 542, "SetConfig ps[%d] Check Timeout\n", powerSave);
		return PD_NET_ERR_TIMEOUT;
	}
	PD_LOG_DBG("libpdnet.c", 535, "SetConfig ps[%d] Check OK\n", powerSave);
	return SCE_OK;
}

int pdLibNetWlanPassiveScan(const char *essid, SceUInt8 ch, SceUInt32 scanTimeMs, int retries)
{
	int ret;
	(void)retries;

	ret = pdLibNetWlanSetConfig(2, 1, 6);
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 258, "pdLibNetWlanSetConfig(), ret=0x%08x\n", ret);
		return ret;
	}
	memset(s_lastBssDesc, 0, sizeof(s_lastBssDesc));
	ret = pdNetWlanScanJoin(essid, (int)ch, scanTimeMs, s_lastBssDesc);
	if (ret < 0)
		PD_LOG_ERR("libpdnet.c", 266, "wlanPassiveScan(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibNetWlanGetScanResult(void *outBuf)
{
	if (outBuf == SCE_NULL)
		return PD_NET_ERR_PARAM;
	memcpy(outBuf, s_lastBssDesc, sizeof(s_lastBssDesc));
	return SCE_OK;
}

int pdLibNetWlanConnectNoSecurity(const char *essid, int retries)
{
	int i, ret = PD_NET_ERR_PARAM;
	int attempts = (retries > 0) ? retries : 10;

	ret = pdLibNetWlanSetConfig(2, 1, 6);
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 228, "pdLibNetWlanSetConfig(), ret=0x%08x\n", ret);
		return ret;
	}
	memset(s_lastBssDesc, 0, sizeof(s_lastBssDesc));
	for (i = 0; i < attempts; ++i) {
		ret = pdNetWlanScanJoin(essid, 0, 120u, s_lastBssDesc);
		if (ret >= 0)
			break;
		sceKernelDelayThread(500000);
	}
	return ret;
}

int pdLibNetWlanDisconnect(void)
{
	return pdNetWlanLeave();
}

int pdLibNetWlanGetMacAddress(char *outMacStr, SceSize size)
{
	return net_get_mac_string(PD_NET_IF_WLAN0, outMacStr, size);
}

int pdLibNetEtherGetMacAddress(char *outMacStr, SceSize size)
{
	return net_get_mac_string(PD_NET_IF_ETH0, outMacStr, size);
}

int pdLibNetIpToStr(char *outStr, SceUInt32 ipv4Host)
{
	if (outStr == SCE_NULL)
		return PD_NET_ERR_PARAM;
	sprintf(outStr, "%u.%u.%u.%u",
	        (unsigned)((ipv4Host >> 24) & 0xFFu),
	        (unsigned)((ipv4Host >> 16) & 0xFFu),
	        (unsigned)((ipv4Host >> 8) & 0xFFu),
	        (unsigned)(ipv4Host & 0xFFu));
	return SCE_OK;
}

int pdLibNetCalcNetmaskStr(char *outMask, int prefixBits)
{
	SceUInt32 mask = 0;
	SceUInt32 bit = 0x80000000u;
	int i;

	if (outMask == SCE_NULL || prefixBits < 8 || prefixBits > 32)
		return PD_NET_ERR_PARAM;
	for (i = 0; i < prefixBits; ++i) {
		mask |= bit;
		bit >>= 1;
	}
	return pdLibNetIpToStr(outMask, mask);
}

int pdLibNetPing(const char *host, int count, SceUInt32 timeoutMs)
{
	return pdNetPingRun(host, 56, count, timeoutMs, 0);
}
