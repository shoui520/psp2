/*
 * Helpers for MP4 fields: byte order, packed language codes, time scales and clock times.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_BYTE_ORDER_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_BYTE_ORDER_H

#include <scetypes.h>

namespace paf {
namespace datetime {
class DateTime;
}
}

/* an id/value pair of a table that ends with a value of 0 */
struct VideoProfilerTableEntry {
	int id;
	int value;
};

#define VIDEO_PROFILER_FOURCC(a, b, c, d) \
	(((SceUInt32)(a) << 24) | ((SceUInt32)(b) << 16) | ((SceUInt32)(c) << 8) | (SceUInt32)(d))

/* the header in front of each MP4 box */
struct VideoProfilerMp4BoxHeader {
	SceUInt32 type;
	SceUInt64 size;		/* the whole box, header included */
};

/* a system language unknown to the MP4 language table */
#define VIDEO_PROFILER_LANGUAGE_UNKNOWN	19
/* the language a file's own items fall back to */
#define VIDEO_PROFILER_LANGUAGE_ENGLISH	2

void VideoProfilerSplitTime(SceUInt32 time, SceUInt32 unit, SceUInt32 *hours,
			    SceUInt32 *minutes, SceUInt32 *seconds);
void VideoProfilerNop(void);
void VideoProfilerGetLanguageFromCode(SceUInt16 code, int *language);
void VideoProfilerGetCodeFromLanguage(int language, SceUInt16 *code);
int VideoProfilerFindTableValue(const VideoProfilerTableEntry *table, int id, int *value);
void VideoProfilerUnpackLanguageCode(SceUInt16 code, char *name, SceUInt32 size);
SceInt64 *VideoProfilerConvertTimeScale(SceUInt64 time, SceUInt32 fromScale, SceUInt32 toScale,
					SceInt64 *converted);
/* count pairs of bytes, each pair swapped */
void VideoProfilerSwapBytePairs(void *to, const void *from, int count);
/* size bytes in reverse order */
void VideoProfilerReverseBytes(void *to, const void *from, int size);
void VideoProfilerCopyUpper(char *to, const char *from, int size);
int VideoProfilerGetTimeDifference(const paf::datetime::DateTime *from,
				   const paf::datetime::DateTime *to);
paf::datetime::DateTime VideoProfilerGetLocalTime(void);
size_t VideoProfilerGetFreeHeapSize(void);
int VideoProfilerParseMp4BoxHeader(const void *data, VideoProfilerMp4BoxHeader *header);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_BYTE_ORDER_H */
