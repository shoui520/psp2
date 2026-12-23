/*
 * SceSettings wifi_settings_plugin — NEC Rakuraku WLAN Start core protocol
 * (0x8118bb9c..0x8118c46c + 0x8118d9ac..0x8118f4ec CEX).
 */
#include "rakuraku_internal.h"
#include "aoss_internal.h"
#include "wifi_settings_internal.h"
#include <stddef.h>

typedef struct RakurakuScanEntry {
	SceUInt32 ssidLen;          /* +0x00 */
	char ssid[36];              /* +0x04 */
	SceUInt8 bssid[8];          /* +0x28 */
	SceUInt32 secFlag;          /* +0x30 */
} RakurakuScanEntry; /* 0x34 = 52 bytes */

typedef struct RakurakuScanTable {
	SceUInt32 count;            /* +0x00 */
	RakurakuScanEntry entries[1]; /* +0x04 */
} RakurakuScanTable;

typedef struct RakurakuNetCtlBss {
	SceUInt8 header[0x10];      /* +0x00 */
	SceUInt8 bssid[6];          /* +0x10 */
	SceUInt8 bssidAlign[2];     /* +0x16 */
	char ssid[36];              /* +0x18 */
	SceUInt8 reserved[4];       /* +0x3C */
	SceUInt32 secFlag;          /* +0x40 */
	SceUInt8 tail[0x1C];        /* +0x44..0x5F */
} RakurakuNetCtlBss; /* 0x60 = 96 bytes */

typedef struct RakurakuSecMapEntry {
	SceUInt32 flagBit;
	SceUInt32 wireId;
	SceUInt32 secType;
} RakurakuSecMapEntry;

typedef struct RakurakuWepKeySlot {
	SceUInt32 keyFormat;        /* +0x00 */
	SceUInt32 keyLenType;       /* +0x04 */
	char key[32];               /* +0x08 */
} RakurakuWepKeySlot; /* 0x28 = 40 bytes */

typedef struct RakurakuParsedProfile {
	SceUInt8 header[0x100];     /* +0x000 */
	char ssid[36];              /* +0x100 (0x812E12B8) */
	SceUInt32 authReserved[2];  /* +0x124 */
	SceUInt32 secType;          /* +0x12C (0x812E12E4) */
	SceUInt32 wepKeyIndex;      /* +0x130 (0x812E12E8) */
	SceUInt8 wepReserved[0x28]; /* +0x134 */
	RakurakuWepKeySlot wep[4];  /* +0x15C (0x812E1314..0x812E13B3) */
	char wpaKey[72];            /* +0x1FC (0x812E13B4) */
} RakurakuParsedProfile; /* 0x244 bytes */

#pragma pack(push, 1)
typedef struct RakurakuWireHeader {
	SceUInt16 msgType;          /* +0x00 */
	SceUInt16 bodyLen;          /* +0x02 */
	SceUInt16 reserved;         /* +0x04 */
} RakurakuWireHeader; /* 6 bytes */

typedef struct RakurakuInnerHeader {
	SceUInt16 tlvLen;           /* +0x00 */
	SceUInt16 reserved[3];      /* +0x02..0x07 */
} RakurakuInnerHeader; /* 8 bytes */

typedef struct RakurakuTlv {
	SceUInt16 type;             /* +0x00 */
	SceUInt16 len;              /* +0x02 */
	SceUInt8 value[4];          /* +0x04 */
} RakurakuTlv;
#pragma pack(pop)

static SceUID s_rakurakuThid = 0;
static SceInt32 s_rakurakuCbRegistered = 0;
RakurakuMallocFunc g_rakurakuMalloc = NULL;
RakurakuFreeFunc g_rakurakuFree = NULL;
static SceInt32 s_rakurakuState = 0;
static SceInt32 s_rakurakuDeadlineMs = -1;
static SceInt32 s_rakurakuError = 0;
static SceInt32 s_rakurakuMaxScan = 14;
static SceInt32 s_rakurakuCancel = 0;
static SceInt32 s_rakurakuScanDone = 0;
static SceInt32 s_rakurakuNetState = 0;
static SceInt32 s_rakurakuCbId = -1;
static const char s_rakurakuHiddenSsid[] = "******";

static const RakurakuSecMapEntry s_rakurakuSecTable[] = {
	{ 0x01, 0, 0 },
	{ 0x02, 1, 1 },
	{ 0x04, 2, 1 },
	{ 0x08, 3, 1 },
	{ 0x10, 4, 2 },
	{ 0x20, 5, 3 },
	{ 0x40, 6, 4 },
	{ 0x80, 7, 5 },
	{ 0x00, 0, 0 }
};

static SceInt32 s_rakurakuTxLen = 0;
static SceInt32 s_rakurakuInnerLen = 0;
static SceUInt8 s_rakurakuAckFlag = 0;
static SceInt32 s_rakurakuUseV2 = 0;
static SceUInt64 s_rakurakuStartTimeUs = 0;

static RakurakuCoreResult s_rakurakuResult;
static SceInt32 s_rakurakuSecMask = 0;
static char s_rakurakuTargetSsid[36];
static SceUInt8 s_rakurakuTargetBssid[8];
static SceInt32 s_rakurakuFsmState = 0;
static SceUInt8 s_rakurakuWireBuf[2048];
static SceUInt8 s_rakurakuInnerBuf[2048];
static RakurakuParsedProfile s_rakurakuProfile;
static SceUInt8 s_rakurakuLocalMac[12];
static SceUInt8 s_rakurakuKek[16];
static SceUInt8 s_rakurakuSessionKey[24];

