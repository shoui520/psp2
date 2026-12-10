/*
 * The memory and string functions the FFL MP4 reader is given: each takes the reader's
 * context first, and sizes as 64 bits.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_FFL_CALLBACK_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_FFL_CALLBACK_H

#include <scetypes.h>

void *VideoProfilerFflMalloc(void *context, SceUInt64 size);
void VideoProfilerFflFree(void *context, void *ptr);
int VideoProfilerFflStrncmp(void *context, const char *string1, const char *string2,
			    SceUInt64 count);
char *VideoProfilerFflStrncpy(void *context, char *dst, SceUInt64 dstSize, const char *src,
			      SceUInt64 count);
int VideoProfilerFflMemcmp(void *context, const void *buffer1, const void *buffer2,
			   SceUInt64 count);
void *VideoProfilerFflMemcpy(void *context, void *dst, SceUInt64 dstSize, const void *src,
			     SceUInt64 count);
void *VideoProfilerFflMemmove(void *context, void *dst, SceUInt64 dstSize, const void *src,
			      SceUInt64 count);
void *VideoProfilerFflMemset(void *context, void *dst, int c, SceUInt64 count);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_FFL_CALLBACK_H */
