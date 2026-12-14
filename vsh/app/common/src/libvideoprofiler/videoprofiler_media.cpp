/*
 * The media every video has: a thumbnail in the .THM or .JPG file beside it, read whole.
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler_byte_order.h"
#include "videoprofiler_file.h"
#include "videoprofiler_media.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mp4_ffl_hndl.h"
#include "videoprofiler_stream.h"

VideoProfilerMedia::VideoProfilerMedia(VideoProfilerMp4FflHndl *handle)
	: m_handle(handle), m_thumbnailInfo(NULL), m_path(NULL), m_content(NULL)
{
}

int VideoProfilerMedia::TerminateMedia()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
	if (m_thumbnailInfo != NULL) {
		delete m_thumbnailInfo;
		m_thumbnailInfo = NULL;
	}
	return 0;
}

int VideoProfilerMedia::Terminate()
{
	return TerminateMedia();
}

VideoProfilerMedia::~VideoProfilerMedia()
{
	TerminateMedia();
}

int VideoProfilerMedia::GetTitle(int language, SceSize size, int fallback, int *foundLanguage,
				 char *title)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::GetValueCount(int *key, SceUInt32 *count)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::GetValues(int *key, VideoProfilerValueList *list)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

/* fills info with whichever of the video's .THM and .JPG files exists */
int VideoProfilerMedia::LoadSidecarThumbnailInfo(VideoProfilerImageInfo *info)
{
	const char thmExtension[] = "THM";
	const char jpgExtension[] = "JPG";
	char *thmPath = NULL;
	char *jpgPath = NULL;
	VideoProfilerFileStat stat;
	int ret;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_path->MakePath(NULL, thmExtension, &thmPath) != 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	if (m_path->MakePath(NULL, jpgExtension, &jpgPath) != 0) {
		ret = VIDEO_PROFILER_ERROR_NOT_READY;
	} else {
		const char *path = thmPath;

		ret = g_videoProfilerFileGetstat(path, &stat);
		if (ret != 0) {
			path = jpgPath;
			ret = g_videoProfilerFileGetstat(path, &stat);
			if (ret != 0)
				ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
		}
		if (ret == 0) {
			if (sce_paf_strlen(path) + 1 > sizeof(info->path)) {
				ret = VIDEO_PROFILER_ERROR_NOT_READY;
			} else {
				info->offset = 0;
				sce_paf_strncpy(info->path, path, sce_paf_strlen(path) + 1);
				info->language = VIDEO_PROFILER_LANGUAGE_UNKNOWN;
				info->size = stat.size;
				info->isProtected = false;
			}
		}
	}
	if (thmPath != NULL) {
		delete[] thmPath;
		thmPath = NULL;
	}
	if (jpgPath != NULL) {
		delete[] jpgPath;
		jpgPath = NULL;
	}
	return ret;
}

int VideoProfilerMedia::GetThumbnailInfo(int index, VideoProfilerImageInfo *info)
{
	int ret = 0;

	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (index != 0)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	if (m_thumbnailInfo == NULL) {
		m_thumbnailInfo = new (VideoProfilerGetHeap()) VideoProfilerImageInfo;
		if (m_thumbnailInfo == NULL)
			return VIDEO_PROFILER_ERROR_NO_MEMORY;
		sce_paf_memset(m_thumbnailInfo, 0, sizeof(*m_thumbnailInfo));
		ret = LoadSidecarThumbnailInfo(m_thumbnailInfo);
		if (ret != 0) {
			if (m_thumbnailInfo != NULL) {
				delete m_thumbnailInfo;
				m_thumbnailInfo = NULL;
			}
			return ret;
		}
	}
	*info = *m_thumbnailInfo;
	return ret;
}

int VideoProfilerMedia::FindThumbnailInfo(int language, int fallback,
					  VideoProfilerImageInfo *info)
{
	if (fallback == 0)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	return GetThumbnailInfo(0, info);
}

int VideoProfilerMedia::ReadFile(const char *path, SceInt64 offset, SceSize size, void *buffer)
{
	VideoProfilerStream *stream = NULL;
	SceInt64 readSize;

	if (VideoProfilerOpenFileStream(path, &stream) != 0)
		return VIDEO_PROFILER_ERROR_INTERNAL;
	if (VideoProfilerStreamSeek(stream, offset, VIDEO_PROFILER_SEEK_SET) != 0) {
		VideoProfilerDestroyStream(stream);
		return VIDEO_PROFILER_ERROR_INTERNAL;
	}
	if (VideoProfilerStreamTransfer(stream, buffer, size, &readSize) != 0) {
		VideoProfilerDestroyStream(stream);
		return VIDEO_PROFILER_ERROR_INTERNAL;
	}
	VideoProfilerDestroyStream(stream);
	return 0;
}

int VideoProfilerMedia::ReadThumbnail(int index, SceSize size, void *buffer)
{
	VideoProfilerImageInfo info;
	int ret = GetThumbnailInfo(index, &info);

	if (ret != 0)
		return ret;
	if (m_thumbnailInfo == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	if (buffer == NULL || size < m_thumbnailInfo->size)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	return ReadFile(m_thumbnailInfo->path, m_thumbnailInfo->offset, m_thumbnailInfo->size,
			buffer);
}

int VideoProfilerMedia::FindAndReadThumbnail(int language, int fallback, SceSize size,
					     void *buffer)
{
	if (fallback == 0)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	return ReadThumbnail(0, size, buffer);
}

int VideoProfilerMedia::GetMetaDataSize(int type, int index, SceSize *size)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::FindMetaDataSize(int type, int language, int fallback, SceSize *size)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::GetMetaData(int type, int index, SceSize size,
				    VideoProfilerMetaData *data)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::FindMetaData(int type, int language, int fallback, SceSize size,
				     VideoProfilerMetaData *data)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::SetContent(VideoProfilerContent *content)
{
	m_content = content;
	return 0;
}

int VideoProfilerMedia::GetMetaDataVersion(SceUInt16 *version)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::GetMetaDataFlags(SceUInt32 *flags)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::GetMetaDataAttributes(SceUInt32 *attributes)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::GetRecordingInfo(VideoProfilerRecordingInfo *info)
{
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMedia::InitializeMedia()
{
	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_path != NULL)
		return 0;

	m_path = new (VideoProfilerGetHeap()) VideoProfilerPath(m_handle->m_path);
	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	return 0;
}

int VideoProfilerMedia::Initialize()
{
	return InitializeMedia();
}
