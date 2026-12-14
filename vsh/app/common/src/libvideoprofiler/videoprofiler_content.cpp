/*
 * SceVideoProfilerContent: a video's profile, which makes the movie, media, sidecar file list
 * and DRM of the video on first use and keeps them until they are released.
 */
#include <scetypes.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler.h"
#include "videoprofiler_content.h"
#include "videoprofiler_drm_mnv.h"
#include "videoprofiler_error.h"
#include "videoprofiler_ets_hndl.h"
#include "videoprofiler_file_list.h"
#include "videoprofiler_media.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mgv.h"
#include "videoprofiler_mp4_ffl_hndl.h"
#include "videoprofiler_mp4_media.h"
#include "videoprofiler_mp4_movie.h"
#include "videoprofiler_path.h"

VideoProfilerMp4Content::VideoProfilerMp4Content(VideoProfilerMp4FflHndl *handle)
	: m_handle(handle), m_movie(NULL), m_media(NULL), m_fileList(NULL), m_drm(NULL)
{
}

int VideoProfilerMp4Content::ReleaseMedia(VideoProfilerMediaInterface *media)
{
	if (media != NULL && media == m_media && m_media != NULL) {
		delete m_media;
		m_media = NULL;
	}
	return 0;
}

int VideoProfilerMp4Content::ReleaseDrm(VideoProfilerDrmInterface *drm)
{
	if (drm != NULL && drm == m_drm) {
		m_drm->Close();
		if (m_drm != NULL) {
			delete m_drm;
			m_drm = NULL;
		}
	}
	return 0;
}

int VideoProfilerMp4Content::ReleaseFileList(VideoProfilerFileList *list)
{
	if (list != NULL && list == m_fileList) {
		m_fileList->Close();
		if (m_fileList != NULL) {
			delete m_fileList;
			m_fileList = NULL;
		}
	}
	return 0;
}

int VideoProfilerMp4Content::ReleaseMovie(VideoProfilerMovie *movie)
{
	if (movie != NULL && movie == m_movie && m_movie != NULL) {
		delete m_movie;
		m_movie = NULL;
	}
	return 0;
}

VideoProfilerMp4Content::~VideoProfilerMp4Content()
{
	if (m_movie != NULL) {
		delete m_movie;
		m_movie = NULL;
	}
	if (m_fileList != NULL) {
		m_fileList->Close();
		if (m_fileList != NULL) {
			delete m_fileList;
			m_fileList = NULL;
		}
	}
	if (m_drm != NULL) {
		m_drm->Close();
		if (m_drm != NULL) {
			delete m_drm;
			m_drm = NULL;
		}
	}
	if (m_media != NULL) {
		delete m_media;
		m_media = NULL;
	}
}

int VideoProfilerMp4Content::GetMovie(VideoProfilerMovie **movie)
{
	int ret = 0;

	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_movie == NULL) {
		m_movie = new (VideoProfilerGetHeap()) VideoProfilerMp4Movie(m_handle);
		if (m_movie == NULL)
			return VIDEO_PROFILER_ERROR_NO_MEMORY;
		ret = m_movie->Open();
	}
	*movie = m_movie;
	return ret;
}

int VideoProfilerMp4Content::GetHandle(void **handle)
{
	*handle = m_handle;
	return 0;
}

int VideoProfilerMp4Content::GetFileList(VideoProfilerFileList **list)
{
	int ret;

	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_handle->m_type == VIDEO_PROFILER_MP4_FFL_MEMORY ||
	    m_handle->m_type == VIDEO_PROFILER_MP4_FFL_STREAM)
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;

	if (m_fileList == NULL) {
		const char *path = m_handle->m_path;

		{
			VideoProfilerPath profilerPath(path);
			const char *extension = profilerPath.GetExtension();

			if (extension == NULL) {
				ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
			} else {
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
				if (sce_paf_strncasecmp(extension, "MP4", sce_paf_strlen(extension)) == 0) {
					m_fileList = new (VideoProfilerGetHeap())
						VideoProfilerSrtFileList(path);
					if (m_fileList != NULL)
						ret = m_fileList->Open();
				} else if (sce_paf_strncasecmp(extension, "MGV",
							       sce_paf_strlen(extension)) == 0) {
					m_fileList = new (VideoProfilerGetHeap())
						VideoProfilerMpeFileList(path);
					if (m_fileList != NULL)
						ret = m_fileList->Open();
				} else if (sce_paf_strncasecmp(extension, "MNV",
							       sce_paf_strlen(extension)) == 0) {
					m_fileList = new (VideoProfilerGetHeap())
						VideoProfilerM4tFileList(path);
					if (m_fileList != NULL)
						ret = m_fileList->Open();
				} else if (sce_paf_strncasecmp(extension, "M4V",
							       sce_paf_strlen(extension)) == 0) {
					m_fileList = new (VideoProfilerGetHeap())
						VideoProfilerJpgFileList(path);
					if (m_fileList != NULL)
						ret = m_fileList->Open();
				}
			}
		}
		if (ret != 0 && m_fileList != NULL) {
			delete m_fileList;
			m_fileList = NULL;
		}
	} else {
		ret = 0;
	}
	*list = m_fileList;
	return ret;
}

