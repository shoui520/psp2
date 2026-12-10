/*
 * The module's start and the mutexes of its MP4 code.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_OS_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_OS_H

#include <rtc.h>

#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"

namespace paf {
namespace thread {
class Mutex;
}
}

/* the mutex functions' own error */
#define VIDEO_PROFILER_OS_ERROR_INVALID_ARGUMENT	4

int VideoProfilerInitialize(const VideoProfilerFileHooks *file, paf::memory::HeapAllocator *heap);
int VideoProfilerInitializeWithMemoryHooks(const VideoProfilerFileHooks *file,
					   const VideoProfilerMemoryHooks *memory);
int VideoProfilerTerminate(void);
int VideoProfilerMutexCreate(paf::thread::Mutex **mutex, int, char id);
int VideoProfilerMutexDelete(paf::thread::Mutex *mutex);
int VideoProfilerMutexLock(paf::thread::Mutex *mutex);
int VideoProfilerMutexUnlock(paf::thread::Mutex *mutex);

int VideoProfilerSleep(int milliseconds);
int VideoProfilerGetCurrentTick(SceRtcTick *tick);
int VideoProfilerSetTick(SceDateTime *time, const SceRtcTick *tick);
int VideoProfilerConvertUtcToLocalTime(const SceRtcTick *utc, SceRtcTick *localTime);
SceUInt64 VideoProfilerRead64(const SceUInt64 *value);
SceUInt64 VideoProfilerExchange64(SceUInt64 *value, SceUInt64 newValue);

/* count elements of size bytes, each with its bytes reversed */
int VideoProfilerReverseElements(void *to, const void *from, int count, int size);
/* utf8 as at most *length - 1 big-endian UTF-16 characters; *length becomes the count copied */
int VideoProfilerUtf8ToUtf16Be(const char *utf8, int, void *utf16, SceUInt32 *length);
/* length big-endian UTF-16 characters as UTF-8 in *size bytes; *size becomes its length */
int VideoProfilerUtf16BeToUtf8(const void *utf16, int length, char *utf8, SceSize *size);

extern "C" {
/* exported, and called by nothing in the module: what they stand for is unknown */
void SceVideoProfiler_78B80574(void);
int SceVideoProfiler_4D7B2329(void);
int SceVideoProfiler_B7D95FD6(void);
int SceVideoProfiler_DABDCB5C(void);
int SceVideoProfiler_831282BE(void);
int SceVideoProfiler_9E3DB33A(void);
int SceVideoProfiler_1E2AD41A(void);
}

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_OS_H */
