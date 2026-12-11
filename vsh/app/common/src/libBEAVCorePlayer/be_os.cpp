/*
 * BECore's operating-system layer over SceLibKernel: the C library table, atomic operations,
 * lightweight mutexes and condition variables taken from fixed pools, threads and clocks.
 */
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <rtc.h>
#include "be_os.h"

void beOsFlush(void)
{
}

void beOsNop(void)
{
}

SceSize beOsStrlen(const char *string)
{
	return sceClibStrnlen(string, 0x1800);
}

int beOsAtoi(const char *string)
{
	return sceClibStrtoll(string, 0, 10);
}

int beOsIslower(int value)
{
	return sceClibLookCtypeTable(value) & SCE_CLIB_CTYPE_LOWER;
}

int beOsToupper(int value)
{
	return sceClibToupper(value);
}

int beOsAbs(int value)
{
	if (value < 0)
		return -value;
	return value;
}

int8_t beOsAtomicAdd8(volatile int8_t *pointer, int8_t value)
{
	int8_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old + value, pointer) != 0);
	return old;
}

int8_t beOsAtomicIncrement8(volatile int8_t *pointer)
{
	int8_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old + 1, pointer) != 0);
	return old;
}

int8_t beOsAtomicDecrement8(volatile int8_t *pointer)
{
	int8_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old - 1, pointer) != 0);
	return old;
}

int8_t beOsAtomicExchange8(volatile int8_t *pointer, int8_t value)
{
	int8_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(value, pointer) != 0);
	return old;
}

int8_t beOsAtomicCompareAndSwap8(volatile int8_t *pointer, int8_t compare, int8_t swap)
{
	int8_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (old == compare && __builtin_strex(swap, pointer) != 0);
	return old;
}

int16_t beOsAtomicAdd16(volatile int16_t *pointer, int16_t value)
{
	int16_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old + value, pointer) != 0);
	return old;
}

int16_t beOsAtomicIncrement16(volatile int16_t *pointer)
{
	int16_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old + 1, pointer) != 0);
	return old;
}

int16_t beOsAtomicDecrement16(volatile int16_t *pointer)
{
	int16_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old - 1, pointer) != 0);
	return old;
}

int16_t beOsAtomicExchange16(volatile int16_t *pointer, int16_t value)
{
	int16_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(value, pointer) != 0);
	return old;
}

int16_t beOsAtomicCompareAndSwap16(volatile int16_t *pointer, int16_t compare, int16_t swap)
{
	int16_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (old == compare && __builtin_strex(swap, pointer) != 0);
	return old;
}

uint32_t beOsAtomicAdd32(volatile uint32_t *pointer, int32_t value)
{
	uint32_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old + value, pointer) != 0);
	return old;
}

uint32_t beOsAtomicIncrement32(volatile uint32_t *pointer)
{
	uint32_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old + 1, pointer) != 0);
	return old;
}

uint32_t beOsAtomicDecrement32(volatile uint32_t *pointer)
{
	uint32_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(old - 1, pointer) != 0);
	return old;
}

uint32_t beOsAtomicExchange32(volatile uint32_t *pointer, uint32_t value)
{
	uint32_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (__builtin_strex(value, pointer) != 0);
	return old;
}

uint32_t beOsAtomicCompareAndSwap32(volatile uint32_t *pointer, uint32_t compare, uint32_t swap)
{
	uint32_t old;

	do {
		old = __builtin_ldrex(pointer);
	} while (old == compare && __builtin_strex(swap, pointer) != 0);
	return old;
}

uint64_t beOsAtomicAdd64(volatile uint64_t *pointer, int64_t value)
{
	uint64_t old;

	do {
		old = __builtin_ldrexd(pointer);
	} while (__builtin_strexd(old + value, pointer) != 0);
	return old;
}

uint64_t beOsAtomicIncrement64(volatile uint64_t *pointer)
{
	uint64_t old;

	do {
		old = __builtin_ldrexd(pointer);
	} while (__builtin_strexd(old + 1, pointer) != 0);
	return old;
}

uint64_t beOsAtomicDecrement64(volatile uint64_t *pointer)
{
	uint64_t old;

	do {
		old = __builtin_ldrexd(pointer);
	} while (__builtin_strexd(old - 1, pointer) != 0);
	return old;
}

uint64_t beOsAtomicExchange64(volatile uint64_t *pointer, uint64_t value)
{
	uint64_t old;

	do {
		old = __builtin_ldrexd(pointer);
	} while (__builtin_strexd(value, pointer) != 0);
	return old;
}

