/*
 * How an MP4 file's top-level boxes are laid out, from a scan of their headers.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MP4_CHECK_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MP4_CHECK_H

#include <scetypes.h>

enum VideoProfilerMp4Layout {
	VIDEO_PROFILER_MP4_LAYOUT_NONE = 0,		/* no mdat (or a fragmented file) */
	VIDEO_PROFILER_MP4_LAYOUT_MOOV_FIRST = 1,	/* moov before mdat: playable as it downloads */
	VIDEO_PROFILER_MP4_LAYOUT_MDAT_FIRST = 2,
	VIDEO_PROFILER_MP4_LAYOUT_INVALID = 3		/* not starting with ftyp */
};

struct VideoProfilerMp4Scan {
	int layout;			/* VideoProfilerMp4Layout */
	SceUInt32 moovSize;
};

int VideoProfilerScanMp4(const char *path, SceUInt64 fileSize, SceUInt64,
			 VideoProfilerMp4Scan *scan);
int VideoProfilerGetMp4Layout(const char *path, SceUInt64 fileSize, SceUInt64 reserved,
			      int *layout);

extern "C" {
/* exported and called by nothing: it only checks its three pointers */
int SceVideoProfiler_7CA0C5D0(void *first, void *second, void *third);
}

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MP4_CHECK_H */