extern "C" {

static SceUInt32 rakurakuElapsedMs(void)
{
	if (s_rakurakuStartTimeUs == 0)
		s_rakurakuStartTimeUs = (SceUInt64)rakurakuOsGetSystemTime();
	return (SceUInt32)(((SceUInt64)rakurakuOsGetSystemTime() - s_rakurakuStartTimeUs) / 1000ULL);
}

SceInt32 rakurakuThreadEntry(SceSize args, void *argp);
void rakurakuNetCtlCallback(SceInt32 eventType, void *arg);
SceInt32 rakurakuFindApInScan(const RakurakuScanTable *cur, const RakurakuScanTable *prev, SceUInt32 *outIdx);
SceInt32 rakurakuScanLoop(void);
SceInt32 rakurakuUnpackFrame(const SceUInt8 *frame, SceInt32 expectedType, SceUInt8 *outBuf, const SceUInt8 *key);
SceInt32 rakurakuStoreResult(void);
SceInt32 rakurakuStateMachine(void);

/* 0x8118bb9c */
SceInt32 rakurakuCoreStart(SceInt32 prio, SceInt32 maxScanCount,
                           RakurakuMallocFunc allocFn, RakurakuFreeFunc freeFn,
                           const char *threadName, SceUInt32 stackSize, SceInt32 secMask)
{
	SceInt32 regRet;
	SceUID thid;

	(void)threadName;
	s_rakurakuMaxScan = maxScanCount;
	s_rakurakuState = 7;
	g_rakurakuMalloc = allocFn;
	g_rakurakuFree = freeFn;
	s_rakurakuSecMask = secMask;
	s_rakurakuCbId = -1;

	regRet = wifiNetCtlInetRegisterCallback(rakurakuNetCtlCallback, NULL, &s_rakurakuCbId);
	if (regRet == 0)
		regRet = 1;
	s_rakurakuCbRegistered = regRet;
	if (regRet < 0) {
		s_rakurakuError = -2;
		return -2;
	}

	s_rakurakuState = 1;
	s_rakurakuDeadlineMs = (SceInt32)(rakurakuElapsedMs() + 60000u);
	s_rakurakuCancel = 0;
	aossOsMemset(&s_rakurakuResult, 0, sizeof(s_rakurakuResult));

	if (stackSize == 0)
		stackSize = 4096;

	thid = rakurakuOsCreateThread("rakuraku", rakurakuThreadEntry, prio, stackSize, 0, 0x70000, NULL);
	s_rakurakuThid = thid;
	if (thid < 0) {
		s_rakurakuError = -9;
		return -9;
	}

	if (rakurakuOsStartThread(thid, 0, NULL) < 0) {
		s_rakurakuError = -9;
		return -9;
	}

	return 1;
}

/* 0x8118bd2c */
SceInt32 rakurakuCoreStop(void)
{
	SceInt32 ret = 1;

	if (s_rakurakuThid > 0) {
		s_rakurakuCancel = 1;
		while ((SceUInt32)s_rakurakuState <= 4)
			rakurakuOsDelayThread(100000);
		rakurakuOsDelayThread(500000);
		if (rakurakuOsWaitThreadEnd(s_rakurakuThid, NULL) != 0)
			ret = -9;
		s_rakurakuThid = 0;
	}

	if (s_rakurakuCbRegistered > 0) {
		if (s_rakurakuCbId >= 0) {
			SceInt32 unreg = wifiNetCtlInetUnregisterCallback(s_rakurakuCbId);
			if (unreg == 0)
				s_rakurakuCbId = -1;
			if (unreg < 0)
				ret = -2;
		}
		s_rakurakuCbRegistered = 0;
	}

	return ret;
}

/* 0x8118bde8 */
SceInt32 rakurakuCoreGetStatus(RakurakuStatusInfo *outInfo)
{
	outInfo->state = s_rakurakuState;
	if (s_rakurakuDeadlineMs == -1) {
		outInfo->remainMs = -1;
	} else {
		outInfo->remainMs = s_rakurakuDeadlineMs - (SceInt32)rakurakuElapsedMs();
	}
	outInfo->errCode = s_rakurakuError;
	return 1;
}

/* 0x8118be74 */
SceInt32 rakurakuCoreGetResult(RakurakuCoreResult *outResult)
{
	aossOsMemcpy(outResult, &s_rakurakuResult, sizeof(*outResult));
	return 1;
}

/* 0x8118be88 */
SceInt32 rakurakuCoreGetVersion(void)
{
	return 256;
}

/* 0x8118be90 */
void rakurakuNetCtlCallback(SceInt32 eventType, void *arg)
{
	SceInt32 errCode = 0;
	(void)arg;

	if (eventType == 2) {
		wifiNetCtlInetGetResult(eventType, &errCode);
		s_rakurakuNetState = (errCode == 0) ? 3 : 0;
	} else if (eventType == 3) {
		s_rakurakuNetState = 0;
	} else if (eventType == 4) {
		wifiNetCtlInetGetResult(eventType, &errCode);
		s_rakurakuNetState = 0;
		s_rakurakuScanDone = (errCode == 0) ? 1 : 0;
	}
}

/* 0x8118befc */
SceInt32 rakurakuFindApInScan(const RakurakuScanTable *cur, const RakurakuScanTable *prev, SceUInt32 *outIdx)
{
	char ssidBuf[34];
	char hiddenBuf[34];
	SceInt32 found = 0;
	SceUInt32 idx = 0;
	SceUInt32 i;

	for (idx = 0; idx < cur->count; ++idx) {
		const RakurakuScanEntry *ce = &cur->entries[idx];
		aossOsMemset(ssidBuf, 0, sizeof(ssidBuf));
		aossOsMemcpy(ssidBuf, ce->ssid, 33);
		ssidBuf[ce->ssidLen] = '\0';

		for (i = 0; i < prev->count; ++i) {
			const RakurakuScanEntry *pe = &prev->entries[i];
			if (ce->ssidLen == 0 || ce->ssidLen > 33)
				break;
			if (ce->ssidLen == 1 && (ce->ssid[0] == '\0' || ce->ssid[0] == ' '))
				break;
			if (ce->ssid[0] == '\0')
				break;
			if (ce->ssidLen == pe->ssidLen) {
				SceSize len = aossOsStrnlen(ssidBuf, sizeof(ssidBuf));
				if (aossOsMemcmp(ssidBuf, pe->ssid, len) == 0 &&
				    aossOsMemcmp(ce->bssid, pe->bssid, 6) == 0) {
					if (ce->secFlag != pe->secFlag && ce->secFlag == 0) {
						found = 1;
						break;
					}
				}
			}
		}
		if (found)
			break;
	}

	if (!found) {
		SceInt32 hadHidden = 0;
		aossOsMemset(hiddenBuf, 0, sizeof(hiddenBuf));
		for (i = 0; i < prev->count; ++i) {
			const RakurakuScanEntry *pe = &prev->entries[i];
			aossOsMemcpy(hiddenBuf, pe->ssid, 33);
			hiddenBuf[pe->ssidLen] = '\0';
			if (aossOsMemcmp(hiddenBuf, s_rakurakuHiddenSsid, aossOsStrnlen(s_rakurakuHiddenSsid, 34)) == 0 &&
			    pe->secFlag == 0) {
				hadHidden = 1;
				break;
			}
		}
		for (idx = 0; idx < cur->count; ++idx) {
			const RakurakuScanEntry *ce = &cur->entries[idx];
			aossOsMemcpy(hiddenBuf, ce->ssid, 33);
			hiddenBuf[ce->ssidLen] = '\0';
			if (aossOsStrnlen(hiddenBuf, 34) == aossOsStrnlen(s_rakurakuHiddenSsid, 34) &&
			    aossOsMemcmp(hiddenBuf, s_rakurakuHiddenSsid, aossOsStrnlen(s_rakurakuHiddenSsid, 34)) == 0 &&
			    ce->secFlag == 0) {
				if (!hadHidden)
					found = 1;
				break;
			}
		}
	}

	if (found) {
		*outIdx = idx;
		return 1;
	}
	return 0;
}

/* 0x8118c0dc */
SceInt32 rakurakuScanLoop(void)
{
	SceUInt32 matchIdx = 0;
	SceInt32 ret = -1;
	SceInt32 maxCap;
	SceSize bufSize;
	RakurakuScanTable *curTable;
	RakurakuScanTable *prevTable = NULL;
	SceInt32 iter = 0;

	rakurakuOsDelayThread(500000);
	maxCap = (s_rakurakuMaxScan != 0) ? s_rakurakuMaxScan : 16;
	bufSize = (SceSize)(sizeof(RakurakuScanEntry) * maxCap + 56);

	curTable = (RakurakuScanTable *)g_rakurakuMalloc(bufSize);
	if (curTable != NULL)
		aossOsMemset(curTable, 0, bufSize);
	if (curTable == NULL)
		return -1;

	prevTable = (RakurakuScanTable *)g_rakurakuMalloc(bufSize);
	if (prevTable != NULL)
		aossOsMemset(prevTable, 0, bufSize);
	if (prevTable == NULL) {
		g_rakurakuFree(curTable);
		return -1;
	}

	SceInt32 failed = 0;

	while (iter < 100) {
		SceInt32 waitIdx;
		SceInt32 bssCount;

		if (s_rakurakuCancel != 0)
			break;
		if (rakurakuElapsedMs() >= (SceUInt32)s_rakurakuDeadlineMs)
			break;

		s_rakurakuScanDone = 0;
		if (rakurakuOsScanStart(NULL, 0) != 0) {
			ret = -2;
			failed = 1;
			break;
		}

		s_rakurakuNetState = 1;
		for (waitIdx = 0; waitIdx < 100; ++waitIdx) {
			rakurakuOsDelayThread(500000);
			if (s_rakurakuNetState == 0)
				break;
		}
		if (waitIdx >= 100) {
			s_rakurakuNetState = 0;
			ret = -2;
			failed = 1;
			break;
		}

		if (s_rakurakuScanDone != 0) {
			s_rakurakuState = 2;
			bssCount = wifiNetCtlScanGetInfo(NULL);
			if (bssCount < 0) {
				ret = -2;
				failed = 1;
				break;
			}
			if (bssCount > maxCap) {
				SceSize oldSize = bufSize;
				RakurakuScanTable *newCur;
				RakurakuScanTable *newPrev;

				maxCap = bssCount;
				bufSize = (SceSize)(sizeof(RakurakuScanEntry) * bssCount + 56);
				newCur = (RakurakuScanTable *)g_rakurakuMalloc(bufSize);
				if (newCur != NULL) {
					aossOsMemset(newCur, 0, bufSize);
					aossOsMemcpy(newCur, curTable, oldSize);
				}
				g_rakurakuFree(curTable);
				curTable = newCur;
				if (curTable == NULL) {
					failed = 1;
					break;
				}

				newPrev = (RakurakuScanTable *)g_rakurakuMalloc(bufSize);
				if (newPrev != NULL) {
					aossOsMemset(newPrev, 0, bufSize);
					aossOsMemcpy(newPrev, prevTable, oldSize);
				}
				g_rakurakuFree(prevTable);
				prevTable = newPrev;
				if (prevTable == NULL) {
					failed = 1;
					break;
				}
			}

			{
				SceInt32 i;
				for (i = 0; i < bssCount; ++i) {
					RakurakuNetCtlBss bss;
					SceSize len;

					aossOsMemset(&bss, 0, sizeof(bss));
					if (wifiNetCtlScanGetBssInfo(i, &bss) < 0) {
						ret = -2;
						failed = 1;
						break;
					}
					aossOsMemcpy(curTable->entries[i].ssid, bss.ssid, 33);
					len = aossOsStrnlen(bss.ssid, 33);
					curTable->entries[i].ssidLen = (SceUInt32)len;
					curTable->entries[i].ssid[len] = '\0';
					curTable->entries[i].secFlag = bss.secFlag;
					aossOsMemcpy(curTable->entries[i].bssid, bss.bssid, 6);
				}
				if (failed)
					break;
				curTable->count = (SceUInt32)bssCount;
			}

			if (rakurakuFindApInScan(curTable, prevTable, &matchIdx) != 0) {
				rakurakuOsStrncpy(s_rakurakuTargetSsid, curTable->entries[matchIdx].ssid, 34);
				aossOsMemcpy(s_rakurakuTargetBssid, curTable->entries[matchIdx].bssid, 6);
				break;
			}
			aossOsMemcpy(prevTable, curTable, bufSize);
		}
		++iter;
	}

	if (!failed) {
		if (iter >= 100 || rakurakuElapsedMs() > (SceUInt32)s_rakurakuDeadlineMs)
			ret = -3;
		else if (s_rakurakuCancel != 0)
			ret = -8;
		else
			ret = 1;
	}

	if (curTable != NULL)
		g_rakurakuFree(curTable);
	if (prevTable != NULL)
		g_rakurakuFree(prevTable);
	return ret;
}

/* 0x8118d9ac */
SceInt32 rakurakuUnpackFrame(const SceUInt8 *frame, SceInt32 expectedType,
                             SceUInt8 *outBuf, const SceUInt8 *key)
{
	const RakurakuWireHeader *hdr = (const RakurakuWireHeader *)frame;
	SceUInt16 msgType = aossOsNtohs(hdr->msgType);
	SceUInt16 bodyLen = aossOsNtohs(hdr->bodyLen);
	const SceUInt8 *body = frame + sizeof(RakurakuWireHeader);
	const SceUInt8 *end = body + bodyLen;
	const SceUInt8 *p;
	SceUInt16 sum = 0;
	SceUInt16 wireSum;

	wireSum = aossOsNtohs(*(const SceUInt16 *)end);
	for (p = frame; p < end; ++p)
		sum = (SceUInt16)(sum + *p);

	if (sum != wireSum || body == NULL)
		return 0;
	if (expectedType != (SceInt32)msgType)
		return 0;

	if (key != NULL) {
		rakurakuAesKeyUnwrap(body, bodyLen, key, 16, outBuf);
		return (SceInt32)bodyLen - 8;
	}
	aossOsMemcpy(outBuf, body, bodyLen);
	return (SceInt32)bodyLen;
}

/* 0x8118da58 */
SceInt32 rakurakuStoreResult(void)
{
	SceInt32 ret = 1;

	rakurakuOsStrncpy(s_rakurakuResult.ssid, s_rakurakuProfile.ssid, 34);
	switch (s_rakurakuProfile.secType) {
	case 0:
		s_rakurakuResult.secType = 0;
		break;
	case 1:
		if (s_rakurakuProfile.wepKeyIndex == 1) {
			const char *wep = s_rakurakuProfile.wep[0].key;
			switch (aossOsStrnlen(wep, 32)) {
			case 5:
				s_rakurakuResult.secType = 1;
				aossOsMemcpy(s_rakurakuResult.wepKey, wep, 5);
				break;
			case 13:
				s_rakurakuResult.secType = 1;
				aossOsMemcpy(s_rakurakuResult.wepKey, wep, 13);
				break;
			case 16:
				s_rakurakuResult.secType = 1;
				aossOsMemcpy(s_rakurakuResult.wepKey, wep, 16);
				break;
			case 10:
			case 26:
			case 32:
				s_rakurakuResult.secType = 1;
				rakurakuOsStrncpy(s_rakurakuResult.wepKey, wep, 65);
				break;
			default:
				ret = -7;
				break;
			}
		} else {
			ret = -7;
		}
		break;
	case 2:
	case 3:
	case 4:
	case 5:
		s_rakurakuResult.secType = (SceInt32)s_rakurakuProfile.secType;
		aossOsMemcpy(s_rakurakuResult.wpaKey, s_rakurakuProfile.wpaKey, 65);
		break;
	default:
		ret = -7;
		break;
	}
	return ret;
}

static inline void rakurakuFormatMacHex(const SceUInt8 *mac, char *outStr)
{
	SceInt32 i;
	char *dst = outStr;
	for (i = 0; i < 6; ++i) {
		SceUInt8 hi = (SceUInt8)(mac[i] >> 4);
		SceUInt8 lo = (SceUInt8)(mac[i] & 0x0Fu);
		*dst++ = (char)((hi > 9) ? (hi + 55) : (hi + 48));
		*dst++ = (char)((lo > 9) ? (lo + 55) : (lo + 48));
		if (i < 5)
			*dst++ = ':';
	}
	*dst = '\0';
}

static inline void rakurakuAppendTlv(SceUInt8 **cursor, SceUInt16 type, const void *data, SceUInt16 dataLen)
{
	RakurakuTlv *tlv = (RakurakuTlv *)(*cursor);
	SceUInt32 paddedTotal = ((SceUInt32)dataLen + 11u) & ~7u;

	aossOsMemset(tlv, 0, 4);
	tlv->type = aossOsHtons(type);
	tlv->len = aossOsHtons(dataLen);
	aossOsMemset(tlv->value, 0, paddedTotal - 4);
	aossOsMemcpy(tlv->value, data, dataLen);
	*cursor += paddedTotal;
}

static inline SceInt32 rakurakuSendFrame(SceInt32 sock, SceUInt16 msgType, SceUInt16 innerPayloadLen, const SceUInt8 *key)
{
	RakurakuInnerHeader *innerHdr = (RakurakuInnerHeader *)s_rakurakuInnerBuf;
	RakurakuWireHeader *wireHdr = (RakurakuWireHeader *)s_rakurakuWireBuf;
	SceUInt8 *wireBody = s_rakurakuWireBuf + sizeof(RakurakuWireHeader);
	SceUInt16 bodyLen;
	SceUInt16 sum = 0;
	SceUInt32 i;
	SceNetSockaddrIn sa;

	aossOsMemset(innerHdr, 0, sizeof(*innerHdr));
	innerHdr->tlvLen = aossOsHtons(innerPayloadLen);

	if (key != NULL) {
		SceUInt32 plainLen = (SceUInt32)innerPayloadLen + sizeof(RakurakuInnerHeader);
		rakurakuAesKeyWrap(s_rakurakuInnerBuf, plainLen, key, 16, wireBody);
		bodyLen = (SceUInt16)(plainLen + 8u);
	} else {
		bodyLen = (SceUInt16)(innerPayloadLen + sizeof(RakurakuInnerHeader));
		aossOsMemcpy(wireBody, s_rakurakuInnerBuf, bodyLen);
	}

	aossOsMemset(wireHdr, 0, sizeof(*wireHdr));
	wireHdr->msgType = aossOsHtons(msgType);
	wireHdr->bodyLen = aossOsHtons(bodyLen);

	for (i = 0; i < (SceUInt32)bodyLen + sizeof(RakurakuWireHeader); ++i)
		sum = (SceUInt16)(sum + s_rakurakuWireBuf[i]);

	*(SceUInt16 *)(wireBody + bodyLen) = aossOsHtons(sum);
	s_rakurakuTxLen = (SceInt32)(bodyLen + sizeof(RakurakuWireHeader) + 2u);

	aossOsMemset(&sa, 0, sizeof(sa));
	sa.sin_len = sizeof(sa);
	sa.sin_family = SCE_NET_AF_INET;
	sa.sin_port = aossOsHtons(58881);
	sa.sin_addr.s_addr = 0xFFFFFFFFu;
	return aossOsSendto(sock, s_rakurakuWireBuf, (SceUInt32)s_rakurakuTxLen, 0,
	                    (const SceNetSockaddr *)&sa, sizeof(sa));
}

/* 0x8118dc34 */
SceInt32 rakurakuStateMachine(void)
{
	SceInt32 sock = -1;
	SceInt32 result = -5;
	SceInt32 rcvTimeoutUs = 100000;
	SceInt32 retryCount = 0;
	SceInt32 finished = 0;
	SceInt32 noDelay = 1;
	SceUInt32 lastSendMs = 0;

	s_rakurakuFsmState = 1;

	while (s_rakurakuCancel == 0 && !finished) {
		if (!noDelay)
			rakurakuOsDelayThread(100000);
		noDelay = 0;

		switch (s_rakurakuFsmState) {
		case 1:
			result = rakurakuScanLoop();
			if (result == 1) {
				s_rakurakuState = 3;
				noDelay = 1;
				s_rakurakuFsmState = 2;
			} else {
				finished = 1;
			}
			break;

		case 2: {
			WifiNetActiveConfig cfg;
			SceUInt8 mac[6];
			SceUInt8 infoBuf[64];
			SceInt32 connRes = -2;
			SceUInt32 oct3 = 0;
			SceUInt32 oct4;
			SceInt32 i;

			aossOsMemset(&cfg, 0, sizeof(cfg));
			cfg.configId = sizeof(cfg);
			aossOsMemset(mac, 0, sizeof(mac));
			rakurakuOsStrncpy(cfg.ssid, s_rakurakuTargetSsid, sizeof(cfg.ssid));
			cfg.wifiSecurity = 0;
			cfg.ipConfig = 1;

			if (wifiNetCtlInetGetInfo(3, infoBuf) == 0)
				aossOsMemcpy(mac, infoBuf, 6);

			for (i = 0; i < 6; ++i)
				oct3 ^= mac[i];
			if (oct3 == 0 || oct3 == 255)
				oct3 = 128;
			else if (oct3 < 100)
				oct3 = (SceUInt8)(oct3 + 100);

			rakurakuOsStrncpy(cfg.ipAddress, "169.254.", sizeof(cfg.ipAddress));
			cfg.ipAddress[8] = (char)(oct3 / 100 + '0');
			cfg.ipAddress[9] = (char)((oct3 / 10) % 10 + '0');
			cfg.ipAddress[10] = (char)(oct3 % 10 + '0');
			cfg.ipAddress[11] = '.';

			oct4 = (SceUInt8)rakurakuOsGetSystemTime();
			if (oct4 < 100)
				oct4 = (SceUInt8)(oct4 + 100);
			cfg.ipAddress[12] = (char)(oct4 / 100 + '0');
			cfg.ipAddress[13] = (char)((oct4 / 10) % 10 + '0');
			cfg.ipAddress[14] = (char)(oct4 % 10 + '0');
			cfg.ipAddress[15] = '\0';

			rakurakuOsStrncpy(cfg.netmask, "255.255.0.0", sizeof(cfg.netmask));
			rakurakuOsStrncpy(cfg.defaultRoute, "169.254.1.1", sizeof(cfg.defaultRoute));
			rakurakuOsStrncpy(cfg.primaryDns, "169.254.1.1", sizeof(cfg.primaryDns));
			rakurakuOsStrncpy(cfg.secondaryDns, "169.254.1.1", sizeof(cfg.secondaryDns));

			s_rakurakuNetState = 0;
			if (wifiNetCtlInetConnectByTempConfig(&cfg) == 0) {
				s_rakurakuNetState = 2;
				while (s_rakurakuCancel == 0) {
					rakurakuOsDelayThread(500000);
					if (rakurakuElapsedMs() >= (SceUInt32)s_rakurakuDeadlineMs) {
						connRes = -3;
						break;
					}
					if (s_rakurakuNetState == 3) {
						connRes = 1;
						break;
					}
					if (s_rakurakuNetState == 0)
						break;
				}
				if (s_rakurakuCancel != 0)
					connRes = -8;
			}
			result = connRes;
			if (connRes == 1) {
				s_rakurakuFsmState = 3;
				noDelay = 1;
			} else {
				finished = 1;
			}
			break;
		}

		case 3: {
			SceNetSockaddrIn sa;
			SceInt32 optOn = 1;

			sock = rakurakuOsSocket("rakuraku", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
			if (sock < 0) {
				result = -2;
				finished = 1;
				break;
			}
			aossOsMemset(&sa, 0, sizeof(sa));
			sa.sin_len = sizeof(sa);
			sa.sin_family = SCE_NET_AF_INET;
			sa.sin_port = aossOsHtons(58881);
			sa.sin_addr.s_addr = 0;
			if (aossOsBind(sock, (const SceNetSockaddr *)&sa, sizeof(sa)) < 0 ||
			    rakurakuOsSetsockopt(sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &rcvTimeoutUs, 4) < 0) {
				result = -2;
				finished = 1;
				break;
			}
			if (rakurakuOsSetsockopt(sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &optOn, 4) < 0 ||
			    rakurakuOsSetsockopt(sock, SCE_NET_SOL_SOCKET, 0x0800, &optOn, 4) < 0) {
				rakurakuOsSocketClose(sock);
				sock = -1;
				result = -2;
				finished = 1;
				break;
			}
			s_rakurakuFsmState = 4;
			noDelay = 1;
			break;
		}

		case 4: {
			SceUInt8 peerMac[6];
			SceUInt8 myMac[6];
			SceUInt8 infoBuf[64];
			char myMacStr[24];
			char peerMacStr[24];
			SceNetSockaddr fromAddr;
			SceUInt32 fromLen = sizeof(fromAddr);

			if (rakurakuElapsedMs() >= (SceUInt32)s_rakurakuDeadlineMs) {
				rakurakuOsSocketClose(sock);
				sock = -1;
				finished = 1;
				result = -3;
				break;
			}

			aossOsMemcpy(s_rakurakuKek + 12, "WARP", 4);
			aossOsMemcpy(peerMac, s_rakurakuTargetBssid, 6);
			peerMac[0] &= ~2u;
			aossOsMemset(myMac, 0, sizeof(myMac));
			if (wifiNetCtlInetGetInfo(3, infoBuf) == 0)
				aossOsMemcpy(myMac, infoBuf, 6);
			aossOsMemcpy(s_rakurakuLocalMac, myMac, 6);

			if (aossOsMemcmp(peerMac, myMac, 6) > 0) {
				aossOsMemcpy(s_rakurakuKek, peerMac, 6);
				aossOsMemcpy(s_rakurakuKek + 6, myMac, 6);
			} else {
				aossOsMemcpy(s_rakurakuKek, myMac, 6);
				aossOsMemcpy(s_rakurakuKek + 6, peerMac, 6);
			}

			rakurakuFormatMacHex(myMac, myMacStr);
			rakurakuFormatMacHex(peerMac, peerMacStr);

			if (aossOsRecvfrom(sock, s_rakurakuWireBuf, sizeof(s_rakurakuWireBuf), 0, &fromAddr, &fromLen) <= 0) {
				noDelay = 1;
				break;
			}

			{
				const RakurakuWireHeader *hdr = (const RakurakuWireHeader *)s_rakurakuWireBuf;
				SceUInt16 msgType = aossOsNtohs(hdr->msgType);
				SceUInt16 bodyLen = aossOsNtohs(hdr->bodyLen);
				const SceUInt8 *body = s_rakurakuWireBuf + sizeof(RakurakuWireHeader);
				const SceUInt8 *end = body + bodyLen;
				const SceUInt8 *p;
				SceUInt16 sum = 0;

				for (p = s_rakurakuWireBuf; p < end; ++p)
					sum = (SceUInt16)(sum + *p);

				if (sum == aossOsNtohs(*(const SceUInt16 *)end) && msgType == 1) {
					const SceUInt8 *cur = body + 8;
					SceInt32 ver = 0;
					SceInt32 role = 0;
					SceInt32 v2Flag = 0;

					while (cur < end) {
						const RakurakuTlv *tlv = (const RakurakuTlv *)cur;
						SceUInt16 t = aossOsNtohs(tlv->type);
						SceUInt16 l = aossOsNtohs(tlv->len);
						SceUInt16 val = aossOsNtohs(*(const SceUInt16 *)tlv->value);
						cur += ((SceUInt32)l + 11u) & ~7u;
						if (t == 1)
							ver = val;
						else if (t == 2)
							role = val;
						else if (t == 5)
							v2Flag = val;
					}

					if (ver == 1 && role == 1) {
						s_rakurakuUseV2 = (v2Flag > 0) ? 1 : 0;
						s_rakurakuDeadlineMs = (SceInt32)(rakurakuElapsedMs() + 30000u);
						noDelay = 1;
						s_rakurakuFsmState = 5;
						s_rakurakuState = 4;
					}
				}
			}
			break;
		}

		case 5: {
			SceUInt8 capBuf[24];
			SceUInt8 *cursor = s_rakurakuInnerBuf + sizeof(RakurakuInnerHeader);
			SceInt32 filterHigh = ((s_rakurakuSecMask & 0xC0) == 0) ? 1 : 0;
			SceUInt16 val;
			SceInt32 i;

			aossOsMemset(capBuf, 0, sizeof(capBuf));
			for (i = 0; s_rakurakuSecTable[i].flagBit != 0; ++i) {
				if (!filterHigh || (s_rakurakuSecTable[i].flagBit & 0xC0u) == 0) {
					capBuf[0]++;
					capBuf[capBuf[0] + 8] = (SceUInt8)s_rakurakuSecTable[i].wireId;
				}
			}

			val = aossOsHtons(1);
			rakurakuAppendTlv(&cursor, 1, &val, 2);
			val = aossOsHtons(1);
			rakurakuAppendTlv(&cursor, 2, &val, 2);
			if (s_rakurakuUseV2 != 0) {
				val = aossOsHtons(2);
				rakurakuAppendTlv(&cursor, 5, &val, 2);
			}
			rakurakuAppendTlv(&cursor, 3, capBuf, (SceUInt16)(capBuf[0] + 1));
			if (s_rakurakuUseV2 != 0)
				rakurakuAppendTlv(&cursor, 4, s_rakurakuLocalMac, 6);

			rakurakuSendFrame(sock, 2, (SceUInt16)(cursor - (s_rakurakuInnerBuf + sizeof(RakurakuInnerHeader))), NULL);
			lastSendMs = rakurakuElapsedMs();
			noDelay = 1;
			s_rakurakuFsmState = 6;
			break;
		}

		case 6: {
			if (rakurakuElapsedMs() >= (SceUInt32)s_rakurakuDeadlineMs) {
				rakurakuOsSocketClose(sock);
				sock = -1;
				finished = 1;
				result = -4;
				break;
			}

			if (aossOsRecvfrom(sock, s_rakurakuWireBuf, sizeof(s_rakurakuWireBuf), 0, NULL, NULL) <= 0) {
				noDelay = 1;
			} else if (rakurakuUnpackFrame(s_rakurakuWireBuf, 3, s_rakurakuInnerBuf, s_rakurakuKek) != 0) {
				const RakurakuInnerHeader *innerHdr = (const RakurakuInnerHeader *)s_rakurakuInnerBuf;
				const RakurakuTlv *tlv = (const RakurakuTlv *)(s_rakurakuInnerBuf + sizeof(RakurakuInnerHeader));
				if (aossOsNtohs(innerHdr->tlvLen) > 0 && aossOsNtohs(tlv->type) == 257) {
					SceUInt32 seed[4];
					aossOsMemset(seed, 0, sizeof(seed));
					aossOsMemcpy(s_rakurakuSessionKey, tlv->value, 8);
					seed[0] = (SceUInt32)rakurakuOsGetSystemTime();
					rakurakuAesKeyWrap((const SceUInt8 *)seed, 16,
					                   (const SceUInt8 *)"4392af3948bcaed9384daf18749ba349",
					                   16, s_rakurakuSessionKey + 8);
					retryCount = 0;
					noDelay = 1;
					s_rakurakuFsmState = 7;
					s_rakurakuDeadlineMs = -1;
					s_rakurakuState = 5;
				}
				break;
			}

			if (rakurakuElapsedMs() >= lastSendMs + 1000u) {
				s_rakurakuFsmState = 5;
				noDelay = 1;
			}
			break;
		}

		case 7: {
			SceUInt8 *cursor = s_rakurakuInnerBuf + sizeof(RakurakuInnerHeader);
			rakurakuAppendTlv(&cursor, 258, s_rakurakuSessionKey + 8, 8);
			s_rakurakuInnerLen = 24;
			rakurakuSendFrame(sock, 4, 16, s_rakurakuKek);
			lastSendMs = rakurakuElapsedMs();
			aossOsMemset(&s_rakurakuProfile, 0, 108);
			noDelay = 1;
			s_rakurakuFsmState = 8;
			break;
		}

		case 8: {
			SceInt32 gotFrame = 0;

			if (aossOsRecvfrom(sock, s_rakurakuWireBuf, sizeof(s_rakurakuWireBuf), 0, NULL, NULL) > 0) {
				s_rakurakuInnerLen = rakurakuUnpackFrame(s_rakurakuWireBuf, 5, s_rakurakuInnerBuf, s_rakurakuSessionKey);
				if (s_rakurakuInnerLen != 0) {
					const RakurakuInnerHeader *innerHdr = (const RakurakuInnerHeader *)s_rakurakuInnerBuf;
					const SceUInt8 *cur = s_rakurakuInnerBuf + sizeof(RakurakuInnerHeader);
					const SceUInt8 *end = cur + aossOsNtohs(innerHdr->tlvLen);
					SceInt32 hasSsid = 0;

					while (cur < end) {
						const RakurakuTlv *tlv = (const RakurakuTlv *)cur;
						SceUInt16 t = aossOsNtohs(tlv->type);
						SceUInt16 l = aossOsNtohs(tlv->len);
						const SceUInt8 *valPtr = tlv->value;
						cur += ((SceUInt32)l + 11u) & ~7u;

						switch (t) {
						case 513:
							aossOsMemset(s_rakurakuProfile.ssid, 0, 32);
							aossOsMemcpy(s_rakurakuProfile.ssid, valPtr, l);
							hasSsid = 1;
							break;
						case 514:
							s_rakurakuProfile.secType = aossOsNtohs(*(const SceUInt16 *)valPtr);
							break;
						case 515: {
							SceUInt32 fmt = aossOsNtohs(*(const SceUInt16 *)valPtr);
							SceInt32 k;
							for (k = 0; k < 4; ++k)
								s_rakurakuProfile.wep[k].keyFormat = fmt;
							break;
						}
						case 516: {
							SceUInt32 lenType = aossOsNtohs(*(const SceUInt16 *)valPtr);
							SceInt32 k;
							for (k = 0; k < 4; ++k)
								s_rakurakuProfile.wep[k].keyLenType = lenType;
							break;
						}
						case 517:
							s_rakurakuProfile.wepKeyIndex = aossOsNtohs(*(const SceUInt16 *)valPtr);
							break;
						case 518:
						case 519:
						case 520:
						case 521: {
							char *dstKey = s_rakurakuProfile.wep[t - 518].key;
							aossOsMemset(dstKey, 0, 32);
							if (s_rakurakuProfile.wep[0].keyFormat == 1) {
								SceInt32 b;
								char *out = dstKey;
								for (b = 0; b < (SceInt32)l; ++b) {
									SceUInt8 hi = (SceUInt8)(valPtr[b] >> 4);
									SceUInt8 lo = (SceUInt8)(valPtr[b] & 0x0Fu);
									*out++ = (char)((hi > 9) ? (hi + 55) : (hi + 48));
									*out++ = (char)((lo > 9) ? (lo + 55) : (lo + 48));
								}
								*out = '\0';
							} else {
								aossOsMemcpy(dstKey, valPtr, l);
							}
							break;
						}
						case 522:
							aossOsMemset(s_rakurakuProfile.wpaKey, 0, sizeof(s_rakurakuProfile.wpaKey));
							aossOsMemcpy(s_rakurakuProfile.wpaKey, valPtr, l);
							break;
						default:
							break;
						}
					}

					if (hasSsid) {
						SceUInt32 secBit = 0;
						gotFrame = 1;
						if (s_rakurakuProfile.secType == 1) {
							switch (aossOsStrnlen(s_rakurakuProfile.wep[0].key, 32)) {
							case 5:
							case 10: secBit = 2; break;
							case 13:
							case 26: secBit = 4; break;
							case 16:
							case 32: secBit = 8; break;
							default: break;
							}
							if (s_rakurakuProfile.wepKeyIndex != 1) {
								result = -7;
								finished = 1;
								break;
							}
						} else {
							SceInt32 idx;
							for (idx = 0; s_rakurakuSecTable[idx].flagBit != 0; ++idx) {
								if (s_rakurakuSecTable[idx].secType == s_rakurakuProfile.secType) {
									secBit = s_rakurakuSecTable[idx].flagBit;
									break;
								}
							}
						}
						if (((SceUInt32)s_rakurakuSecMask & secBit) == 0) {
							result = -7;
							finished = 1;
							break;
						}
						s_rakurakuAckFlag = (s_rakurakuProfile.ssid[0] != '\0') ? 1 : 0;
						retryCount = 0;
						noDelay = 1;
						s_rakurakuFsmState = 9;
					}
				}
			} else {
				noDelay = 1;
			}

			if (!gotFrame && rakurakuElapsedMs() >= lastSendMs + 1000u) {
				if (++retryCount < 10) {
					s_rakurakuFsmState = 7;
					noDelay = 1;
				} else {
					rakurakuOsSocketClose(sock);
					sock = -1;
					finished = 1;
					result = -2;
				}
			}
			break;
		}

		case 9: {
			SceUInt8 *cursor = s_rakurakuInnerBuf + sizeof(RakurakuInnerHeader);
			rakurakuAppendTlv(&cursor, 769, &s_rakurakuAckFlag, 1);
			s_rakurakuInnerLen = 16;

			if (s_rakurakuNetState != 0) {
				rakurakuSendFrame(sock, 6, 8, s_rakurakuSessionKey);
				lastSendMs = rakurakuElapsedMs();
				noDelay = 1;
				s_rakurakuFsmState = 10;
			} else {
				lastSendMs = rakurakuElapsedMs() + 1000u;
				noDelay = 1;
				s_rakurakuFsmState = 10;
				retryCount = 10;
			}
			break;
		}

		case 10:
			if (rakurakuOsCheckConnected() < 0) {
				finished = 1;
				result = rakurakuStoreResult();
				break;
			}
			if (rakurakuElapsedMs() >= lastSendMs + 1000u) {
				if (++retryCount < 10) {
					s_rakurakuFsmState = 9;
					noDelay = 1;
				} else {
					finished = 1;
					result = rakurakuStoreResult();
				}
			}
			break;

		default:
			break;
		}
	}

	if (sock >= 0)
		rakurakuOsSocketClose(sock);

	if (s_rakurakuCancel != 0)
		return -8;
	return result;
}

/* 0x8118f488 */
SceInt32 rakurakuThreadEntry(SceSize args, void *argp)
{
	SceInt32 ret;
	(void)args;
	(void)argp;

	ret = rakurakuStateMachine();
	s_rakurakuError = ret;

	if (s_rakurakuNetState != 0) {
		wifiNetCtlInetDisconnect();
		s_rakurakuNetState = 4;
		do {
			rakurakuOsDelayThread(500000);
		} while (s_rakurakuNetState != 0);
	}

	s_rakurakuState = (ret == 1) ? 6 : 7;
	s_rakurakuDeadlineMs = -1;
	rakurakuOsExitThread(ret);
	return ret;
}

} /* extern "C" */
