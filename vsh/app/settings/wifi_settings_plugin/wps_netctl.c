/*
 * wps_netctl.c - PS Vita Settings WPS NetCtl wrapper (0x8117ef24..0x8117f4bc).
 */

#include "wps_internal.h"

#include <kernel.h>
#include <libsfmt19937.h>
#include <libnetctl/netctl_inet_ext.h>

extern int sceNetCtlCheckCallback(void);

typedef struct WpsSecPriority {
	SceUInt32 priority;
	SceUInt32 authMask;
	SceUInt32 encrMask;
} WpsSecPriority;

static SceInt32 s_wpsRunning = 0;
static WpsStatusCallback s_wpsStatusCb = NULL;
static WpsMallocFunc s_wpsMallocFn = NULL;
static WpsFreeFunc s_wpsFreeFn = NULL;
static WpsReallocFunc s_wpsReallocFn = NULL;
static SceInt32 s_wpsLastStatus = 0;
static WpsContext *s_wpsCtx = NULL;
static WpsWlanIf *s_wpsWlan = NULL;
static SceInt32 s_wpsDisconnected = 0;
static SceSfmt19937Context s_wpsSfmtCtx;

static const WpsSecPriority s_wpsSecPriorityTable[6] = {
	{ 1, 0x3F, 0x01 },
	{ 2, 0x3F, 0x02 },
	{ 3, 0x02, 0x04 },
	{ 4, 0x02, 0x08 },
	{ 5, 0x20, 0x04 },
	{ 6, 0x20, 0x08 },
};

static SceInt32 wpsEventProgressCb(WpsEventNotify *notify);
static void *wpsDisconnectCb(int eventType, void *arg);

SceInt32 wpsNetCtlGenPin(char *outPin, SceSize bufSize)
{
	SceUInt32 seed;
	SceInt32 ret;

	if (outPin == NULL || bufSize < 9)
		return (SceInt32)0x80412323u;

	seed = SceThreadmgr_47F6DE49();
	sceSfmt19937InitGenRand(&s_wpsSfmtCtx, seed);
	sceClibMemset(outPin, 0, bufSize);

	ret = wpsGeneratePin(8, outPin);
	if (ret != 0)
		return (SceInt32)((SceUInt32)ret | 0x80412300u);
	return 0;
}

SceInt32 wpsNetCtlStart(SceInt32 mode, const char *pinCode, WpsStatusCallback statusCb,
                        WpsMallocFunc mallocFn, WpsFreeFunc freeFn, WpsReallocFunc reallocFn,
                        WpsOutResult *outResults, SceUInt32 maxResults, SceUInt32 *outCount)
{
	SceInt32 ret;
	SceInt32 wpsRet;

	if (s_wpsRunning == 1)
		return (SceInt32)0x80412321u;

	if (statusCb == NULL || mallocFn == NULL || freeFn == NULL || reallocFn == NULL ||
	    outResults == NULL || maxResults == 0 || outCount == NULL)
		return (SceInt32)0x80412323u;

	s_wpsStatusCb = statusCb;
	s_wpsMallocFn = mallocFn;
	s_wpsFreeFn = freeFn;
	s_wpsReallocFn = reallocFn;
	s_wpsLastStatus = 0;
	s_wpsRunning = 1;

	sceSfmt19937InitGenRand(&s_wpsSfmtCtx, SceThreadmgr_47F6DE49());

	s_wpsWlan = wpsWlanCreate("wlan0");
	if (s_wpsWlan == NULL) {
		ret = (SceInt32)0x80412325u;
	} else {
		s_wpsCtx = wpsContextCreate(s_wpsWlan, 0);
		if (s_wpsCtx == NULL) {
			ret = (SceInt32)0x80412326u;
		} else {
			wpsSetProgressCallback(s_wpsCtx, 0x1FFFFB27u, wpsEventProgressCb, NULL);
			if (mode == 1) {
				wpsRet = wpsRunPbc(s_wpsCtx);
				if (wpsRet != 0) {
					ret = (SceInt32)((SceUInt32)wpsRet | 0x80412300u);
				} else {
					ret = wpsExtractCredentials(s_wpsCtx, outResults, maxResults, outCount);
					if (ret >= 0)
						ret = 0;
				}
			} else if (mode == 2) {
				if (pinCode == NULL) {
					ret = (SceInt32)0x80412323u;
				} else {
					wpsRet = wpsRunPin(s_wpsCtx, pinCode, 8);
					if (wpsRet != 0) {
						ret = (SceInt32)((SceUInt32)wpsRet | 0x80412300u);
					} else {
						ret = wpsExtractCredentials(s_wpsCtx, outResults, maxResults, outCount);
						if (ret >= 0)
							ret = 0;
					}
				}
			} else {
				ret = (SceInt32)0x80412322u;
			}
		}
	}

	wpsNetCtlDisconnect();
	if (s_wpsCtx != NULL)
		wpsContextDestroy(s_wpsCtx);
	s_wpsCtx = NULL;
	if (s_wpsWlan != NULL)
		wpsWlanDestroy(s_wpsWlan);
	s_wpsWlan = NULL;
	s_wpsRunning = 0;
	return ret;
}

