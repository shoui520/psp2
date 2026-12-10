/*
 * The file lists SceVideoProfiler hands out for a video: the paths of the files kept beside
 * it, made from the video's path by the path class of its recorder's folder layout.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_FILE_LIST_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_FILE_LIST_H

#include "videoprofiler.h"

class VideoProfilerPath;

class VideoProfilerPathFileList : public VideoProfilerFileList {
public:
	VideoProfilerPathFileList();
	VideoProfilerPathFileList(const char *path);
	virtual ~VideoProfilerPathFileList();
	virtual const char *const *GetExtensions();
	virtual int GetCount();
	virtual int MakePath(const char *extension, char **path);
	virtual int GetPath(int index, char **path);
	virtual int Open() { return 0; }
	virtual int Close() { return 0; }

protected:
	VideoProfilerPath *m_path;
};

/* the files of each path class, made by that class from the video's path */
class VideoProfilerTpgFileList : public VideoProfilerPathFileList {
public:
	VideoProfilerTpgFileList(const char *path);
	virtual ~VideoProfilerTpgFileList();
};

class VideoProfilerJpgFileList : public VideoProfilerPathFileList {
public:
	VideoProfilerJpgFileList(const char *path);
	virtual ~VideoProfilerJpgFileList();
};

class VideoProfilerMpeFileList : public VideoProfilerPathFileList {
public:
	VideoProfilerMpeFileList(const char *path);
};

class VideoProfilerM4tFileList : public VideoProfilerPathFileList {
public:
	VideoProfilerM4tFileList(const char *path);
	virtual ~VideoProfilerM4tFileList();
};

class VideoProfilerSrtFileList : public VideoProfilerPathFileList {
public:
	VideoProfilerSrtFileList(const char *path);
	virtual ~VideoProfilerSrtFileList();
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_FILE_LIST_H */