uint64_t beOsAtomicCompareAndSwap64(volatile uint64_t *pointer, uint64_t compare, uint64_t swap)
{
	uint64_t old;

	do {
		old = __builtin_ldrexd(pointer);
	} while (old == compare && __builtin_strexd(swap, pointer) != 0);
	return old;
}

int (*g_beClibPrintf)(const char *format, ...) = sceClibPrintf;
int (*g_beClibSnprintf)(char *destination, SceSize size, const char *format, ...) = sceClibSnprintf;
int (*g_beClibVprintf)(const char *format, va_list arguments) = sceClibVprintf;
int (*g_beClibVsnprintf)(char *destination, SceSize size, const char *format, va_list arguments) = sceClibVsnprintf;
void (*g_beClibFlush)(void) = beOsFlush;
void *(*g_beClibMemcpy)(void *destination, const void *source, SceSize size) = sceClibMemcpy_safe;
void *(*g_beClibMemmove)(void *destination, const void *source, SceSize size) = sceClibMemmove;
void *(*g_beClibMemset)(void *destination, int value, SceSize size) = sceClibMemset;
int (*g_beClibMemcmp)(const void *left, const void *right, SceSize size) = sceClibMemcmp;
int (*g_beClibStrcmp)(const char *left, const char *right) = sceClibStrcmp;
int (*g_beClibStrncmp)(const char *left, const char *right, SceSize count) = sceClibStrncmp;
char *(*g_beClibStrncpy)(char *destination, const char *source, SceSize count) = sceClibStrncpy;
char *(*g_beClibStrncat)(char *destination, const char *source, SceSize count) = sceClibStrncat;
SceSize (*g_beClibStrlen)(const char *string) = beOsStrlen;
int (*g_beClibStrncasecmp)(const char *left, const char *right, SceSize count) = sceClibStrncasecmp;
char *(*g_beClibStrchr)(const char *string, int value) = sceClibStrchr;
char *(*g_beClibStrrchr)(const char *string, int value) = sceClibStrrchr;
int (*g_beClibAtoi)(const char *string) = beOsAtoi;
int (*g_beClibIslower)(int value) = beOsIslower;
int (*g_beClibToupper)(int value) = beOsToupper;
int (*g_beClibAbs)(int value) = beOsAbs;

static char s_condPoolFirst = 1;
static char s_mutexPoolFirst = 1;
static SceKernelLwCondWork s_condPool[BE_OS_SYNC_OBJECT_MAX];
static char s_condUsed[BE_OS_SYNC_OBJECT_MAX];
static SceKernelLwMutexWork s_mutexPool[BE_OS_SYNC_OBJECT_MAX];
static char s_mutexUsed[BE_OS_SYNC_OBJECT_MAX];
SceKernelLwMutexWork *g_beOsMutexPool = s_mutexPool;
static int s_threadAffinity = BE_OS_THREAD_AFFINITY_DEFAULT;

int beOsCondCreate(int mutex)
{
	SceKernelLwMutexWork *mutexPool;
	SceKernelLwCondWork *work;
	int index;

	if (s_condPoolFirst == 1) {
		mutexPool = g_beOsMutexPool;
		work = s_condPool;
		for (index = 0; index < BE_OS_SYNC_OBJECT_MAX; index++)
			s_condUsed[index] = 0;
		s_condPoolFirst = 0;
		index = 0;
	} else {
		for (index = 0; index < BE_OS_SYNC_OBJECT_MAX; index++) {
			if (s_condUsed[index] != 1)
				break;
		}
		if (index == BE_OS_SYNC_OBJECT_MAX)
			return -1;
		mutexPool = g_beOsMutexPool;
		work = &s_condPool[index];
	}

	if (sceKernelCreateLwCond(work, "SceBeCond", 0x2000, &mutexPool[mutex], 0) != 0)
		return -1;
	s_condUsed[index] = 1;
	return index;
}

int beOsCondBroadcast(int cond)
{
	return sceKernelSignalLwCondAll(&s_condPool[cond]);
}

int beOsCondSignal(int cond)
{
	return sceKernelSignalLwCond(&s_condPool[cond]);
}

int beOsCondWait(int cond, int mutex)
{
	return sceKernelWaitLwCond(&s_condPool[cond], 0);
}

int beOsCondTimedWait(int cond, int mutex, unsigned int timeoutMs)
{
	SceKernelLwCondWork *work = &s_condPool[cond];
	SceUInt32 timeout;

	if (timeoutMs == 0)
		return sceKernelWaitLwCond(work, 0);
	timeout = timeoutMs * 1000;
	return sceKernelWaitLwCond(work, &timeout);
}

void beOsCondDelete(int cond)
{
	sceKernelDeleteLwCond(&s_condPool[cond]);
	s_condUsed[cond] = 0;
}