SceInt32 wpsNetCtlCancel(void)
{
	if (s_wpsCtx != NULL)
		wpsCancel(s_wpsCtx);
	return 0;
}

void *wpsOsMalloc(SceSize size)
{
	return s_wpsMallocFn(size);
}

void wpsOsFree(void *ptr)
{
	s_wpsFreeFn(ptr);
}

void *wpsOsRealloc(void *ptr, SceSize size)
{
	return s_wpsReallocFn(ptr, size);
}

SceUInt32 wpsOsRand(void)
{
	return sceSfmt19937GenRand32(&s_wpsSfmtCtx) >> 1;
}

static SceInt32 wpsEventProgressCb(WpsEventNotify *notify)
{
	if (s_wpsLastStatus != 2) {
		SceUInt32 bit = notify->eventBit;
		if (bit == 0x02000000u) {
			s_wpsLastStatus = 1;
			s_wpsStatusCb(1);
		} else if (bit == 0x08000000u) {
			s_wpsLastStatus = 2;
			s_wpsStatusCb(2);
		}
	}
	return 1;
}

SceInt32 wpsNetCtlDisconnect(void)
{
	int cid = -1;
	SceInt32 ret = -1;

	if (SceNetCtl_AC326DB7(wpsDisconnectCb, NULL, &cid) >= 0) {
		s_wpsDisconnected = 0;
		if (SceNetCtl_DD96DA85() >= 0) {
			while (s_wpsDisconnected == 0) {
				if (sceNetCtlCheckCallback() < 0) {
					ret = -1;
					break;
				}
				sceKernelDelayThread(100000);
			}
			if (s_wpsDisconnected != 0)
				ret = 0;
		}
	}

	if (cid >= 0)
		SceNetCtl_229EAA64(cid);
	return ret;
}

SceInt32 wpsExtractCredentials(WpsContext *ctx, WpsOutResult *outResults, SceUInt32 maxResults, SceUInt32 *outCount)
{
	SceUInt32 count = ctx->credentialCount;
	SceUInt32 i;
	SceUInt32 outIdx = 0;

	if (count == 0)
		return (SceInt32)0x80412327u;

	for (i = 0; i < count; i++) {
		WpsCredential *cred = &ctx->credentials[i];
		SceUInt32 bestPrio = 0;
		SceUInt32 j;
		for (j = 0; j < 6; j++) {
			if ((s_wpsSecPriorityTable[j].authMask & cred->authType) != 0 &&
			    (s_wpsSecPriorityTable[j].encrMask & cred->encrType) != 0 &&
			    bestPrio < s_wpsSecPriorityTable[j].priority) {
				bestPrio = s_wpsSecPriorityTable[j].priority;
			}
		}
		cred->priority = bestPrio;
	}

	while (outIdx < count && outIdx < maxResults) {
		WpsCredential *best = &ctx->credentials[0];
		WpsOutResult *dst = &outResults[outIdx];
		SceInt32 err = 0;

		for (i = 0; i < count; i++) {
			if ((SceInt32)best->priority < (SceInt32)ctx->credentials[i].priority)
				best = &ctx->credentials[i];
		}

		if (best->priority == 0) {
			err = (SceInt32)0x80412328u;
		} else if (best->ssidLen >= 33) {
			err = (SceInt32)0x80412329u;
		} else {
			sceClibMemset(dst, 0, sizeof(WpsOutResult));
			sceClibMemcpy_safe(dst->ssid, best->ssid, best->ssidLen);

			if ((best->authType & 0x20u) != 0 || (best->authType & 0x02u) != 0) {
				dst->securityType = 2;
				if (best->keyCount == 0 || best->keys[0].keyLen < 8 || best->keys[0].keyLen > 64) {
					err = (SceInt32)0x80412329u;
				} else {
					sceClibMemcpy_safe(dst->key, best->keys[0].key, best->keys[0].keyLen);
				}
			} else if ((best->encrType & 0x02u) != 0) {
				SceUInt32 k;
				dst->securityType = 1;
				for (k = 0; k < best->keyCount; k++) {
					if (best->keys[k].keyIdx == 1) {
						SceUInt32 klen = best->keys[k].keyLen;
						if (klen == 5 || klen == 10 || klen == 13 || klen == 26) {
							sceClibMemcpy_safe(dst->key, best->keys[k].key, klen);
						} else {
							err = (SceInt32)0x80412329u;
						}
						break;
					}
				}
				if (k == best->keyCount)
					err = (SceInt32)0x80412329u;
			} else {
				dst->securityType = 0;
			}
		}

		if (err < 0)
			break;

		best->priority = 0;
		outIdx++;
	}

	if (outIdx == 0)
		return (SceInt32)0x80412327u;

	*outCount = outIdx;
	return 0;
}

static void *wpsDisconnectCb(int eventType, void *arg)
{
	(void)arg;
	if (eventType == 3)
		s_wpsDisconnected = 1;
	return NULL;
}
