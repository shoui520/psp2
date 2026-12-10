/*
 * SceVideoProfilerMp4FflHndl: an MP4 file opened through SceLibFflVuMp4.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MP4_FFL_HNDL_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MP4_FFL_HNDL_H

#include <scetypes.h>
#include <thread/thread.h>

#include "videoprofiler_path.h"

class VideoProfilerMp4FflHndl {
public:
	VideoProfilerMp4FflHndl();

	int m_state;
	char m_path[VIDEO_PROFILER_PATH_MAX];
	SceUInt32 m_reserved[21];
	int m_openError;
	int m_readError;
	SceUInt32 m_reservedMid[2];
	paf::thread::Mutex m_mutex;
	paf::thread::Mutex m_internalMutex;
	SceUInt32 m_reservedTail[2];
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MP4_FFL_HNDL_H */
