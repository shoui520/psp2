#ifndef NGP_KERMIT_SDK_200_SCE_UPDATER_CORE_H
#define NGP_KERMIT_SDK_200_SCE_UPDATER_CORE_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void *(*SceUpdaterMallocFunc)(SceSize size);
typedef void  (*SceUpdaterFreeFunc)(void *ptr);
typedef void *(*SceUpdaterMemalignFunc)(SceSize alignment, SceSize size);

typedef struct SceUpdaterAllocator {
	SceUpdaterMallocFunc   mallocFunc;
	SceUpdaterFreeFunc     freeFunc;
	SceUpdaterMemalignFunc memalignFunc;
} SceUpdaterAllocator;

typedef struct SceUpdaterProgressInfo {
	SceInt32  currentPercent;     /* +0x00 */
	SceUInt32 reserved0;          /* +0x04 */
	SceUInt64 reserved1;          /* +0x08 */
	SceUInt64 verifyElapsedMs;    /* +0x10 */
	SceUInt64 updateElapsedMs;    /* +0x18 */
	SceUInt64 verifyRemainingMs;  /* +0x20 */
	SceUInt64 updateRemainingMs;  /* +0x28 */
	float     verifyPercent;      /* +0x30 */
	float     updatePercent;      /* +0x34 */
	float     totalPercent;       /* +0x38 */
	SceUInt32 reserved2;          /* +0x3C */
} SceUpdaterProgressInfo;

typedef void (*SceUpdaterProgressCallback)(int eventType, int errorCode, SceUpdaterProgressInfo info);

/* Public 2.00 SceUpdaterCore API */
int  sceUpdaterSetUpdateMode(int mode);
int  sceUpdaterInitialize(const SceUpdaterAllocator *alloc);
int  sceUpdaterFinalize(int mode);
int  sceUpdaterVerifyPup(const char *pupPath);
int  sceUpdaterInspectAllSpackage(const char *pupPath);
int  sceUpdaterUpdateAllSpackage(const char *pupPath);
int  sceUpdaterGetProgress(SceUpdaterProgressInfo *outInfo);
void sceUpdaterSetProgressCallback(SceUpdaterProgressCallback cb, SceUInt32 intervalMs);

/* SBL Update Manager & VshBridge C wrappers (0x810192b4..0x810194a8) */
int sblUsVerifyPup(const char *path);
int sblUsUpdateSpackage(int target, void *buf, SceSize size, int flags, int *outId);
int sblUsInspectSpackage(int target, void *buf, SceSize size, int flags, int *outId);
int sblUsExtractSpackage(int target, void *buf, SceSize size, int flags, int *outId);
int sblUsGetExtractSpackage(int target, int id, int subId, SceSize size, void *outBuf);
int sblUsAllocateBuffer(SceSize size, void **outBuf);
int sblUsReleaseBuffer(void *buf);
int sblUsGetStatus(int mode, int id, int *outStage, int *outError, int *outState, int *outProgress);
int sblUsGetSpkgInfo(int id, void *outInfo);
int sblUsSetUpdateMode(SceUInt32 mode);
int sblUsPowerControl(int mode, int arg);
int sblVshIoMount(int mountId, const char *path, int permission, int a4, int a5, int a6);
int sblVshGetPscode(void *outPscode);
int sblVshSetNvsData(SceUInt32 offset, const void *buf, SceSize size);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SDK_200_SCE_UPDATER_CORE_H */
