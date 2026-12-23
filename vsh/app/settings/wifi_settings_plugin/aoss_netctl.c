/*
 * SceSettings wifi_settings_plugin — AOSS Vita NetCtl / Socket wrapper
 * (0x8117e0b4..0x8117ec78 + 0x8117ee34 CEX).
 */
#include "aoss_internal.h"
#include <kernel.h>
#include <stddef.h>

extern void *sceClibMemset(void *dst, int c, SceSize n);
extern void *sceClibMemcpy_safe(void *dst, const void *src, SceSize n);
extern int sceClibMemcmp(const void *lhs, const void *rhs, SceSize n);
extern char *sceClibStrncpy(char *dst, const char *src, SceSize n);
extern SceSize sceClibStrnlen(const char *str, SceSize maxLen);
extern int sceClibSnprintf(char *buf, SceSize size, const char *fmt, ...);

extern SceInt32 sceNetCtlCheckCallback(void);
extern SceInt32 SceNetInternal_235DE96C(SceInt32 type, void *buf, SceInt32 count);
extern SceInt32 SceNetCtl_AC326DB7(void (*func)(SceInt32, void *), void *arg, SceInt32 *cid);
extern SceInt32 SceNetCtl_229EAA64(SceInt32 cid);
extern SceInt32 SceNetCtl_DD96DA85(void);
extern SceInt32 SceNetCtl_6A56FC3A(const void *ssids, SceInt32 count, const void *opt);
extern SceInt32 SceNetCtl_300E8877(SceInt32 eventType, SceInt32 *errCode);
extern SceInt32 SceNetCtl_47980B9B(void);
extern SceInt32 SceNetCtl_92EB6B1A(SceInt32 idx, void *bssInfo);
extern SceInt32 SceNetCtl_17FB44C4(const void *tempConfig);
extern SceInt32 SceNetCtl_C33D7374(SceInt32 code, void *info);
extern SceInt32 SceNetCtl_AB1462C5(SceInt32 eventType);

typedef struct AossNetIfInfo {
	SceUInt8 header[0x50];
	SceUInt16 mac[3];
	SceUInt8 tail[0x5A];
} AossNetIfInfo;

typedef struct AossNetCtlBssInfo {
	SceUInt8 header[0x10];
	SceUInt8 bssid[6];
	SceUInt8 bssidAlign[2];
	char ssid[32];
	SceUInt8 ssidAlign[4];
	SceUInt32 ssidLen;
} AossNetCtlBssInfo; /* 0x40 bytes */

typedef struct AossNetCtlConfig {
	SceUInt32 configId;           /* +0x000 */
	SceInt32 confFlag;            /* +0x004 */
	SceInt32 confType;            /* +0x008 */
	char confName[65];            /* +0x00C */
	char confNameAlign[3];        /* +0x04D */
	SceUInt32 device;             /* +0x050 */
	SceInt32 enableAutoConnect;   /* +0x054 */
	SceUInt32 mtu;                /* +0x058 */
	SceUInt32 channel;            /* +0x05C */
	char ssid[33];                /* +0x060 */
	char ssidAlign[3];            /* +0x081 */
	SceUInt32 wifiSecurity;       /* +0x084 */
	char securityKey[65];         /* +0x088 */
	char securityKeyAlign[3];     /* +0x0C9 */
	SceUInt32 eapType;            /* +0x0CC */
	char eapIdentity[56];         /* +0x0D0 */
	SceUInt32 ipConfig;           /* +0x108 */
	char dhcpHostname[256];       /* +0x10C */
	char authName[128];           /* +0x20C */
	char authKey[128];            /* +0x28C */
	char ipAddress[16];           /* +0x30C */
	char netmask[16];             /* +0x31C */
	char defaultRoute[16];        /* +0x32C */
	SceUInt32 dnsFlag;            /* +0x33C */
	char primaryDns[16];          /* +0x340 */
	char secondaryDns[16];        /* +0x350 */
	SceUInt32 httpProxyFlag;      /* +0x360 */
	char httpProxyServer[256];    /* +0x364 */
	SceUInt32 httpProxyPort;      /* +0x464 */
	SceUInt32 reservedTail[104];  /* +0x468..0x607 */
} AossNetCtlConfig; /* 0x608 bytes */

static SceInt32 s_aossRunning = 0;
static AossStatusCallback s_aossStatusCb = NULL;
static AossMallocFunc s_aossMalloc = NULL;
static AossFreeFunc s_aossFree = NULL;
static AossRandFunc s_aossRand = NULL;
static SceInt32 s_aossSock = -1;
static SceInt32 s_aossCancel = 0;
static SceInt32 s_aossLastError = 0;

