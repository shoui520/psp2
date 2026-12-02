#include "wp_libc_internal.h"

#include <stddef.h>
#include <stdint.h>

#define WP_MAX_SYSLOCKS 16
#define WP_MAX_ATEXIT   256

typedef struct WpAtexitEntry {
	void (*fn)(void *);
	void *arg;
	void *dso;
} WpAtexitEntry;

static WpKernelLwMutexWork sSysLocks[WP_MAX_SYSLOCKS];
static WpKernelLwMutexWork sAtexitLock;
static WpKernelLwMutexWork sGuardLock;
static WpAtexitEntry sAtexitList[WP_MAX_ATEXIT];
static int sAtexitCount = 0;
static void *sMainDsoHandle = NULL;
static int sDefaultErrno = 0;

static void *sSelfDsoHandle = &sSelfDsoHandle;

void wpLibcLocksInit(void)
{
	for (int i = 0; i < WP_MAX_SYSLOCKS; ++i) {
		sceKernelCreateLwMutex(&sSysLocks[i], "SceLibcSysLock", 2U, 0, NULL);
	}
	sceKernelCreateLwMutex(&sAtexitLock, "SceLibcAtexit", 2U, 0, NULL);
	sceKernelCreateLwMutex(&sGuardLock, "SceLibcGuard", 2U, 0, NULL);
}

void _Locksyslock(int lockIdx)
{
	if (lockIdx >= 0 && lockIdx < WP_MAX_SYSLOCKS)
		sceKernelLockLwMutex(&sSysLocks[lockIdx], 1, NULL);
}

void _Unlocksyslock(int lockIdx)
{
	if (lockIdx >= 0 && lockIdx < WP_MAX_SYSLOCKS)
		sceKernelUnlockLwMutex(&sSysLocks[lockIdx], 1);
}

int *_sceLibcErrnoLoc(void)
{
	void *tls = sceKernelGetTLSAddr(1);
	if (tls)
		return (int *)tls;
	return &sDefaultErrno;
}

void __cxa_set_dso_handle_main(void *dso)
{
	sMainDsoHandle = dso;
}

int __cxa_atexit(void (*func)(void *), void *arg, void *dso)
{
	if (!func)
		return -1;
	sceKernelLockLwMutex(&sAtexitLock, 1, NULL);
	int rc = -1;
	if (sAtexitCount < WP_MAX_ATEXIT) {
		sAtexitList[sAtexitCount].fn = func;
		sAtexitList[sAtexitCount].arg = arg;
		sAtexitList[sAtexitCount].dso = dso;
		++sAtexitCount;
		rc = 0;
	}
	sceKernelUnlockLwMutex(&sAtexitLock, 1);
	return rc;
}

int __aeabi_atexit(void *arg, void (*func)(void *), void *dso)
{
	return __cxa_atexit(func, arg, dso);
}

void __cxa_finalize(void *dso)
{
	for (;;) {
		void (*fn)(void *) = NULL;
		void *arg = NULL;
		sceKernelLockLwMutex(&sAtexitLock, 1, NULL);
		for (int i = sAtexitCount - 1; i >= 0; --i) {
			if (sAtexitList[i].fn && (dso == NULL || sAtexitList[i].dso == dso)) {
				fn = sAtexitList[i].fn;
				arg = sAtexitList[i].arg;
				sAtexitList[i].fn = NULL;
				break;
			}
		}
		sceKernelUnlockLwMutex(&sAtexitLock, 1);
		if (!fn)
			break;
		fn(arg);
	}
}

int __cxa_guard_acquire(uint32_t *guard)
{
	if (!guard)
		return 0;
	sceKernelLockLwMutex(&sGuardLock, 1, NULL);
	if ((*guard & 1U) != 0U) {
		sceKernelUnlockLwMutex(&sGuardLock, 1);
		return 0;
	}
	return 1;
}

void __cxa_guard_release(uint32_t *guard)
{
	if (guard)
		*guard |= 1U;
	sceKernelUnlockLwMutex(&sGuardLock, 1);
}

void __cxa_guard_abort(uint32_t *guard)
{
	(void)guard;
	sceKernelUnlockLwMutex(&sGuardLock, 1);
}

void _Exit(int status)
{
	sceKernelExitProcess(status);
	for (;;) {
	}
}

void exit(int status)
{
	__cxa_finalize(NULL);
	wpLibcFlushAllStreams();
	_Exit(status);
}

void abort(void)
{
	wpLibcFlushAllStreams();
	sceKernelExitProcess(-1);
	for (;;) {
	}
}

void _Assert(const char *msg, const char *file)
{
	sceClibPrintf("Assertion failed: %s (%s)\n", msg ? msg : "", file ? file : "");
	abort();
}

void _SCE_Assert(const char *expr, const char *file, int line)
{
	sceClibPrintf("Assertion failed in file \"%s\", line %d: %s\n",
		file ? file : "", line, expr ? expr : "");
	abort();
}

int _Fltrounds(void)
{
	return 1; /* FE_TONEAREST */
}

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	wpLibcLocksInit();
	wpLibcHeapInit(NULL);
	SceUID inFd = sceIoOpen("tty0:", 3, 0);
	SceUID outFd = sceIoOpen("tty0:", 3, 0);
	SceUID errFd = sceIoOpen("tty1:", 3, 0);
	wpLibcStdioInit(inFd, outFd, errFd);
	sceKernelExitThread(0);
	return 0;
}