int beOsMutexCreate(void)
{
	SceKernelLwMutexWork *work;
	int index;

	if (s_mutexPoolFirst == 1) {
		work = s_mutexPool;
		for (index = 0; index < BE_OS_SYNC_OBJECT_MAX; index++)
			s_mutexUsed[index] = 0;
		s_mutexPoolFirst = 0;
		index = 0;
	} else {
		for (index = 0; index < BE_OS_SYNC_OBJECT_MAX; index++) {
			if (s_mutexUsed[index] != 1)
				break;
		}
		if (index == BE_OS_SYNC_OBJECT_MAX)
			return -1;
		work = &s_mutexPool[index];
	}

	if (sceKernelCreateLwMutex(work, "SceBeMutex", 0x2002, 0, 0) != 0)
		return -1;
	s_mutexUsed[index] = 1;
	return index;
}

int beOsMutexLock(int mutex)
{
	return sceKernelLockLwMutex(&s_mutexPool[mutex], 1, 0);
}

int beOsMutexTimedLock(int mutex, unsigned int timeoutMs)
{
	SceKernelLwMutexWork *work = &s_mutexPool[mutex];
	SceUInt32 timeout;

	if (timeoutMs == 0)
		return sceKernelLockLwMutex(work, 1, 0);
	timeout = timeoutMs * 1000;
	return sceKernelLockLwMutex(work, 1, &timeout);
}

int beOsMutexTryLock(int mutex)
{
	return sceKernelTryLockLwMutex(&s_mutexPool[mutex], 1) == 0;
}

int beOsMutexUnlock(int mutex)
{
	return sceKernelUnlockLwMutex(&s_mutexPool[mutex], 1);
}

void beOsMutexDelete(int mutex)
{
	sceKernelDeleteLwMutex(&s_mutexPool[mutex]);
	s_mutexUsed[mutex] = 0;
}

void beOsSetThreadAffinity(int affinity)
{
	s_threadAffinity = affinity;
}

SceUID beOsThreadCreate(const char *name, BeOsThreadEntry entry, void *arg, SceSize stackSize)
{
	SceUID thread;

	if (s_threadAffinity == BE_OS_THREAD_AFFINITY_DEFAULT)
		thread = sceKernelCreateThread(name, entry, 191, stackSize, 0, s_threadAffinity, 0);
	else
		thread = sceKernelCreateThread(name, entry, 127, stackSize, 0, s_threadAffinity, 0);
	sceKernelStartThread(thread, sizeof(arg), &arg);
	return thread;
}

SceUID beOsThreadCreateDetached(const char *name, BeOsThreadEntry entry, void *arg, SceSize stackSize)
{
	SceUID thread;

	if (s_threadAffinity == BE_OS_THREAD_AFFINITY_DEFAULT)
		thread = sceKernelCreateThread(name, entry, 191, stackSize, 0, s_threadAffinity, 0);
	else
		thread = sceKernelCreateThread(name, entry, 127, stackSize, 0, s_threadAffinity, 0);
	sceKernelStartThread(thread, sizeof(arg), &arg);
	return thread;
}

SceUID beOsGetThreadId(void)
{
	return sceKernelGetThreadId();
}

int beOsSetThreadPriority(SceUID thread, int priority)
{
	return sceKernelChangeThreadPriority(thread, priority);
}

int beOsSleepMs(unsigned int ms)
{
	return sceKernelDelayThread(ms * 1000);
}

int beOsSleepUs(unsigned int us)
{
	return sceKernelDelayThread(us);
}

int beOsThreadJoin(SceUID thread)
{
	SceInt32 exitStatus;
	SceKernelThreadInfo info;

	info.size = sizeof(info);
	if (sceKernelGetThreadInfo(thread, &info) < 0)
		return 0;
	if (sceKernelWaitThreadEnd(thread, &exitStatus, 0) < 0)
		return 0;
	if (sceKernelDeleteThread(thread) != 0)
		return 0;
	return 1;
}

int beOsThreadDetach(SceUID thread)
{
	return 1;
}

SceUInt64 beOsGetTimeUs(void)
{
	return sceKernelGetProcessTimeWide();
}

int64_t beOsGetTimeMs(void)
{
	return sceKernelGetProcessTimeWide() / 1000;
}

int beOsGetLocalTime(BeOsDateTime *time)
{
	SceDateTime now;

	if (sceRtcGetCurrentClockLocalTime(&now) != 0)
		return 0;
	time->year = now.year;
	time->month = now.month;
	time->day = now.day;
	time->hour = now.hour;
	time->minute = now.minute;
	time->second = now.second;
	time->microsecond = now.microsecond;
	return 1;
}
