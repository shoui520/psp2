/*
 * An ETS content's handle: opening it only asks whether the file is there.
 */
#include <scetypes.h>
#include <std/string.h>
#include "videoprofiler_error.h"
#include "videoprofiler_file.h"
#include "videoprofiler_ets_hndl.h"

VideoProfilerEtsHndl::VideoProfilerEtsHndl(const char *path)
	: m_error(0)
{
	if (sce_paf_strlen(path) + 1 <= sizeof(m_path)) {
		sce_paf_strncpy(m_path, path, sce_paf_strlen(path));
		m_path[sce_paf_strlen(path)] = '\0';
	}
}

int VideoProfilerEtsHndl::Close()
{
	return 0;
}

VideoProfilerEtsHndl::~VideoProfilerEtsHndl()
{
}

int VideoProfilerEtsHndl::Open()
{
	VideoProfilerFileStat stat;
	int error;

	error = g_videoProfilerFileGetstat(m_path, &stat);
	if (error != 0)
		m_error = VIDEO_PROFILER_ERROR_FAILED;
	return m_error;
}
