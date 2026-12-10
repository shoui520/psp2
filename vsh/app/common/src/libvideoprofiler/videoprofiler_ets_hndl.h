/*
 * The handle an ETS (transport stream) content keeps: its path and whether the file could be found.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_ETS_HNDL_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_ETS_HNDL_H

#include <scetypes.h>
#include "videoprofiler_path.h"

class VideoProfilerEtsHndl {
public:
	VideoProfilerEtsHndl(const char *path);
	int Close();
	~VideoProfilerEtsHndl();
	int Open();

	char m_path[VIDEO_PROFILER_PATH_MAX];
	int m_error;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_ETS_HNDL_H */