static AossNetCtlConfig s_aossSavedConfig;
static SceInt32 s_aossNetCtlEventDone;
static AossConnectReq s_aossConnectReq;

SceInt32 aossNetCtlInit(AossStatusCallback statusCb, AossMallocFunc mallocFn,
                        AossFreeFunc freeFn, AossRandFunc randFn);
SceInt32 aossNetCtlAbort(void);
SceInt32 aossNetCtlGetLastError(void);
static void aossNetCtlCbConnect(SceInt32 eventType, void *arg);
static void aossNetCtlCbDisconnect(SceInt32 eventType, void *arg);
static void aossNetCtlCbScan(SceInt32 eventType, void *arg);
SceInt32 aossNetCtlConnectTemp(const AossNetCtlConfig *cfg);

/* 0x8117e0b4 */
SceInt32 aossNetCtlStart(AossStatusCallback statusCb, AossMallocFunc mallocFn,
                         AossFreeFunc freeFn, AossRandFunc randFn,
                         AossOutResult *outResult)
{
	AossNetIfInfo ifInfo;
	AossParam param;
	SceInt32 ret;

	if (s_aossRunning == 1)
		return (SceInt32)0x80412221u;

	s_aossRunning = 1;
	sceClibMemset(&param, 0, sizeof(param));
	param.secMask = 0x0F;
	param.deviceType = 0x50;
	sceClibStrncpy(param.deviceName, "PlayStation(R)Vita", sizeof(param.deviceName));
	param.deviceNameLen = (SceUInt16)(sceClibStrnlen(param.deviceName, sizeof(param.deviceName)) + 1);
	param.scanRetries = 105;
	param.scanIntervalMs = -1;
	param.protoRetries = -1;
	param.protoIntervalMs = -1;
	param.recvTimeoutMs = -1;

	ret = SceNetInternal_235DE96C(4, &ifInfo, 1);
	if (ret >= 0) {
		if (ret == 0) {
			ret = (SceInt32)0x80412223u;
		} else {
			SceUInt16 *dstMac = (SceUInt16 *)param.macAddr;
			dstMac[0] = ifInfo.mac[0];
			dstMac[1] = ifInfo.mac[1];
			dstMac[2] = ifInfo.mac[2];

			ret = aossNetCtlInit(statusCb, mallocFn, freeFn, randFn);
			if (ret >= 0) {
				if (aossCoreExecute(&param) != 0 || param.errCode != 0) {
					ret = aossNetCtlGetLastError();
					if (ret >= 0)
						ret = (SceInt32)((SceUInt32)param.errCode | 0x80412200u);
				} else {
					sceClibMemset(outResult, 0, sizeof(*outResult));
					if ((param.secMask & 1) != 0 && param.result.wep64Ssid[0] != '\0') {
						sceClibStrncpy(outResult->wep64.ssid, param.result.wep64Ssid,
						               sizeof(outResult->wep64.ssid));
						sceClibSnprintf(outResult->wep64.key, sizeof(outResult->wep64.key),
						                "%02x%02x%02x%02x%02x",
						                param.result.wep64Key[0][0],
						                param.result.wep64Key[0][1],
						                param.result.wep64Key[0][2],
						                param.result.wep64Key[0][3],
						                param.result.wep64Key[0][4]);
					}
					if ((param.secMask & 2) != 0 && param.result.wep128Ssid[0] != '\0') {
						sceClibStrncpy(outResult->wep128.ssid, param.result.wep128Ssid,
						               sizeof(outResult->wep128.ssid));
						sceClibSnprintf(outResult->wep128.key, sizeof(outResult->wep128.key),
						                "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
						                param.result.wep128Key[0][0],
						                param.result.wep128Key[0][1],
						                param.result.wep128Key[0][2],
						                param.result.wep128Key[0][3],
						                param.result.wep128Key[0][4],
						                param.result.wep128Key[0][5],
						                param.result.wep128Key[0][6],
						                param.result.wep128Key[0][7],
						                param.result.wep128Key[0][8],
						                param.result.wep128Key[0][9],
						                param.result.wep128Key[0][10],
						                param.result.wep128Key[0][11],
						                param.result.wep128Key[0][12]);
					}
					if ((param.secMask & 4) != 0 && param.result.wpaTkipSsid[0] != '\0') {
						sceClibStrncpy(outResult->wpaTkip.ssid, param.result.wpaTkipSsid,
						               sizeof(outResult->wpaTkip.ssid));
						sceClibStrncpy(outResult->wpaTkip.key, param.result.wpaTkipKey,
						               sizeof(outResult->wpaTkip.key));
					}
					if ((param.secMask & 8) != 0 && param.result.wpaAesSsid[0] != '\0') {
						sceClibStrncpy(outResult->wpaAes.ssid, param.result.wpaAesSsid,
						               sizeof(outResult->wpaAes.ssid));
						sceClibStrncpy(outResult->wpaAes.key, param.result.wpaAesKey,
						               sizeof(outResult->wpaAes.key));
					}
					ret = 0;
				}
			}
		}
	}

	aossOsDisconnect();
	s_aossRunning = 0;
	return ret;
}

