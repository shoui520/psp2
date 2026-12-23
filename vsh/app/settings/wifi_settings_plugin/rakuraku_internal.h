/*
 * SceSettings wifi_settings_plugin — NEC Rakuraku WLAN Start internal interface
 * (0x8117ec78..0x8117ef24 netctl wrapper + 0x8118bb9c..0x8118f4ec core).
 */
#ifndef SETTINGS_WIFI_RAKURAKU_INTERNAL_H
#define SETTINGS_WIFI_RAKURAKU_INTERNAL_H

#include <scetypes.h>
#include <kernel.h>
#include <net.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *(*RakurakuMallocFunc)(SceSize size);
typedef void (*RakurakuFreeFunc)(void *ptr);

typedef struct RakurakuStatusInfo {
	SceInt32 state;
	SceInt32 remainMs;
	SceInt32 errCode;
} RakurakuStatusInfo;

typedef struct RakurakuCoreResult {
	char ssid[36];              /* +0x00 */
	SceInt32 secType;           /* +0x24 */
	char wepKey[65];            /* +0x28 */
	char wpaKey[65];            /* +0x69 */
	char tail[2];               /* +0xAA..0xAB */
} RakurakuCoreResult; /* 172 bytes (0xAC) */

typedef struct RakurakuOutResult {
	SceInt32 secType;           /* +0x00 */
	char ssid[33];              /* +0x04 */
	char key[65];               /* +0x25 */
	char tail[2];               /* +0x66..0x67 */
} RakurakuOutResult; /* 104 bytes (0x68) */

/* Public Vita wrapper entry points (rakuraku_netctl.c) */
SceInt32 rakurakuNetCtlStart(SceUInt32 stackSize, SceInt32 prio,
                             RakurakuMallocFunc allocFn, RakurakuFreeFunc freeFn);
SceInt32 rakurakuNetCtlCancel(void);
SceInt32 rakurakuNetCtlGetStatus(SceInt32 *outState, SceUInt32 *outError);
SceInt32 rakurakuNetCtlGetResult(RakurakuOutResult *outResult);

/* Platform glue (rakuraku_netctl.c) */
SceInt32 rakurakuNetCtlInitEvents(void);
char *rakurakuOsStrncpy(char *dst, const char *src, SceSize n);
SceInt32 rakurakuOsSocket(const char *name, SceInt32 domain, SceInt32 type, SceInt32 protocol);
SceInt32 rakurakuOsSocketClose(SceInt32 sock);
SceInt32 rakurakuOsSetsockopt(SceInt32 sock, SceInt32 level, SceInt32 optname,
                              const void *optval, SceUInt32 optlen);
SceInt32 rakurakuOsScanStart(const void *ssids, SceInt32 count);
SceInt32 rakurakuOsExitThread(SceInt32 status);
SceInt32 rakurakuOsWaitThreadEnd(SceUID thid, SceUInt *timeout);
SceInt32 rakurakuOsDelayThread(SceUInt delayUs);
SceInt32 rakurakuOsStartThread(SceUID thid, SceSize arglen, void *argp);
SceUID rakurakuOsCreateThread(const char *name, SceKernelThreadEntry entry,
                              SceInt32 initPriority, SceSize stackSize,
                              SceUInt attr, SceInt32 cpuAffinityMask,
                              const SceKernelThreadOptParam *option);
SceInt64 rakurakuOsGetSystemTime(void);
SceInt32 rakurakuOsCheckConnected(void);

/* Core entry points (rakuraku_core.cpp) */
SceInt32 rakurakuCoreStart(SceInt32 prio, SceInt32 maxScanCount,
                           RakurakuMallocFunc allocFn, RakurakuFreeFunc freeFn,
                           const char *threadName, SceUInt32 stackSize, SceInt32 secMask);
SceInt32 rakurakuCoreStop(void);
SceInt32 rakurakuCoreGetStatus(RakurakuStatusInfo *outInfo);
SceInt32 rakurakuCoreGetResult(RakurakuCoreResult *outResult);
SceInt32 rakurakuCoreGetVersion(void);

/* AES / Key Wrap (rakuraku_aes.c) */
extern RakurakuMallocFunc g_rakurakuMalloc;
extern RakurakuFreeFunc g_rakurakuFree;
void rakurakuAesEncrypt(const SceUInt32 *rk, SceInt32 nr, const SceUInt8 *pt, SceUInt8 *ct);
SceInt32 rakurakuAesKeySetupEnc(SceUInt32 *rk, const SceUInt8 *cipherKey, SceInt32 keyBits);
SceInt32 rakurakuAesKeyWrap(const SceUInt8 *plain, SceUInt32 plainLen,
                            const SceUInt8 *kek, SceInt32 kekLen, SceUInt8 *out);
void rakurakuAesDecrypt(const SceUInt32 *rk, SceInt32 nr, const SceUInt8 *ct, SceUInt8 *pt);
SceInt32 rakurakuAesKeySetupDec(SceUInt32 *rk, const SceUInt8 *cipherKey, SceInt32 keyBits);
SceInt32 rakurakuAesKeyUnwrap(const SceUInt8 *cipher, SceInt32 cipherLen,
                              const SceUInt8 *kek, SceInt32 kekLen, SceUInt8 *out);

#ifdef __cplusplus
}
#endif

#endif /* SETTINGS_WIFI_RAKURAKU_INTERNAL_H */
