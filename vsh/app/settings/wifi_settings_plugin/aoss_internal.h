/*
 * SceSettings wifi_settings_plugin — AOSS static library internal interface
 * (0x8117e0b4..0x8117ec78 netctl wrapper + 0x81189798..0x8118bb90 core).
 */
#ifndef SETTINGS_WIFI_AOSS_INTERNAL_H
#define SETTINGS_WIFI_AOSS_INTERNAL_H

#include <scetypes.h>
#include <net.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*AossStatusCallback)(SceInt32 state);
typedef void *(*AossMallocFunc)(SceSize size);
typedef void (*AossFreeFunc)(void *ptr);
typedef SceInt32 (*AossRandFunc)(void);

typedef struct AossOutEntry {
	char ssid[33];
	char key[65];
} AossOutEntry;

typedef struct AossOutResult {
	AossOutEntry wep64;
	AossOutEntry wep128;
	AossOutEntry wpaTkip;
	AossOutEntry wpaAes;
} AossOutResult; /* 0x188 bytes */

#pragma pack(push, 1)
typedef struct AossResultData {
	SceUInt8 wep64Key[4][6];    /* +0x000 (0x117) */
	char wep64Ssid[33];         /* +0x018 (0x12F) */
	SceUInt8 wep128Key[4][14];  /* +0x039 (0x150) */
	char wep128Ssid[33];        /* +0x071 (0x188) */
	char wpaTkipKey[64];        /* +0x092 (0x1A9) */
	char wpaTkipSsid[33];       /* +0x0D2 (0x1E9) */
	char wpaAesKey[64];         /* +0x0F3 (0x20A) */
	char wpaAesSsid[33];        /* +0x133 (0x24A) */
} AossResultData; /* 0x154 bytes */

typedef struct AossParam {
	SceUInt16 secMask;          /* +0x000 */
	SceUInt8 deviceType;        /* +0x002 */
	SceUInt8 reservedHeader;    /* +0x003 */
	SceUInt16 deviceNameLen;    /* +0x004 */
	char deviceName[256];       /* +0x006 */
	SceInt16 scanRetries;       /* +0x106 */
	SceInt16 scanIntervalMs;    /* +0x108 */
	SceInt16 protoRetries;      /* +0x10A */
	SceInt16 protoIntervalMs;   /* +0x10C */
	SceInt16 recvTimeoutMs;     /* +0x10E */
	SceUInt8 macAddr[6];        /* +0x110 */
	SceUInt8 errCode;           /* +0x116 */
	AossResultData result;      /* +0x117 */
	SceUInt8 reservedTail;      /* +0x26B */
} AossParam; /* 0x26C bytes */
#pragma pack(pop)

typedef struct AossBssEntry {
	SceUInt32 ssidLen;          /* +0x00 */
	char ssid[32];              /* +0x04 */
	SceUInt32 channel;          /* +0x24 */
	SceUInt32 reserved[2];      /* +0x28 */
	SceUInt8 bssid[6];          /* +0x30 */
	SceUInt8 reservedBss[26];   /* +0x36 */
	SceUInt32 flags;            /* +0x50 */
} AossBssEntry; /* 0x54 bytes */

typedef struct AossScanList {
	SceUInt32 count;            /* +0x00 */
	AossBssEntry entries[16];   /* +0x04 */
} AossScanList; /* 0x544 bytes */

typedef struct AossAssocInfo {
	SceUInt32 connected;        /* +0x00 */
	AossBssEntry entry;         /* +0x04 */
} AossAssocInfo; /* 0x58 bytes */

typedef struct AossConnectReq {
	SceUInt32 ssidLen;          /* +0x00 */
	char ssid[32];              /* +0x04 */
	SceUInt32 secType;          /* +0x24 */
	SceUInt32 keyLen;           /* +0x28 */
	SceUInt8 key[16];           /* +0x2C */
} AossConnectReq; /* 0x3C bytes */

/* Public Vita wrapper entry points (aoss_netctl.c) */
SceInt32 aossNetCtlStart(AossStatusCallback statusCb, AossMallocFunc mallocFn,
                         AossFreeFunc freeFn, AossRandFunc randFn,
                         AossOutResult *outResult);
SceInt32 aossNetCtlCancel(void);

/* Platform glue called by aoss_core.c (implemented in aoss_netctl.c) */
void *aossOsMalloc(SceSize size);
void aossOsFree(void *ptr);
SceInt32 aossOsMemcmp(const void *lhs, const void *rhs, SceSize n);
void *aossOsMemcpy(void *dst, const void *src, SceSize n);
void *aossOsMemset(void *dst, SceInt32 c, SceSize n);
SceInt32 aossOsRand(void);
SceSize aossOsStrnlen(const char *str, SceSize maxLen);
SceInt32 aossOsBind(SceInt32 sock, const SceNetSockaddr *addr, SceUInt32 addrLen);
SceInt32 aossOsRecvfrom(SceInt32 sock, void *buf, SceUInt32 len, SceInt32 flags,
                        SceNetSockaddr *from, SceUInt32 *fromLen);
SceInt32 aossOsSendto(SceInt32 sock, const void *buf, SceUInt32 len, SceInt32 flags,
                      const SceNetSockaddr *to, SceUInt32 toLen);
SceInt32 aossOsSocket(const char *name, SceInt32 domain, SceInt32 type, SceInt32 protocol);
SceInt32 aossOsSocketClose(SceInt32 sock);
SceInt32 aossOsSetsockopt(SceInt32 sock, SceInt32 level, SceInt32 optname,
                          const void *optval, SceUInt32 optlen);
SceInt32 aossOsEpollCreate(const char *name, SceInt32 flags);
SceInt32 aossOsEpollControl(SceInt32 eid, SceInt32 op, SceInt32 id, SceNetEpollEvent *ev);
SceInt32 aossOsEpollWait(SceInt32 eid, SceNetEpollEvent *events, SceInt32 maxEvents, SceInt32 timeout);
SceInt32 aossOsEpollDestroy(SceInt32 eid);
SceUInt32 aossOsHtonl(SceUInt32 hostlong);
SceUInt16 aossOsHtons(SceUInt16 hostshort);
SceUInt32 aossOsNtohl(SceUInt32 netlong);
SceUInt16 aossOsNtohs(SceUInt16 netshort);
SceInt32 aossOsDisconnect(void);
SceInt32 aossOsScan(AossScanList **outList);
SceInt32 aossOsConnectAp(const AossConnectReq *req, AossAssocInfo *outAssoc);
SceInt32 aossOsDelayMs(SceInt32 ms);
SceInt32 aossOsSetIpConfig(SceUInt32 ipAddr, SceUInt32 netmask, SceUInt32 gateway);
SceInt32 aossOsNotifyState(SceUInt32 state);

/* Core entry points (aoss_core.c) */
SceInt32 aossCoreExecute(AossParam *param);
SceUInt32 aossCoreGetVersion(void);

#ifdef __cplusplus
}
#endif

#endif /* SETTINGS_WIFI_AOSS_INTERNAL_H */
