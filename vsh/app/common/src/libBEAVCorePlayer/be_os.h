/*
 * BECore's operating-system layer: the C library table the player calls through, atomic
 * operations, pooled lightweight mutexes and condition variables, threads, sleeps and clocks.
 */
#ifndef BE_OS_H
#define BE_OS_H

#include <stdarg.h>
#include <stdint.h>
#include <scetypes.h>

/* The C library the player calls through: SceLibKernel's sceClib functions and small wrappers. */
typedef struct BeOsClib {
	int (*printf)(const char *format, ...);
	int (*snprintf)(char *destination, SceSize size, const char *format, ...);
	int (*vprintf)(const char *format, va_list arguments);
	int (*vsnprintf)(char *destination, SceSize size, const char *format, va_list arguments);
	void (*flush)(void);
	void *(*memcpy)(void *destination, const void *source, SceSize size);
	void *(*memmove)(void *destination, const void *source, SceSize size);
	void *(*memset)(void *destination, int value, SceSize size);
	int (*memcmp)(const void *left, const void *right, SceSize size);
	int (*strcmp)(const char *left, const char *right);
	int (*strncmp)(const char *left, const char *right, SceSize count);
	char *(*strncpy)(char *destination, const char *source, SceSize count);
	char *(*strncat)(char *destination, const char *source, SceSize count);
	SceSize (*strlen)(const char *string);
	int (*strncasecmp)(const char *left, const char *right, SceSize count);
	char *(*strchr)(const char *string, int value);
	char *(*strrchr)(const char *string, int value);
	int (*atoi)(const char *string);
	int (*islower)(int value);
	int (*toupper)(int value);
	int (*abs)(int value);
} BeOsClib;

extern BeOsClib g_beOsClib;

/* The calendar time beOsGetLocalTime fills. */
typedef struct BeOsDateTime {
	uint16_t year;
	uint16_t month;
	uint16_t day;
	uint16_t hour;
	uint16_t minute;
	uint16_t second;
	uint32_t microsecond;
} BeOsDateTime;

#define BE_OS_SYNC_OBJECT_MAX	1024

/* sceKernelCreateThread's CPU affinity mask: the default runs the player's threads at 191 */
#define BE_OS_THREAD_AFFINITY_DEFAULT	0x70000

void beOsFlush(void);
void beOsNop(void);
SceSize beOsStrlen(const char *string);
int beOsAtoi(const char *string);
int beOsIslower(int value);
int beOsToupper(int value);
int beOsAbs(int value);

int8_t beOsAtomicAdd8(volatile int8_t *pointer, int8_t value);
int8_t beOsAtomicIncrement8(volatile int8_t *pointer);
int8_t beOsAtomicDecrement8(volatile int8_t *pointer);
int8_t beOsAtomicExchange8(volatile int8_t *pointer, int8_t value);
int8_t beOsAtomicCompareAndSwap8(volatile int8_t *pointer, int8_t compare, int8_t swap);
int16_t beOsAtomicAdd16(volatile int16_t *pointer, int16_t value);
int16_t beOsAtomicIncrement16(volatile int16_t *pointer);
int16_t beOsAtomicDecrement16(volatile int16_t *pointer);
int16_t beOsAtomicExchange16(volatile int16_t *pointer, int16_t value);
int16_t beOsAtomicCompareAndSwap16(volatile int16_t *pointer, int16_t compare, int16_t swap);
uint32_t beOsAtomicAdd32(volatile uint32_t *pointer, int32_t value);
uint32_t beOsAtomicIncrement32(volatile uint32_t *pointer);
uint32_t beOsAtomicDecrement32(volatile uint32_t *pointer);
uint32_t beOsAtomicExchange32(volatile uint32_t *pointer, uint32_t value);
uint32_t beOsAtomicCompareAndSwap32(volatile uint32_t *pointer, uint32_t compare, uint32_t swap);
uint64_t beOsAtomicAdd64(volatile uint64_t *pointer, int64_t value);
uint64_t beOsAtomicIncrement64(volatile uint64_t *pointer);
uint64_t beOsAtomicDecrement64(volatile uint64_t *pointer);
uint64_t beOsAtomicExchange64(volatile uint64_t *pointer, uint64_t value);
uint64_t beOsAtomicCompareAndSwap64(volatile uint64_t *pointer, uint64_t compare, uint64_t swap);

int beOsCondCreate(int mutex);
int beOsCondBroadcast(int cond);
int beOsCondSignal(int cond);
int beOsCondWait(int cond, int mutex);
int beOsCondTimedWait(int cond, int mutex, unsigned int timeoutMs);
void beOsCondDelete(int cond);

int beOsMutexCreate(void);
int beOsMutexLock(int mutex);
int beOsMutexTimedLock(int mutex, unsigned int timeoutMs);
int beOsMutexTryLock(int mutex);
int beOsMutexUnlock(int mutex);
void beOsMutexDelete(int mutex);

typedef int (*BeOsThreadEntry)(SceSize argSize, void *argBlock);

void beOsSetThreadAffinity(int affinity);
SceUID beOsThreadCreate(const char *name, BeOsThreadEntry entry, void *arg, SceSize stackSize);
SceUID beOsThreadCreateDetached(const char *name, BeOsThreadEntry entry, void *arg, SceSize stackSize);
SceUID beOsGetThreadId(void);
int beOsSetThreadPriority(SceUID thread, int priority);
int beOsSleepMs(unsigned int ms);
int beOsSleepUs(unsigned int us);
int beOsThreadJoin(SceUID thread);
int beOsThreadDetach(SceUID thread);
SceUInt64 beOsGetTimeUs(void);
int64_t beOsGetTimeMs(void);
int beOsGetLocalTime(BeOsDateTime *time);

#endif
