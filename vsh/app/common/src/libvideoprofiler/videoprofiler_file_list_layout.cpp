/*
 * The file lists of the folder layouts: each makes its list from the video's path with the
 * path class of that layout.
 */
#include <scetypes.h>
#include <allocator/heap_allocator.h>
#include "videoprofiler_file_list.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_path.h"

VideoProfilerTpgFileList::VideoProfilerTpgFileList(const char *path)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerTpgPath(path);
}

VideoProfilerTpgFileList::~VideoProfilerTpgFileList()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}

VideoProfilerJpgFileList::VideoProfilerJpgFileList(const char *path)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerJpgPath(path);
}

VideoProfilerJpgFileList::~VideoProfilerJpgFileList()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}

VideoProfilerMpeFileList::VideoProfilerMpeFileList(const char *path)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerMpePath(path);
}

VideoProfilerM4tFileList::VideoProfilerM4tFileList(const char *path)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerM4tPath(path);
}

VideoProfilerM4tFileList::~VideoProfilerM4tFileList()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}

VideoProfilerSrtFileList::VideoProfilerSrtFileList(const char *path)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerSrtPath(path);
}

VideoProfilerSrtFileList::~VideoProfilerSrtFileList()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}