/* 0x8117e350 */
SceInt32 aossNetCtlCancel(void)
{
	return aossNetCtlAbort();
}

/* 0x8117e358 */
void *aossOsMalloc(SceSize size)
{
	return s_aossMalloc(size);
}

/* 0x8117e368 */
void aossOsFree(void *ptr)
{
	s_aossFree(ptr);
}

/* 0x8117e378 */
SceInt32 aossOsMemcmp(const void *lhs, const void *rhs, SceSize n)
{
	return sceClibMemcmp(lhs, rhs, n);
}

/* 0x8117e380 */
void *aossOsMemcpy(void *dst, const void *src, SceSize n)
{
	return sceClibMemcpy_safe(dst, src, n);
}

/* 0x8117e388 */
void *aossOsMemset(void *dst, SceInt32 c, SceSize n)
{
	return sceClibMemset(dst, c, n);
}

/* 0x8117e390 */
SceInt32 aossOsRand(void)
{
	return s_aossRand();
}

/* 0x8117e3a0 */
SceSize aossOsStrnlen(const char *str, SceSize maxLen)
{
	return sceClibStrnlen(str, maxLen);
}

/* 0x8117e3a8 */
SceInt32 aossOsBind(SceInt32 sock, const SceNetSockaddr *addr, SceUInt32 addrLen)
{
	const SceNetSockaddr *localAddr = addr;
	return sceNetBind(sock, localAddr, addrLen);
}

/* 0x8117e3d0 */
SceInt32 aossOsRecvfrom(SceInt32 sock, void *buf, SceUInt32 len, SceInt32 flags,
                        SceNetSockaddr *from, SceUInt32 *fromLen)
{
	return sceNetRecvfrom(sock, buf, len, flags, from, fromLen);
}

/* 0x8117e3e4 */
SceInt32 aossOsSendto(SceInt32 sock, const void *buf, SceUInt32 len, SceInt32 flags,
                      const SceNetSockaddr *to, SceUInt32 toLen)
{
	return sceNetSendto(sock, buf, len, flags, to, toLen);
}

/* 0x8117e3f8 */
SceInt32 aossOsSocket(const char *name, SceInt32 domain, SceInt32 type, SceInt32 protocol)
{
	SceInt32 sock = sceNetSocket(name, domain, type, protocol);
	s_aossSock = sock;
	return sock;
}

/* 0x8117e40a */
SceInt32 aossOsSocketClose(SceInt32 sock)
{
	SceInt32 ret = sceNetSocketClose(sock);
	if (sock == s_aossSock)
		s_aossSock = -1;
	return ret;
}

/* 0x8117e430 */
SceInt32 aossOsSetsockopt(SceInt32 sock, SceInt32 level, SceInt32 optname,
                          const void *optval, SceUInt32 optlen)
{
	SceInt32 nonblock;

	if (sceNetSetsockopt(sock, level, optname, optval, optlen) < 0)
		return -1;
	nonblock = 1;
	if (sceNetSetsockopt(sock, SCE_NET_SOL_SOCKET, 0x0800, &nonblock, sizeof(nonblock)) < 0)
		return -1;
	return 0;
}

/* 0x8117e484 */
SceInt32 aossOsEpollCreate(const char *name, SceInt32 flags)
{
	return sceNetEpollCreate(name, flags);
}

/* 0x8117e48c */
SceInt32 aossOsEpollControl(SceInt32 eid, SceInt32 op, SceInt32 id, SceNetEpollEvent *ev)
{
	return sceNetEpollControl(eid, op, id, ev);
}

