#ifndef WP_SCE_MODULE_LIBC_WP_LIBC_INTERNAL_H
#define WP_SCE_MODULE_LIBC_WP_LIBC_INTERNAL_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t SceUID;
typedef uint32_t SceSize;
typedef int64_t SceOff;

typedef struct WpKernelLwMutexWork {
	uint64_t data[4];
} WpKernelLwMutexWork;

/* 0.996.070 SceLibcParam (size = 0x28) */
typedef struct WpLibcParam {
	uint32_t size;
	uint32_t reservedWord;
	uint32_t *heapSizePtr;
	uint32_t *heapSizeDefaultPtr;
	uint32_t *heapExtendedAllocPtr;
	uint32_t *heapDelayedAllocPtr;
	uint32_t sdkVersion;
	uint32_t paramVersion;
	void *mallocReplace;
	void *newReplace;
} WpLibcParam;

typedef struct WpMallocManagedSize {
	uint32_t size;
	uint32_t version;
	size_t currentSystemSize;
	size_t maxSystemSize;
	size_t currentInuseSize;
	size_t maxInuseSize;
} WpMallocManagedSize;

typedef struct WpSceDateTime {
	uint16_t year;
	uint16_t month;
	uint16_t day;
	uint16_t hour;
	uint16_t minute;
	uint16_t second;
	uint32_t microsecond;
} WpSceDateTime;

/* Kernel / user imports used by 0.996 libc.suprx */
extern SceUID sceKernelAllocMemBlock(const char *name, uint32_t type, int size, const void *opt);
extern int32_t sceKernelFreeMemBlock(SceUID uid);
extern int32_t sceKernelGetMemBlockBase(SceUID uid, void **basep);
extern SceUID sceKernelFindMemBlockByAddr(const void *addr, SceSize size);
extern int32_t sceKernelCreateLwMutex(WpKernelLwMutexWork *work, const char *name, uint32_t attr, int initCount, const void *opt);
extern int32_t sceKernelDeleteLwMutex(WpKernelLwMutexWork *work);
extern int32_t SceLibKernel_A7819967(WpKernelLwMutexWork *work, int lockCount, uint32_t *timeout);
extern int32_t SceLibKernel_499EA781(WpKernelLwMutexWork *work, int unlockCount);
static inline int32_t sceKernelLockLwMutex(WpKernelLwMutexWork *work, int lockCount, uint32_t *timeout)
{
	return SceLibKernel_A7819967(work, lockCount, timeout);
}
static inline int32_t sceKernelUnlockLwMutex(WpKernelLwMutexWork *work, int unlockCount)
{
	return SceLibKernel_499EA781(work, unlockCount);
}
extern void *sceKernelGetTLSAddr(int key);
extern uint32_t sceKernelLibcClock(void);
extern int64_t sceKernelLibcTime(int64_t *timer);
extern int32_t sceKernelExitProcess(int status);
extern int32_t sceKernelExitThread(int status);
extern SceUID sceIoOpen(const char *path, int flags, int mode);
extern int32_t sceIoClose(SceUID fd);
extern int32_t sceIoRead(SceUID fd, void *buf, SceSize len);
extern int32_t sceIoWrite(SceUID fd, const void *buf, SceSize len);
extern int32_t sceClibPrintf(const char *fmt, ...);

/* SceLibFios2 imports used by 0.996 libc.suprx stdio */
typedef int32_t WpFiosFH;
typedef struct WpFiosOpenParams {
	uint16_t openFlags;
	uint16_t opFlags;
	uint32_t reservedWord;
	size_t bufferSize;
	void *pBuffer;
} WpFiosOpenParams;
extern int32_t sceFiosFHOpenWithModeSync(const void *attr, WpFiosFH *pOutFH, const char *path, const WpFiosOpenParams *openParams, int mode);
extern int32_t sceFiosFHCloseSync(const void *attr, WpFiosFH fh);
extern int64_t sceFiosFHReadSync(const void *attr, WpFiosFH fh, void *buf, int64_t length);
extern int64_t sceFiosFHWriteSync(const void *attr, WpFiosFH fh, const void *buf, int64_t length);
extern int64_t sceFiosFHSeek(WpFiosFH fh, int64_t offset, int whence);
extern int32_t sceFiosDeleteSync(const void *attr, const char *path);
extern int32_t sceFiosRenameSync(const void *attr, const char *oldPath, const char *newPath);

/* Internal init helpers */
extern void wpLibcHeapInit(const WpLibcParam *param);
extern void wpLibcStdioInit(SceUID stdinFd, SceUID stdoutFd, SceUID stderrFd);
extern void wpLibcLocksInit(void);
extern void wpLibcFlushAllStreams(void);

#ifdef __cplusplus
}
#endif

#endif
