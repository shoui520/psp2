/*
 * Helpers for MP4 fields: byte order, packed language codes, time scales and clock times.
 */
#include <std/ctype.h>
#include <datetime/datetime.h>
#include <memory/heap_allocator.h>

#include "videoprofiler_byte_order.h"
#include "videoprofiler_memory.h"

/* system languages and their ISO 639-2/T codes, packed as in an mdhd box */
struct LanguageCode {
	int language;
	SceUInt16 code;
};

#define PACK_LANGUAGE(a, b, c)	((((a) - 0x60) << 10) | (((b) - 0x60) << 5) | ((c) - 0x60))

static const LanguageCode s_languageCodes[] = {
	{ 1, PACK_LANGUAGE('j', 'p', 'n') },
	{ 2, PACK_LANGUAGE('e', 'n', 'g') },
	{ 3, PACK_LANGUAGE('f', 'r', 'a') },
	{ 4, PACK_LANGUAGE('s', 'p', 'a') },
	{ 5, PACK_LANGUAGE('d', 'e', 'u') },
	{ 6, PACK_LANGUAGE('i', 't', 'a') },
	{ 7, PACK_LANGUAGE('n', 'l', 'd') },
	{ 8, PACK_LANGUAGE('p', 'o', 'r') },
	{ 9, PACK_LANGUAGE('d', 'a', 'n') },
	{ 10, PACK_LANGUAGE('s', 'w', 'e') },
	{ 11, PACK_LANGUAGE('f', 'i', 'n') },
	{ 12, PACK_LANGUAGE('n', 'o', 'r') },
	{ 13, PACK_LANGUAGE('p', 'o', 'l') },
	{ 14, PACK_LANGUAGE('r', 'u', 's') },
	{ 15, PACK_LANGUAGE('k', 'o', 'r') },
	{ 16, PACK_LANGUAGE('z', 'h', 'o') },
	{ 17, PACK_LANGUAGE('t', 'u', 'r') },
	{ 18, PACK_LANGUAGE('u', 'n', 'd') },
};

void VideoProfilerSplitTime(SceUInt32 time, SceUInt32 unit, SceUInt32 *hours,
			    SceUInt32 *minutes, SceUInt32 *seconds)
{
	SceUInt32 hour = 3600 * unit;
	SceUInt32 minute = 60 * unit;

	*hours = time / hour;
	*minutes = (time - *hours * hour) / minute;
	*seconds = (time - *hours * hour - *minutes * minute) / unit;
}

void VideoProfilerNop(void)
{
}

void VideoProfilerGetLanguageFromCode(SceUInt16 code, int *language)
{
	*language = VIDEO_PROFILER_LANGUAGE_UNKNOWN;
	for (SceUInt32 i = 0; i < 18; i++) {
		if (s_languageCodes[i].code == code) {
			*language = s_languageCodes[i].language;
			return;
		}
	}
}

void VideoProfilerGetCodeFromLanguage(int language, SceUInt16 *code)
{
	for (SceUInt32 i = 0; i < 18; i++) {
		if (s_languageCodes[i].language == language) {
			*code = s_languageCodes[i].code;
			return;
		}
	}
}

int VideoProfilerFindTableValue(const VideoProfilerTableEntry *table, int id, int *value)
{
	for (; table->value != 0; table++) {
		if (table->id == id) {
			*value = table->value;
			return 1;
		}
	}
	return 0;
}

void VideoProfilerUnpackLanguageCode(SceUInt16 code, char *name, SceUInt32 size)
{
	if (name == NULL || size < 4)
		return;
	for (SceUInt32 i = 0; i < 3; i++)
		name[2 - i] = ((code >> (5 * i)) & 0x1F) + 0x60;
	name[3] = '\0';
}

SceInt64 *VideoProfilerConvertTimeScale(SceUInt64 time, SceUInt32 fromScale, SceUInt32 toScale,
					SceInt64 *converted)
{
	*converted = (double)toScale / (double)fromScale * (double)time;
	return converted;
}

void VideoProfilerSwapBytePairs(void *to, const void *from, int count)
{
	SceUChar8 *dst = (SceUChar8 *)to;
	const SceUChar8 *src = (const SceUChar8 *)from;

	if (count > 0) {
		do {
			count--;
			dst[0] = src[1];
			dst[1] = src[0];
			src += 2;
			dst += 2;
		} while (count != 0);
	}
}

void VideoProfilerReverseBytes(void *to, const void *from, int size)
{
	SceUChar8 *dst = (SceUChar8 *)to + size - 1;
	const SceUChar8 *src = (const SceUChar8 *)from;

	for (; size > 0; size--)
		*dst-- = *src++;
}

void VideoProfilerCopyUpper(char *to, const char *from, int size)
{
	if (size > 0) {
		for (int i = size; i != 0; i--)
			*to++ = sce_paf_toupper(*from++);
	}
}

static SceUInt64 GetMicrosecondOfDay(const paf::datetime::DateTime *time)
{
	return time->m_hour * 3600000000ULL + time->m_minute * 60000000ULL +
	       time->m_second * 1000000ULL + time->m_microsecond;
}

/* microseconds from one time of day to another */
int VideoProfilerGetTimeDifference(const paf::datetime::DateTime *from,
				   const paf::datetime::DateTime *to)
{
	return GetMicrosecondOfDay(to) - GetMicrosecondOfDay(from);
}

paf::datetime::DateTime VideoProfilerGetLocalTime(void)
{
	return paf::datetime::DateTime::Now();
}

size_t VideoProfilerGetFreeHeapSize(void)
{
	return GetGlobalHeapAllocator()->GetFreeSize();
}