/* 0x8117e494 */
SceInt32 aossOsEpollWait(SceInt32 eid, SceNetEpollEvent *events, SceInt32 maxEvents, SceInt32 timeout)
{
	return sceNetEpollWait(eid, events, maxEvents, timeout);
}

/* 0x8117e49c */
SceInt32 aossOsEpollDestroy(SceInt32 eid)
{
	return sceNetEpollDestroy(eid);
}

/* 0x8117e4a4 */
SceUInt32 aossOsHtonl(SceUInt32 hostlong)
{
	return sceNetHtonl(hostlong);
}

/* 0x8117e4ac */
SceUInt16 aossOsHtons(SceUInt16 hostshort)
{
	return sceNetHtons(hostshort);
}

/* 0x8117e4b6 */
SceUInt32 aossOsNtohl(SceUInt32 netlong)
{
	return sceNetNtohl(netlong);
}

/* 0x8117ee34 */
SceUInt16 aossOsNtohs(SceUInt16 netshort)
{
	return sceNetNtohs(netshort);
}

/* 0x8117e4c0 */
SceInt32 aossOsDisconnect(void)
{
	SceInt32 cid = -1;
	SceInt32 ret = -1;

	if (SceNetCtl_AC326DB7(aossNetCtlCbDisconnect, NULL, &cid) >= 0) {
		s_aossNetCtlEventDone = 0;
		if (SceNetCtl_DD96DA85() >= 0) {
			SceInt32 ok = 1;
			while (s_aossNetCtlEventDone == 0) {
				if (sceNetCtlCheckCallback() < 0) {
					ok = 0;
					break;
				}
				sceKernelDelayThread(100000);
			}
			if (ok)
				ret = 0;
		}
	}

	if (cid >= 0)
		SceNetCtl_229EAA64(cid);
	return ret;
}

/* 0x8117e54e */
SceInt32 aossOsScan(AossScanList **outList)
{
	SceInt32 cid = -1;
	SceInt32 eventErr;
	AossNetCtlBssInfo bss;
	AossScanList *list;
	SceInt32 ok = 0;

	list = (AossScanList *)s_aossMalloc(sizeof(AossScanList));
	sceClibMemset(list, 0, sizeof(AossScanList));

	if (SceNetCtl_AC326DB7(aossNetCtlCbScan, NULL, &cid) >= 0) {
		s_aossNetCtlEventDone = 0;
		if (SceNetCtl_6A56FC3A(NULL, 0, NULL) >= 0) {
			SceInt32 waitOk = 1;
			while (s_aossNetCtlEventDone == 0) {
				if (sceNetCtlCheckCallback() < 0) {
					waitOk = 0;
					break;
				}
				sceKernelDelayThread(100000);
				if (s_aossCancel == 1) {
					waitOk = 0;
					break;
				}
			}
			if (waitOk && SceNetCtl_300E8877(4, &eventErr) >= 0) {
				if (eventErr < 0) {
					ok = 1;
				} else {
					SceInt32 count = SceNetCtl_47980B9B();
					if (count == 0) {
						list->count = 0;
						ok = 1;
					} else if (count > 0) {
						SceInt32 i;
						ok = 1;
						for (i = 0; i < count; ++i) {
							if (SceNetCtl_92EB6B1A(i, &bss) < 0) {
								ok = 0;
								break;
							}
							sceClibMemcpy_safe(list->entries[i].ssid, bss.ssid, 32);
							list->entries[i].ssidLen = bss.ssidLen;
							sceClibMemcpy_safe(list->entries[i].bssid, bss.bssid, 6);
							list->entries[i].flags = 1;
						}
						if (ok)
							list->count = (SceUInt32)count;
					}
				}
			}
		}
	}

	if (ok) {
		*outList = list;
		if (cid >= 0)
			SceNetCtl_229EAA64(cid);
		return 0;
	}

	if (list != NULL)
		s_aossFree(list);
	*outList = NULL;
	if (cid >= 0)
		SceNetCtl_229EAA64(cid);
	return -1;
}

/* 0x8117e698 */
SceInt32 aossNetCtlConnectTemp(const AossNetCtlConfig *cfg)
{
	SceInt32 cid = -1;
	SceInt32 eventErr;
	SceInt32 ret = -1;

	if (SceNetCtl_AC326DB7(aossNetCtlCbConnect, NULL, &cid) >= 0) {
		s_aossNetCtlEventDone = 0;
		if (SceNetCtl_17FB44C4(cfg) >= 0) {
			SceInt32 waitOk = 1;
			while (s_aossNetCtlEventDone == 0) {
				if (sceNetCtlCheckCallback() < 0) {
					waitOk = 0;
					break;
				}
				sceKernelDelayThread(100000);
				if (s_aossCancel == 1) {
					waitOk = 0;
					break;
				}
			}
			if (waitOk && SceNetCtl_300E8877(2, &eventErr) >= 0)
				ret = (eventErr >= 0) ? 0 : -2;
		}
	}

	if (cid >= 0)
		SceNetCtl_229EAA64(cid);
	return ret;
}

