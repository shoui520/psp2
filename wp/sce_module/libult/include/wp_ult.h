#ifndef WP_SCE_MODULE_LIBULT_WP_ULT_H
#define WP_SCE_MODULE_LIBULT_WP_ULT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WP_ULT_MAX_NAME_LENGTH             31
#define WP_ULT_ALIGNMENT                   8
#define WP_ULT_OPT_PARAM_SIZE              128
#define WP_ULT_WAITING_QUEUE_POOL_SIZE     56
#define WP_ULT_QUEUE_DATA_POOL_SIZE        128
#define WP_ULT_QUEUE_SIZE                  256
#define WP_ULT_RWLOCK_SIZE                 256
#define WP_ULT_SEMAPHORE_SIZE              256
#define WP_ULT_MUTEX_SIZE                  256
#define WP_ULT_CONDVAR_SIZE                256
#define WP_ULT_ULTHREAD_RUNTIME_SIZE       1024
#define WP_ULT_ULTHREAD_SIZE               256

#define WP_ULT_SDK_VERSION_0996            0x00990000U
#define WP_ULT_MIN_BUILD_VERSION           0x00910000U

#define WP_ULT_MAGIC_WORD_A                0x6C696275U
#define WP_ULT_MAGIC_WORD_B                0x6C746D61U
#define WP_ULT_MAGIC_WORD_C                0x67696300U

#define WP_ULT_ERROR_NULL                  (-2139029503) /* 0x80810001 */
#define WP_ULT_ERROR_ALIGNMENT             (-2139029502) /* 0x80810002 */
#define WP_ULT_ERROR_RANGE                 (-2139029501) /* 0x80810003 */
#define WP_ULT_ERROR_INVALID               (-2139029500) /* 0x80810004 */
#define WP_ULT_ERROR_PERMISSION            (-2139029499) /* 0x80810005 */
#define WP_ULT_ERROR_STATE                 (-2139029498) /* 0x80810006 */
#define WP_ULT_ERROR_BUSY                  (-2139029497) /* 0x80810007 */
#define WP_ULT_ERROR_AGAIN                 (-2139029496) /* 0x80810008 */
#define WP_ULT_ERROR_FATAL                 (-2139029495) /* 0x80810009 */

#define WP_ULT_MUTEX_ATTR_RECURSIVE        0x00000001U

typedef struct __attribute__((aligned(8))) WpUltOptParamHeader {
	uint32_t magicA;
	uint32_t magicB;
	uint32_t magicC;
	uint32_t buildVersion;
} WpUltOptParamHeader;

typedef struct __attribute__((aligned(8))) WpUltGenericOptParam {
	WpUltOptParamHeader header;
	uint64_t reservedWords[14];
} WpUltGenericOptParam;

typedef struct __attribute__((aligned(8))) WpUltMutexOptParam {
	WpUltOptParamHeader header;
	uint32_t attribute;
	uint32_t unusedWord;
	uint64_t reservedWords[13];
} WpUltMutexOptParam;

typedef struct __attribute__((aligned(8))) WpUltUlthreadRuntimeOptParam {
	WpUltOptParamHeader header;
	uint32_t oneShotThreadStackSize;
	uint32_t workerThreadPriority;
	uint32_t workerThreadCpuAffinityMask;
	uint32_t workerThreadAttr;
	const void *workerThreadOptParam;
	uint32_t unusedWord;
	uint64_t reservedWords[11];
} WpUltUlthreadRuntimeOptParam;

typedef struct __attribute__((aligned(8))) WpUltWaitingQueueResourcePool {
	uint64_t body[WP_ULT_WAITING_QUEUE_POOL_SIZE / sizeof(uint64_t)];
} WpUltWaitingQueueResourcePool;

typedef struct __attribute__((aligned(8))) WpUltQueueDataResourcePool {
	uint64_t body[WP_ULT_QUEUE_DATA_POOL_SIZE / sizeof(uint64_t)];
} WpUltQueueDataResourcePool;

typedef struct __attribute__((aligned(8))) WpUltQueue {
	uint64_t body[WP_ULT_QUEUE_SIZE / sizeof(uint64_t)];
} WpUltQueue;

typedef struct __attribute__((aligned(8))) WpUltReaderWriterLock {
	uint64_t body[WP_ULT_RWLOCK_SIZE / sizeof(uint64_t)];
} WpUltReaderWriterLock;

typedef struct __attribute__((aligned(8))) WpUltSemaphore {
	uint64_t body[WP_ULT_SEMAPHORE_SIZE / sizeof(uint64_t)];
} WpUltSemaphore;

