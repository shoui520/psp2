/*
 * The profiles SceVideoProfiler opens: an MP4 file's, read through SceLibFflMp4, and an ETS
 * file's, which only has the files kept beside it.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_CONTENT_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_CONTENT_H

#include <scetypes.h>

#include "videoprofiler.h"

class VideoProfilerMp4FflHndl;
class VideoProfilerMp4Movie;
class VideoProfilerEtsHndl;

class VideoProfilerMp4Content : public VideoProfilerContent {
public:
	VideoProfilerMp4Content(VideoProfilerMp4FflHndl *handle);
	virtual ~VideoProfilerMp4Content();
	virtual int GetMovie(VideoProfilerMovie **movie);
	virtual int ReleaseMovie(VideoProfilerMovie *movie);
	virtual int GetHandle(void **handle);
	virtual int GetType() { return VIDEO_PROFILER_CONTENT_MP4; }
	virtual int GetFileList(VideoProfilerFileList **list);
	virtual int ReleaseFileList(VideoProfilerFileList *list);
	virtual int GetMedia(VideoProfilerMediaInterface **media);
	virtual int ReleaseMedia(VideoProfilerMediaInterface *media);
	virtual int GetDrm(VideoProfilerDrmInterface **drm, int mode);
	virtual int ReleaseDrm(VideoProfilerDrmInterface *drm);
	virtual int Open();
	virtual int Close();

	/* whether the movie is not one of Sony's brands, which carry the MTDT metadata */
	bool IsGenericMp4();

private:
	VideoProfilerMp4FflHndl *m_handle;
	VideoProfilerMp4Movie *m_movie;
	VideoProfilerMediaInterface *m_media;
	VideoProfilerFileList *m_fileList;
	VideoProfilerDrmInterface *m_drm;
};

class VideoProfilerEtsContent : public VideoProfilerContent {
public:
	VideoProfilerEtsContent(VideoProfilerEtsHndl *handle);
	virtual ~VideoProfilerEtsContent();
	virtual int GetMovie(VideoProfilerMovie **movie);
	virtual int ReleaseMovie(VideoProfilerMovie *movie);
	virtual int GetHandle(void **handle);
	virtual int GetType() { return VIDEO_PROFILER_CONTENT_ETS; }
	virtual int GetFileList(VideoProfilerFileList **list);
	virtual int ReleaseFileList(VideoProfilerFileList *list);
	virtual int GetMedia(VideoProfilerMediaInterface **media);
	virtual int ReleaseMedia(VideoProfilerMediaInterface *media);
	virtual int GetDrm(VideoProfilerDrmInterface **drm, int mode);
	virtual int ReleaseDrm(VideoProfilerDrmInterface *drm);
	virtual int Open();
	virtual int Close();

private:
	VideoProfilerEtsHndl *m_handle;
	VideoProfilerFileList *m_fileList;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_CONTENT_H */
