/*
 * NGP/kermit/src/lib/libpd/ether.c
 *
 * Ethernet interface static IP & DHCP up/down bring-up for libpdnet.
 */

#include "libpd.h"

int pdNetIfLoUp(void);
int pdNetIfLoDown(void);
int pdNetIsIfUp(int ifIdx);

static int ether_parse_ipv4(const char *str, SceUInt32 *outAddr)
{
	unsigned int a = 0, b = 0, c = 0, d = 0;
	int part = 0;
	const char *p = str;

	if (str == SCE_NULL || outAddr == SCE_NULL)
		return 0;
	while (*p != '\0') {
		unsigned int val = 0;
		if (*p < '0' || *p > '9')
			return 0;
		while (*p >= '0' && *p <= '9') {
			val = val * 10u + (unsigned int)(*p - '0');
			++p;
		}
		if (val > 255u)
			return 0;
		if (part == 0) a = val;
		else if (part == 1) b = val;
		else if (part == 2) c = val;
		else if (part == 3) d = val;
		else return 0;
		++part;
		if (*p == '.') ++p;
		else if (*p != '\0') return 0;
	}
	if (part != 4)
		return 0;
	*outAddr = (d << 24) | (c << 16) | (b << 8) | a;
	return 1;
}

static void ether_dhcp_cb(int ifIdx, int event, int errCode)
{
	(void)ifIdx;
	switch (event) {
	case 0: PD_LOG_DBG("ether.c", 251, "DHCP allocated\n"); break;
	case 1: PD_LOG_DBG("ether.c", 254, "DHCP released\n"); break;
	case 5: PD_LOG_DBG("ether.c", 257, "DHCP error (code=0x%x)\n", errCode); break;
	default: break;
	}
}

int pdNetEtherUpStatic(const char *ip, const char *mask, const char *gw)
{
	SceUInt32 ipAddr = 0, maskAddr = 0, gwAddr = 0;
	SceUInt32 ifInfo[80];
	int ret;

	if (!pdNetIsIfUp(0)) {
		PD_LOG_DBG("ether.c", 39, "LO0 ifup\n");
		ret = pdNetIfLoUp();
		if (ret < 0) {
			PD_LOG_ERR("ether.c", 42, "ether.c, 42, ret=0x%x\n", ret);
			return ret;
		}
	} else {
		PD_LOG_DBG("ether.c", 37, "LO0 has been up already.\n");
	}

	if (pdNetIsIfUp(1))
		PD_LOG_DBG("ether.c", 48, "ETH0 has been up already.\n");
	else
		PD_LOG_DBG("ether.c", 50, "ETH0 ifup\n");

	if (!ether_parse_ipv4(ip, &ipAddr)) {
		PD_LOG_ERR("ether.c", 60, "ether.c, 60, ret=0\n");
		return -1;
	}
	if (!ether_parse_ipv4(mask, &maskAddr)) {
		PD_LOG_ERR("ether.c", 66, "ether.c, 66, ret=0\n");
		return -1;
	}
	if (!ether_parse_ipv4(gw, &gwAddr)) {
		PD_LOG_ERR("ether.c", 72, "ether.c, 72, ret=0\n");
		return -1;
	}

	memset(ifInfo, 0, sizeof(ifInfo));
	ret = sceNetSyscallGetIfList(ifInfo, 1);
	PD_LOG_DBG("ether.c", 92, "sceNetGetIfList() = %08x\n", ret);
	(void)ipAddr;
	(void)maskAddr;
	(void)gwAddr;
	return (ret < 0) ? ret : SCE_OK;
}

int pdNetEtherDownStatic(void)
{
	pdNetIfLoDown();
	return SCE_OK;
}

int pdNetEtherUpDhcp(SceUInt32 *outIpNetOrder)
{
	SceUInt32 ifInfo[80];
	int ret;

	if (!pdNetIsIfUp(0)) {
		PD_LOG_DBG("ether.c", 161, "LO0 ifup\n");
		ret = pdNetIfLoUp();
		if (ret < 0)
			return ret;
	}
	PD_LOG_DBG("ether.c", 172, "ETH0 ifup\n");
	ether_dhcp_cb(1, 0, 0);
	memset(ifInfo, 0, sizeof(ifInfo));
	ret = sceNetSyscallGetIfList(ifInfo, 1);
	if (ret >= 0 && outIpNetOrder != SCE_NULL)
		*outIpNetOrder = ifInfo[10];
	return (ret < 0) ? ret : SCE_OK;
}

int pdNetEtherDownDhcp(void)
{
	pdNetIfLoDown();
	return SCE_OK;
}

int pdLibEtherGetMac(SceUInt8 mac[6])
{
	SceUInt8 info[320];
	int ret;
	if (mac == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	memset(info, 0, sizeof(info));
	ret = ScePdEther_1C0A3D42(mac);
	if (ret < 0) {
		ret = sceNetSyscallGetIfList(info, 1);
		if (ret > 0) {
			memcpy(mac, &info[80], 6u);
			return SCE_OK;
		}
	}
	return ret;
}
