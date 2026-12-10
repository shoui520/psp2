/*
 * SceVideoProfilerMp4FflHndl: the profiler's use of SceLibFflVuMp4.
 */
#include "ffl_vu_mp4.h"
#include "videoprofiler_error.h"

struct FflErrorMapping {
	int fflError;
	int error;
};

int VideoProfilerConvertFflError(int error)
{
	const FflErrorMapping mappings[] = {
		{ 0, 0 },
		{ FFL_VU_MP4_ERROR_INVALID_ARGUMENT, VIDEO_PROFILER_ERROR_INVALID_ARGUMENT },
		{ FFL_VU_MP4_ERROR_NOT_READY, VIDEO_PROFILER_ERROR_NOT_READY },
		{ FFL_VU_MP4_ERROR_NO_MEMORY, VIDEO_PROFILER_ERROR_NO_MEMORY },
		{ FFL_VU_MP4_ERROR_INTERNAL, VIDEO_PROFILER_ERROR_INTERNAL },
		{ FFL_VU_MP4_ERROR_NOT_AVAILABLE, VIDEO_PROFILER_ERROR_NOT_AVAILABLE },
		{ FFL_VU_MP4_ERROR_FAILED, VIDEO_PROFILER_ERROR_FAILED },
		{ FFL_VU_MP4_ERROR_TOO_LARGE, VIDEO_PROFILER_ERROR_TOO_LARGE },
		{ FFL_VU_MP4_ERROR_FATAL, VIDEO_PROFILER_ERROR_FAILED }
	};
	int ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	for (int i = 0; i < (int)(sizeof(mappings) / sizeof(mappings[0])); i++) {
		if (mappings[i].fflError == error) {
			ret = mappings[i].error;
			break;
		}
	}
	return ret;
}