typedef struct __attribute__((aligned(8))) WpUltMutex {
	uint64_t body[WP_ULT_MUTEX_SIZE / sizeof(uint64_t)];
} WpUltMutex;

typedef struct __attribute__((aligned(8))) WpUltConditionVariable {
	uint64_t body[WP_ULT_CONDVAR_SIZE / sizeof(uint64_t)];
} WpUltConditionVariable;

typedef struct __attribute__((aligned(8))) WpUltUlthreadRuntime {
	uint64_t body[WP_ULT_ULTHREAD_RUNTIME_SIZE / sizeof(uint64_t)];
} WpUltUlthreadRuntime;

typedef struct __attribute__((aligned(8))) WpUltUlthread {
	uint64_t body[WP_ULT_ULTHREAD_SIZE / sizeof(uint64_t)];
} WpUltUlthread;

typedef int32_t (*WpUltUlthreadEntry)(uint32_t arg);

/* Imported SceLibKernel / SceThreadmgr / SceFiber functions */
typedef int32_t SceUID;
typedef uint32_t SceSize;

typedef struct WpKernelThreadInfo {
	SceSize size;
	SceUID processId;
	char name[32];
	uint32_t attr;
	uint32_t status;
	void *entry;
	void *stack;
	int32_t stackSize;
	int32_t initPriority;
	int32_t currentPriority;
	int32_t initCpuAffinityMask;
	int32_t currentCpuAffinityMask;
	int32_t currentCpuId;
	int32_t lastExecutedCpuId;
	uint32_t waitType;
	SceUID waitId;
	int32_t exitStatus;
	uint64_t runClocks;
	uint32_t intrPreemptCount;
	uint32_t threadPreemptCount;
	uint32_t threadReleaseCount;
	SceUID changeCpuCount;
	int32_t fNotifyCallback;
	int32_t reserved;
} WpKernelThreadInfo;

typedef struct __attribute__((aligned(8))) WpFiber {
	uint8_t storage[128];
} WpFiber;

typedef void (*WpFiberEntry)(uint32_t argOnInitialize, uint32_t argOnRun);

extern void *sceKernelGetTLSAddr(int key);
extern SceUID sceKernelGetThreadId(void);
extern int32_t sceKernelGetThreadInfo(SceUID threadId, WpKernelThreadInfo *info);
extern int32_t sceKernelWaitSignal(uint32_t waitMode, uint32_t delay, uint32_t *timeout);
extern int32_t sceKernelSendSignal(SceUID threadId);
extern SceUID sceKernelCreateThread(const char *name,
	int (*entry)(SceSize args, void *argp),
	int initPriority, int stackSize, uint32_t attr,
	int cpuAffinityMask, const void *option);
extern int32_t sceKernelStartThread(SceUID threadId, SceSize arglen, const void *argp);
extern int32_t sceKernelWaitThreadEnd(SceUID threadId, int *stat, uint32_t *timeout);
extern int32_t sceKernelDeleteThread(SceUID threadId);
extern int32_t sceKernelExitThread(int status);
extern int32_t sceKernelExitProcess(int status);
extern void *sceClibMemcpy(void *dst, const void *src, size_t len);
extern void *sceClibMemset(void *dst, int value, size_t len);
extern char *sceClibStrncpy(char *dst, const char *src, size_t len);
extern int sceClibPrintf(const char *fmt, ...);

extern int32_t _sceFiberInitializeImpl(WpFiber *fiber, const char *name,
	WpFiberEntry entry, uint32_t argOnInitialize,
	void *addrContext, SceSize sizeContext, const void *optParam, uint32_t buildVersion);
extern int32_t _sceFiberInitializeWithInternalOptionImpl(WpFiber *fiber, const char *name,
	WpFiberEntry entry, uint32_t argOnInitialize,
	void *addrContext, SceSize sizeContext, const void *optParam, uint32_t buildVersion);
extern int32_t sceFiberFinalize(WpFiber *fiber);
extern int32_t sceFiberRun(WpFiber *fiber, uint32_t argOnRunTo, uint32_t *argOnReturn);
extern int32_t sceFiberSwitch(WpFiber *fiber, uint32_t argOnRunTo, uint32_t *argOnRun);
extern int32_t sceFiberReturnToThread(uint32_t argOnReturn, uint32_t *argOnRun);
extern int32_t _sceFiberAttachContextAndSwitch(WpFiber *fiber, void *addrContext,
	SceSize sizeContext, uint32_t argOnRunTo, uint32_t *argOnRun);

extern int32_t wpUltInitializeRuntimeModule(void);
extern int32_t wpUltFinalizeRuntimeModule(void);

#ifdef __cplusplus
}
#endif

#endif