/* 0x8117e764 */
SceInt32 aossOsConnectAp(const AossConnectReq *req, AossAssocInfo *outAssoc)
{
	SceInt32 cid = -1;
	SceInt32 discRet = -1;
	AossNetCtlConfig cfg;
	SceUInt8 infoBuf[64];
	SceUInt32 sec = 0;
	SceInt32 connRet;

	if (SceNetCtl_AC326DB7(aossNetCtlCbDisconnect, NULL, &cid) >= 0) {
		s_aossNetCtlEventDone = 0;
		if (SceNetCtl_DD96DA85() >= 0) {
			SceInt32 ok = 1;
			while (s_aossNetCtlEventDone == 0) {
				if (sceNetCtlCheckCallback() < 0) {
					ok = 0;
					break;
				}
				sceKernelDelayThread(100000);
			}
			if (ok)
				discRet = 0;
		}
	}

	if (cid >= 0)
		SceNetCtl_229EAA64(cid);

	if (discRet == -1)
		return -1;
	if (discRet == -2) {
		outAssoc->connected = 0;
		return 0;
	}
	if (discRet < 0)
		return -1;

	sceClibMemcpy_safe(&s_aossConnectReq, req, sizeof(s_aossConnectReq));
	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.mtu = 0;
	sceClibStrncpy(cfg.ssid, s_aossConnectReq.ssid, sizeof(cfg.ssid));
	cfg.ssid[s_aossConnectReq.ssidLen] = '\0';

	if (s_aossConnectReq.secType != 0) {
		if (s_aossConnectReq.secType > 1) {
			s_aossLastError = (SceInt32)0x80412224u;
			return -1;
		}
		if (s_aossConnectReq.keyLen == 5) {
			sceClibSnprintf(cfg.securityKey, sizeof(cfg.securityKey),
			                "%02x%02x%02x%02x%02x",
			                s_aossConnectReq.key[0],
			                s_aossConnectReq.key[1],
			                s_aossConnectReq.key[2],
			                s_aossConnectReq.key[3],
			                s_aossConnectReq.key[4]);
			sec = 1;
		} else if (s_aossConnectReq.keyLen == 13) {
			sceClibSnprintf(cfg.securityKey, sizeof(cfg.securityKey),
			                "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
			                s_aossConnectReq.key[0],
			                s_aossConnectReq.key[1],
			                s_aossConnectReq.key[2],
			                s_aossConnectReq.key[3],
			                s_aossConnectReq.key[4],
			                s_aossConnectReq.key[5],
			                s_aossConnectReq.key[6],
			                s_aossConnectReq.key[7],
			                s_aossConnectReq.key[8],
			                s_aossConnectReq.key[9],
			                s_aossConnectReq.key[10],
			                s_aossConnectReq.key[11],
			                s_aossConnectReq.key[12]);
			sec = 1;
		}
	}

	cfg.wifiSecurity = sec;
	sceClibStrncpy(cfg.ipAddress, "192.168.222.1", sizeof(cfg.ipAddress));
	sceClibStrncpy(cfg.netmask, "255.255.255.0", sizeof(cfg.netmask));
	cfg.ipConfig = 1;
	sceClibMemcpy_safe(&s_aossSavedConfig, &cfg, sizeof(cfg));

	connRet = aossNetCtlConnectTemp(&cfg);
	if (connRet == -1)
		return -1;
	if (connRet == -2) {
		outAssoc->connected = 0;
		return 0;
	}
	if (connRet < 0)
		return -1;

	if (SceNetCtl_C33D7374(7, infoBuf) < 0)
		return -1;
	sceClibMemcpy_safe(outAssoc->entry.ssid, infoBuf, 32);
	outAssoc->entry.ssidLen = sceClibStrnlen((const char *)infoBuf, 33);

	if (SceNetCtl_C33D7374(6, infoBuf) < 0)
		return -1;
	sceClibMemcpy_safe(outAssoc->entry.bssid, infoBuf, 6);

	if (SceNetCtl_C33D7374(11, infoBuf) < 0)
		return -1;
	outAssoc->entry.channel = *(SceUInt32 *)infoBuf;
	outAssoc->entry.flags = 1;
	outAssoc->connected = 1;
	return 0;
}