bool VideoProfilerMp4Content::IsGenericMp4()
{
	VideoProfilerMovie *movie;
	VideoProfilerMovieInfo *info;

	GetMovie(&movie);
	if (movie == NULL)
		return true;
	movie->GetInfo(&info);
	return !m_movie->IsBrandCompatible(info->majorBrand);
}

int VideoProfilerMp4Content::GetMedia(VideoProfilerMediaInterface **media)
{
	int ret = 0;

	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_media == NULL) {
		if (IsGenericMp4())
			m_media = new (VideoProfilerGetHeap()) VideoProfilerMedia(m_handle);
		else
			m_media = new (VideoProfilerGetHeap()) VideoProfilerMp4Media(m_handle);
		if (m_media == NULL)
			return VIDEO_PROFILER_ERROR_NO_MEMORY;
		ret = m_media->Initialize();
		if (ret != 0)
			return ret;
		ret = m_media->SetContent(this);
	}
	*media = m_media;
	return ret;
}

int VideoProfilerMp4Content::GetDrm(VideoProfilerDrmInterface **drm, int mode)
{
	int ret = VIDEO_PROFILER_ERROR_NOT_SUPPORTED;

	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_handle->m_type == VIDEO_PROFILER_MP4_FFL_MEMORY ||
	    m_handle->m_type == VIDEO_PROFILER_MP4_FFL_STREAM)
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;

	if (m_drm == NULL) {
		const char *path = m_handle->m_path;

		{
			VideoProfilerPath profilerPath(path);
			const char *extension = profilerPath.GetExtension();

			if (extension == NULL) {
				ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
			} else if (sce_paf_strncasecmp(extension, "MGV",
						       sce_paf_strlen(extension)) == 0) {
				m_drm = new (VideoProfilerGetHeap()) VideoProfilerDrmMgv(path, m_handle);
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
				if (m_drm != NULL)
					ret = m_drm->Open(mode);
			} else if (sce_paf_strncasecmp(extension, "MNV",
						       sce_paf_strlen(extension)) == 0) {
				m_drm = new (VideoProfilerGetHeap()) VideoProfilerDrmMnv(path, m_handle);
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
				if (m_drm != NULL)
					ret = m_drm->Open(mode);
			}
		}
		if (ret != 0 && m_drm != NULL) {
			delete m_drm;
			m_drm = NULL;
		}
	} else {
		ret = 0;
	}
	*drm = m_drm;
	return ret;
}

int VideoProfilerMp4Content::Open()
{
	return 0;
}

int VideoProfilerMp4Content::Close()
{
	return 0;
}

VideoProfilerEtsContent::VideoProfilerEtsContent(VideoProfilerEtsHndl *handle)
	: m_handle(handle), m_fileList(NULL)
{
}

int VideoProfilerEtsContent::ReleaseFileList(VideoProfilerFileList *list)
{
	if (list != NULL && list == m_fileList && m_fileList != NULL) {
		delete m_fileList;
		m_fileList = NULL;
	}
	return 0;
}

VideoProfilerEtsContent::~VideoProfilerEtsContent()
{
	if (m_fileList != NULL) {
		delete m_fileList;
		m_fileList = NULL;
	}
}

int VideoProfilerEtsContent::Open()
{
	return 0;
}

int VideoProfilerEtsContent::Close()
{
	return 0;
}

int VideoProfilerEtsContent::GetMovie(VideoProfilerMovie **movie)
{
	if (movie != NULL)
		*movie = NULL;
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerEtsContent::GetFileList(VideoProfilerFileList **list)
{
	VideoProfilerEtsHndl *handle = m_handle;
	int ret;

	if (handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_fileList == NULL) {
		const char *extension = VideoProfilerPath(handle->m_path).GetExtension();

		if (extension == NULL) {
			ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		} else {
			ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
			if (sce_paf_strncasecmp(extension, "ETS", sce_paf_strlen(extension)) == 0) {
				m_fileList = new (VideoProfilerGetHeap())
					VideoProfilerTpgFileList(handle->m_path);
				if (m_fileList != NULL)
					ret = m_fileList->Open();
			}
		}
		if (ret != 0 && m_fileList != NULL) {
			delete m_fileList;
			m_fileList = NULL;
		}
	} else {
		ret = 0;
	}
	*list = m_fileList;
	return ret;
}

int VideoProfilerEtsContent::GetDrm(VideoProfilerDrmInterface **drm, int mode)
{
	if (drm != NULL)
		*drm = NULL;
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerEtsContent::GetMedia(VideoProfilerMediaInterface **media)
{
	if (media != NULL)
		*media = NULL;
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerEtsContent::GetHandle(void **handle)
{
	if (handle != NULL)
		*handle = m_handle;
	return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
}

int VideoProfilerEtsContent::ReleaseMovie(VideoProfilerMovie *movie)
{
	return 0;
}

int VideoProfilerEtsContent::ReleaseDrm(VideoProfilerDrmInterface *drm)
{
	return 0;
}

int VideoProfilerEtsContent::ReleaseMedia(VideoProfilerMediaInterface *media)
{
	return 0;
}
