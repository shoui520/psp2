/*
 * Starting the module with the caller's file functions and memory, and the mutexes its MP4
 * code locks.
 */
#include <rtc.h>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include <common/char_encoding.h>
#include <allocator/heap_allocator.h>
#include <thread/thread.h>

#include "videoprofiler_error.h"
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

int VideoProfilerReverseElements(void *to, const void *from, int count, int size)
{
	SceUInt8 *out = (SceUInt8 *)to;
	const SceUInt8 *in = (const SceUInt8 *)from;

	for (int i = 0; i < count; i++) {
		const SceUInt8 *end = &in[size];

		for (int j = 0; j < size; j++)
			*out++ = *--end;
		in = &in[size];
	}
	return 0;
}

int VideoProfilerUtf8ToUtf16Be(const char *utf8, int, void *utf16, SceUInt32 *length)
{
	paf::string text;
	paf::wstring converted;
	SceUInt8 *out = (SceUInt8 *)utf16;
	const SceUInt8 *in;
	int count;
	SceUInt32 copied;

	text += utf8;
	paf::common::Utf8ToUtf16(text, &converted, 0);
	sce_paf_memset(utf16, 0, *length * sizeof(SceWChar16));
	count = *length - 1;
	in = (const SceUInt8 *)converted.c_str();
	for (int i = count; i > 0; i--) {
		out[0] = in[1];
		out[1] = in[0];
		in = &in[2];
		out = &out[2];
	}
	copied = converted.length();
	if (copied > (SceUInt32)count)
		copied = count;
	*length = copied;
	return 0;
}

int VideoProfilerUtf16BeToUtf8(const void *utf16, int length, char *utf8, SceSize *size)
{
	SceSize bufferSize = length * sizeof(SceWChar16) + sizeof(SceWChar16);
	SceUInt8 *buffer = (SceUInt8 *)_ZnajPN3paf6memory13HeapAllocatorE(bufferSize, VideoProfilerGetHeap());
	const SceUInt8 *in = (const SceUInt8 *)utf16;
	SceUInt8 *out;

	if (buffer == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	sce_paf_memset(buffer, 0, bufferSize);
	out = buffer;
	for (int i = length; i > 0; i--) {
		out[0] = in[1];
		out[1] = in[0];
		in = &in[2];
		out = &out[2];
	}

	paf::string converted;
	paf::wstring text;

	text.append((const wchar_t *)buffer, sce_paf_wcslen((const wchar_t *)buffer));

	paf::common::Utf16ToUtf8(text, &converted);
	sce_paf_memset(utf8, 0, *size);
	sce_paf_strncpy(utf8, converted.c_str(), *size - 1);
	*size = sce_paf_strlen(utf8);
	if (buffer != NULL)
		delete[] buffer;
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