/* 0x8117ea04 */
SceInt32 aossOsDelayMs(SceInt32 ms)
{
	return sceKernelDelayThread((SceUInt)(1000 * ms));
}

/* 0x8117ea14 */
SceInt32 aossOsSetIpConfig(SceUInt32 ipAddr, SceUInt32 netmask, SceUInt32 gateway)
{
	SceInt32 cid = -1;
	SceInt32 discRet = -1;
	AossNetCtlConfig cfg;
	SceUInt32 netAddr;

	if (SceNetCtl_AC326DB7(aossNetCtlCbDisconnect, NULL, &cid) >= 0) {
		s_aossNetCtlEventDone = 0;
		if (SceNetCtl_DD96DA85() >= 0) {
			SceInt32 ok = 1;
			while (s_aossNetCtlEventDone == 0) {
				if (sceNetCtlCheckCallback() < 0) {
					ok = 0;
					break;
				}
				sceKernelDelayThread(100000);
			}
			if (ok)
				discRet = 0;
		}
	}

	if (cid >= 0)
		SceNetCtl_229EAA64(cid);

	if (discRet < 0)
		return -1;

	sceClibMemcpy_safe(&cfg, &s_aossSavedConfig, sizeof(cfg));

	netAddr = sceNetHtonl(ipAddr);
	if (sceNetInetNtop(SCE_NET_AF_INET, &netAddr, cfg.ipAddress, sizeof(cfg.ipAddress)) == NULL) {
		s_aossLastError = (SceInt32)0x80412225u;
		return -1;
	}
	netAddr = sceNetHtonl(netmask);
	if (sceNetInetNtop(SCE_NET_AF_INET, &netAddr, cfg.netmask, sizeof(cfg.netmask)) == NULL) {
		s_aossLastError = (SceInt32)0x80412225u;
		return -1;
	}
	netAddr = sceNetHtonl(gateway);
	if (sceNetInetNtop(SCE_NET_AF_INET, &netAddr, cfg.defaultRoute, sizeof(cfg.defaultRoute)) == NULL) {
		s_aossLastError = (SceInt32)0x80412225u;
		return -1;
	}

	sceClibMemcpy_safe(&s_aossSavedConfig, &cfg, sizeof(cfg));
	if (aossNetCtlConnectTemp(&cfg) < 0)
		return -1;
	return 0;
}

/* 0x8117eb7a */
SceInt32 aossOsNotifyState(SceUInt32 state)
{
	if (state == 0) {
		s_aossStatusCb(1);
	} else if (state == 1) {
		s_aossStatusCb(2);
	}
	return 0;
}

/* 0x8117eba6 */
SceInt32 aossNetCtlInit(AossStatusCallback statusCb, AossMallocFunc mallocFn,
                        AossFreeFunc freeFn, AossRandFunc randFn)
{
	s_aossStatusCb = statusCb;
	s_aossMalloc = mallocFn;
	s_aossFree = freeFn;
	s_aossRand = randFn;
	SceNetCtl_AB1462C5(2);
	SceNetCtl_AB1462C5(3);
	SceNetCtl_AB1462C5(4);
	s_aossCancel = 0;
	s_aossLastError = 0;
	return 0;
}

/* 0x8117ebfa */
SceInt32 aossNetCtlAbort(void)
{
	s_aossCancel = 1;
	if (s_aossSock >= 0)
		sceNetSocketAbort(s_aossSock, 3);
	return 0;
}

/* 0x8117ec20 */
SceInt32 aossNetCtlGetLastError(void)
{
	if (s_aossCancel == 1)
		return (SceInt32)0x80412222u;
	return s_aossLastError;
}

/* 0x8117ec42 */
static void aossNetCtlCbConnect(SceInt32 eventType, void *arg)
{
	(void)arg;
	if (eventType == 2)
		s_aossNetCtlEventDone = 1;
}

/* 0x8117ec54 */
static void aossNetCtlCbDisconnect(SceInt32 eventType, void *arg)
{
	(void)arg;
	if (eventType == 3)
		s_aossNetCtlEventDone = 1;
}

/* 0x8117ec66 */
static void aossNetCtlCbScan(SceInt32 eventType, void *arg)
{
	(void)arg;
	if (eventType == 4)
		s_aossNetCtlEventDone = 1;
}
