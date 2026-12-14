/*
 * The file lists SceVideoProfiler hands out for a video: each extension the path class keeps
 * beside the video makes one path.
 */
#include <scetypes.h>
#include <allocator/heap_allocator.h>
#include "videoprofiler_file_list.h"
#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_path.h"

VideoProfilerPathFileList::VideoProfilerPathFileList(const char *path)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerPath(path);
	if (m_path != NULL && m_path->GetState() <= 0) {
		if (m_path != NULL) {
			delete m_path;
			m_path = NULL;
		}
	}
}

VideoProfilerPathFileList::~VideoProfilerPathFileList()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}

const char *const *VideoProfilerPathFileList::GetExtensions()
{
	return m_path->GetSidecarExtensions();
}

int VideoProfilerPathFileList::GetCount()
{
	int count = 0;
	const char *const *extensions = GetExtensions();

	while (*extensions != NULL) {
		extensions++;
		count++;
	}
	return count;
}

int VideoProfilerPathFileList::MakePath(const char *extension, char **path)
{
	return m_path->MakePath(NULL, extension, path);
}

int VideoProfilerPathFileList::GetPath(int index, char **path)
{
	const char *const *extensions = GetExtensions();

	if (index < GetCount())
		return m_path->MakePath(NULL, extensions[index], path);
	return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
}

VideoProfilerPathFileList::VideoProfilerPathFileList()
	: m_path(NULL)
{
}
