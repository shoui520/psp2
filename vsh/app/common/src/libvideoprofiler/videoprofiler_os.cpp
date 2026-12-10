/*
 * Starting the module with the caller's file functions and memory, and the mutexes its MP4
 * code locks.
 */
#include <rtc.h>
#include <std/stdio.h>
#include <thread/thread.h>

#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_os.h"

/* file: the caller's file functions, or NULL; heap: the caller's heap, or NULL */
int VideoProfilerInitialize(const VideoProfilerFileHooks *file, paf::memory::HeapAllocator *heap)
{
	VideoProfilerSetHeap(heap);
	VideoProfilerSetFileHooks(file);
	return 0;
}

int VideoProfilerInitializeWithMemoryHooks(const VideoProfilerFileHooks *file,
					   const VideoProfilerMemoryHooks *memory)
{
	VideoProfilerSetMemoryHooks(memory, 0x400000);
	VideoProfilerSetFileHooks(file);
	return 0;
}

int VideoProfilerTerminate(void)
{
	return 0;
}

/* the mutex is named _3ms_m<id> */
int VideoProfilerMutexCreate(paf::thread::Mutex **mutex, int, char id)
{
	if (mutex == NULL)
		return VIDEO_PROFILER_OS_ERROR_INVALID_ARGUMENT;

	char name[8] = "";
	sce_paf_snprintf(name, sizeof(name), "%4s_%1s%1x", "_3ms", "m", (char)(id & 0xF));
	*mutex = new paf::thread::Mutex(name, 0);
	return 0;
}

int VideoProfilerMutexDelete(paf::thread::Mutex *mutex)
{
	if (mutex == NULL)
		return VIDEO_PROFILER_OS_ERROR_INVALID_ARGUMENT;
	delete mutex;
	return 0;
}

int VideoProfilerMutexLock(paf::thread::Mutex *mutex)
{
	if (mutex == NULL)
		return VIDEO_PROFILER_OS_ERROR_INVALID_ARGUMENT;
	mutex->Lock();
	return 0;
}

int VideoProfilerMutexUnlock(paf::thread::Mutex *mutex)
{
	if (mutex == NULL)
		return VIDEO_PROFILER_OS_ERROR_INVALID_ARGUMENT;
	mutex->Unlock();
	return 0;
}

void SceVideoProfiler_78B80574(void)
{
}

int SceVideoProfiler_4D7B2329(void)
{
	return 0;
}

int SceVideoProfiler_B7D95FD6(void)
{
	return 0;
}

int SceVideoProfiler_DABDCB5C(void)
{
	return 0;
}

int SceVideoProfiler_831282BE(void)
{
	return 0;
}

int SceVideoProfiler_9E3DB33A(void)
{
	return 0;
}

int SceVideoProfiler_1E2AD41A(void)
{
	return 0;
}

int VideoProfilerSleep(int milliseconds)
{
	paf::thread::Sleep(milliseconds);
	return 0;
}

int VideoProfilerGetCurrentTick(SceRtcTick *tick)
{
	return sceRtcGetCurrentTick(tick);
}

int VideoProfilerSetTick(SceDateTime *time, const SceRtcTick *tick)
{
	return sceRtcSetTick(time, tick);
}

int VideoProfilerConvertUtcToLocalTime(const SceRtcTick *utc, SceRtcTick *localTime)
{
	return sceRtcConvertUtcToLocalTime(utc, localTime);
}

SceUInt64 VideoProfilerRead64(const SceUInt64 *value)
{
	return *value;
}

/* stores to *value and gives what it held */
SceUInt64 VideoProfilerExchange64(SceUInt64 *value, SceUInt64 newValue)
{
	SceUInt64 oldValue = *value;

	*value = newValue;
	return oldValue;
}
