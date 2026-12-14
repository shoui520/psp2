/*
 * Helpers for MP4 fields: byte order, packed language codes, time scales and clock times.
 */
#include <std/ctype.h>
#include <datetime/datetime.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler_byte_order.h"
#include "videoprofiler_error.h"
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

/* reads the box header at data; boxes of a type not listed are refused */
int VideoProfilerParseMp4BoxHeader(const void *data, VideoProfilerMp4BoxHeader *header)
{
	const SceUChar8 *bytes = (const SceUChar8 *)data;
	int ret = 0;
	SceUInt32 size = 0;
	SceUInt32 type = 0;
	SceUInt64 largeSize = 0;

	VideoProfilerReverseBytes(&size, bytes, sizeof(size));
	VideoProfilerReverseBytes(&type, bytes + 4, sizeof(type));
	header->type = type;
	if (size == 1) {
		VideoProfilerReverseBytes(&largeSize, bytes + 8, sizeof(largeSize));
		header->size = largeSize;
	} else {
		header->size = size;
	}

	switch (type) {
	case VIDEO_PROFILER_FOURCC('3', 'D', 'D', 'S'):
	case VIDEO_PROFILER_FOURCC('3', 'S', 'T', 'G'):
	case VIDEO_PROFILER_FOURCC('3', 'S', 'T', 'P'):
	case VIDEO_PROFILER_FOURCC('A', 'P', 'R', 'F'):
	case VIDEO_PROFILER_FOURCC('B', 'K', 'S', 'F'):
	case VIDEO_PROFILER_FOURCC('B', 'P', 'R', 'F'):
	case VIDEO_PROFILER_FOURCC('D', 'T', 'B', 'K'):
	case VIDEO_PROFILER_FOURCC('E', 'P', 'U', 'B'):
	case VIDEO_PROFILER_FOURCC('F', 'P', 'R', 'F'):
	case VIDEO_PROFILER_FOURCC('L', 'B', 'I', 'N'):
	case VIDEO_PROFILER_FOURCC('L', 'I', 'C', 'I'):
	case VIDEO_PROFILER_FOURCC('M', 'D', 'S', 'T'):
	case VIDEO_PROFILER_FOURCC('M', 'T', 'D', 'F'):
	case VIDEO_PROFILER_FOURCC('M', 'T', 'D', 'T'):
	case VIDEO_PROFILER_FOURCC('M', 'T', 'H', 'D'):
	case VIDEO_PROFILER_FOURCC('M', 'T', 'S', 'D'):
	case VIDEO_PROFILER_FOURCC('M', 'T', 'S', 'M'):
	case VIDEO_PROFILER_FOURCC('M', 'V', 'P', 'L'):
	case VIDEO_PROFILER_FOURCC('P', 'N', 'G', ' '):
	case VIDEO_PROFILER_FOURCC('P', 'P', 'R', 'F'):
	case VIDEO_PROFILER_FOURCC('P', 'R', 'O', 'F'):
	case VIDEO_PROFILER_FOURCC('P', 'S', 'S', '1'):
	case VIDEO_PROFILER_FOURCC('R', 'T', 'P', ' '):
	case VIDEO_PROFILER_FOURCC('S', 'E', 'C', 'M'):
	case VIDEO_PROFILER_FOURCC('S', 'T', 'G', 'S'):
	case VIDEO_PROFILER_FOURCC('T', 'G', 'V', 'C'):
	case VIDEO_PROFILER_FOURCC('U', 'A', 'S', 'I'):
	case VIDEO_PROFILER_FOURCC('U', 'S', 'M', 'T'):
	case VIDEO_PROFILER_FOURCC('V', 'P', 'R', 'F'):
	case VIDEO_PROFILER_FOURCC('X', 'M', 'D', 'F'):
	case VIDEO_PROFILER_FOURCC('Z', 'P', 'C', 'K'):
	case VIDEO_PROFILER_FOURCC('a', 'v', 'c', '1'):
	case VIDEO_PROFILER_FOURCC('a', 'v', 'c', 'C'):
	case VIDEO_PROFILER_FOURCC('c', 'o', '6', '4'):
	case VIDEO_PROFILER_FOURCC('c', 't', 't', 's'):
	case VIDEO_PROFILER_FOURCC('d', 'i', 'n', 'f'):
	case VIDEO_PROFILER_FOURCC('d', 'r', 'e', 'f'):
	case VIDEO_PROFILER_FOURCC('e', 'd', 't', 's'):
	case VIDEO_PROFILER_FOURCC('e', 'l', 's', 't'):
	case VIDEO_PROFILER_FOURCC('e', 'n', 'c', 'a'):
	case VIDEO_PROFILER_FOURCC('e', 'n', 'c', 'm'):
	case VIDEO_PROFILER_FOURCC('e', 'n', 'c', 's'):
	case VIDEO_PROFILER_FOURCC('e', 'n', 'c', 't'):
	case VIDEO_PROFILER_FOURCC('e', 'n', 'c', 'v'):
	case VIDEO_PROFILER_FOURCC('e', 's', 'd', 's'):
	case VIDEO_PROFILER_FOURCC('f', 'r', 'e', 'e'):
	case VIDEO_PROFILER_FOURCC('f', 'r', 'm', 'a'):
	case VIDEO_PROFILER_FOURCC('f', 't', 'y', 'p'):
	case VIDEO_PROFILER_FOURCC('h', 'd', 'l', 'r'):
	case VIDEO_PROFILER_FOURCC('h', 'i', 'n', 't'):
	case VIDEO_PROFILER_FOURCC('h', 'm', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('i', 'o', 'd', 's'):
	case VIDEO_PROFILER_FOURCC('m', 'd', 'a', 't'):
	case VIDEO_PROFILER_FOURCC('m', 'd', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('m', 'd', 'i', 'a'):
	case VIDEO_PROFILER_FOURCC('m', 'd', 'r', 'i'):
	case VIDEO_PROFILER_FOURCC('m', 'e', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('m', 'e', 't', 'a'):
	case VIDEO_PROFILER_FOURCC('m', 'f', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('m', 'f', 'r', 'a'):
	case VIDEO_PROFILER_FOURCC('m', 'f', 'r', 'o'):
	case VIDEO_PROFILER_FOURCC('m', 'i', 'n', 'f'):
	case VIDEO_PROFILER_FOURCC('m', 'o', 'o', 'f'):
	case VIDEO_PROFILER_FOURCC('m', 'o', 'o', 'v'):
	case VIDEO_PROFILER_FOURCC('m', 'p', '4', 'a'):
	case VIDEO_PROFILER_FOURCC('m', 'p', '4', 's'):
	case VIDEO_PROFILER_FOURCC('m', 'p', '4', 'v'):
	case VIDEO_PROFILER_FOURCC('m', 'p', 'o', 'd'):
	case VIDEO_PROFILER_FOURCC('m', 'v', 'e', 'x'):
	case VIDEO_PROFILER_FOURCC('m', 'v', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('n', 'm', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('s', 'i', 'n', 'f'):
	case VIDEO_PROFILER_FOURCC('s', 'm', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('s', 't', 'b', 'l'):
	case VIDEO_PROFILER_FOURCC('s', 't', 'c', 'o'):
	case VIDEO_PROFILER_FOURCC('s', 't', 's', 'c'):
	case VIDEO_PROFILER_FOURCC('s', 't', 's', 'd'):
	case VIDEO_PROFILER_FOURCC('s', 't', 's', 's'):
	case VIDEO_PROFILER_FOURCC('s', 't', 's', 'z'):
	case VIDEO_PROFILER_FOURCC('s', 't', 't', 's'):
	case VIDEO_PROFILER_FOURCC('s', 't', 'z', '2'):
	case VIDEO_PROFILER_FOURCC('s', 'y', 'n', 'c'):
	case VIDEO_PROFILER_FOURCC('t', 'f', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('t', 'f', 'r', 'a'):
	case VIDEO_PROFILER_FOURCC('t', 'k', 'h', 'd'):
	case VIDEO_PROFILER_FOURCC('t', 'r', 'a', 'f'):
	case VIDEO_PROFILER_FOURCC('t', 'r', 'a', 'k'):
	case VIDEO_PROFILER_FOURCC('t', 'r', 'e', 'f'):
	case VIDEO_PROFILER_FOURCC('t', 'r', 'e', 'x'):
	case VIDEO_PROFILER_FOURCC('t', 'r', 'u', 'n'):
	case VIDEO_PROFILER_FOURCC('u', 'r', 'l', ' '):
	case VIDEO_PROFILER_FOURCC('u', 'r', 'n', ' '):
	case VIDEO_PROFILER_FOURCC('u', 'u', 'i', 'd'):
	case VIDEO_PROFILER_FOURCC('v', 'm', 'h', 'd'):
		break;
	default:
		ret = VIDEO_PROFILER_ERROR_UNKNOWN_BOX;
		break;
	}
	return ret;
}
