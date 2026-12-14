/*
 * SceVideoProfiler's entry points: a video's profile opened by path, made by the handle and
 * content functions of the video's kind of file.
 */
#include <scetypes.h>
#include <std/ctype.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "videoprofiler.h"
#include "videoprofiler_content.h"
#include "videoprofiler_error.h"
#include "videoprofiler_ets_hndl.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mp4_ffl_hndl.h"

/* the cache and read sizes an MP4 file is opened with, and the smaller ones */
#define MP4_CACHE_SIZE		0x360000
#define MP4_SMALL_CACHE_SIZE	0x100000
#define MP4_READ_SIZE		0x100000
#define MP4_SMALL_READ_SIZE	0x80000

/* a file extension and the kind of file it names */
struct VideoProfilerExtensionType {
	int type;
	char extension[8];
};

typedef int (*VideoProfilerOpenHandle)(const char *path, void **handle,
				       VideoProfilerOpenParam *param);
typedef int (*VideoProfilerCreateContent)(void *handle, VideoProfilerContent **content);
typedef int (*VideoProfilerCloseHandle)(void *handle);
typedef int (*VideoProfilerDestroyContent)(VideoProfilerContent *content);

int VideoProfilerOpenMp4Handle(const char *path, void **handle, VideoProfilerOpenParam *param);
int VideoProfilerCreateMp4Content(void *handle, VideoProfilerContent **content);
int VideoProfilerCloseMp4Handle(void *handle);
int VideoProfilerDestroyMp4Content(VideoProfilerContent *content);
int VideoProfilerOpenEtsHandle(const char *path, void **handle, VideoProfilerOpenParam *param);
int VideoProfilerCreateEtsContent(void *handle, VideoProfilerContent **content);
int VideoProfilerCloseEtsHandle(void *handle);
int VideoProfilerDestroyEtsContent(VideoProfilerContent *content);

/* by VIDEO_PROFILER_CONTENT_* */
static VideoProfilerOpenHandle s_openHandle[] = {
	VideoProfilerOpenMp4Handle,
	VideoProfilerOpenEtsHandle
};
static VideoProfilerCreateContent s_createContent[] = {
	VideoProfilerCreateMp4Content,
	VideoProfilerCreateEtsContent
};
static VideoProfilerCloseHandle s_closeHandle[] = {
	VideoProfilerCloseMp4Handle,
	VideoProfilerCloseEtsHandle
};
static VideoProfilerDestroyContent s_destroyContent[] = {
	VideoProfilerDestroyMp4Content,
	VideoProfilerDestroyEtsContent
};

int SceVideoProfiler_1980664C(VideoProfiler *profiler, const char *path, int *type)
{
	const VideoProfilerExtensionType extensions[] = {
		{ VIDEO_PROFILER_CONTENT_MP4, ".MP4" },
		{ VIDEO_PROFILER_CONTENT_MP4, ".MGV" },
		{ VIDEO_PROFILER_CONTENT_MP4, ".MNV" },
		{ VIDEO_PROFILER_CONTENT_MP4, ".M4V" },
		{ VIDEO_PROFILER_CONTENT_ETS, ".ETS" },
		{ VIDEO_PROFILER_CONTENT_UNKNOWN, "" }
	};
	int ret = VIDEO_PROFILER_ERROR_FAILED;
	char extension[8];
	const char *dot = sce_paf_strrchr(path, '.');

	*type = VIDEO_PROFILER_CONTENT_UNKNOWN;
	if (dot != NULL && sce_paf_strlen(dot) == 4) {
		char *upper = extension;

		for (int i = 4; i != 0; i--)
			*upper++ = sce_paf_toupper(*dot++);
		extension[4] = '\0';
		for (int i = 0; extensions[i].type != VIDEO_PROFILER_CONTENT_UNKNOWN &&
				i < (int)(sizeof(extensions) / sizeof(extensions[0]));
		     i++) {
			if (sce_paf_strncmp(extensions[i].extension, extension, 4) == 0) {
				*type = extensions[i].type;
				break;
			}
		}
		if (*type != VIDEO_PROFILER_CONTENT_UNKNOWN)
			ret = 0;
	}
	return ret;
}

int SceVideoProfiler_4DBB7596(VideoProfiler *profiler, const char *path,
			      VideoProfilerContent **content, bool smallCache)
{
	void *handle = NULL;
	VideoProfilerOpenParam param;
	int type;
	int ret;

	sce_paf_memset(&param, 0, sizeof(param));
	*content = NULL;
	if (path == NULL) {
		ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	} else {
		SceVideoProfiler_1980664C(profiler, path, &type);
		ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		switch (type) {
		case VIDEO_PROFILER_CONTENT_MP4:
			param.type = VIDEO_PROFILER_CONTENT_MP4;
			ret = 0;
			break;
		case VIDEO_PROFILER_CONTENT_ETS:
			param.type = VIDEO_PROFILER_CONTENT_ETS;
			ret = 0;
			break;
		}
		if (ret == 0) {
			if (type >= VIDEO_PROFILER_CONTENT_UNKNOWN) {
				ret = VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
			} else {
				param.path = path;
				param.size = 0;
				param.mode = VIDEO_PROFILER_MP4_FFL_FILE;
				param.smallCache = smallCache;
				ret = s_openHandle[type](path, &handle, &param);
				if (ret == 0) {
					ret = s_createContent[type](handle, content);
					if (ret == 0)
						return 0;
				}
			}
		}
	}
	if (*content != NULL) {
		delete *content;
		*content = NULL;
	}
	if (handle != NULL)
		operator delete(handle);
	return ret;
}

int SceVideoProfiler_8F9AEFC6(VideoProfiler *profiler, VideoProfilerOpenParam *param,
			      VideoProfilerContent **content)
{
	void *handle = NULL;
	int type;
	int ret;

	*content = NULL;
	if (param == NULL) {
		ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	} else {
		if (param->mode == VIDEO_PROFILER_MP4_FFL_MEMORY ||
		    param->mode == VIDEO_PROFILER_MP4_FFL_STREAM)
			type = param->type;
		else
			SceVideoProfiler_1980664C(profiler, param->path, &type);
		if (type < VIDEO_PROFILER_CONTENT_MP4 || type > VIDEO_PROFILER_CONTENT_ETS) {
			ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		} else if (type >= VIDEO_PROFILER_CONTENT_UNKNOWN) {
			ret = VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
		} else {
			ret = s_openHandle[type](param->path, &handle, param);
			if (ret == 0) {
				ret = s_createContent[type](handle, content);
				if (ret == 0)
					return 0;
			}
		}
	}
	if (*content != NULL) {
		delete *content;
		*content = NULL;
	}
	if (handle != NULL)
		operator delete(handle);
	return ret;
}

int SceVideoProfiler_E5B10A6B(VideoProfiler *profiler, VideoProfilerContent *content)
{
	void *handle;
	int type;

	if (content == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	type = content->GetType();
	if (type >= VIDEO_PROFILER_CONTENT_UNKNOWN)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	content->GetHandle(&handle);
	s_closeHandle[type](handle);
	s_destroyContent[type](content);
	return 0;
}

int VideoProfilerOpenMp4Handle(const char *path, void **handle, VideoProfilerOpenParam *param)
{
	SceUInt32 readSize;
	SceUInt32 cacheSize;
	VideoProfilerMp4FflHndl *opened;
	int ret;

	if (path == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (param == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	readSize = MP4_READ_SIZE;
	cacheSize = MP4_CACHE_SIZE;
	if (param->mode == VIDEO_PROFILER_MP4_FFL_MEMORY && param->size == 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (param->smallCache)
		cacheSize = MP4_SMALL_CACHE_SIZE;
	if (param->mode == VIDEO_PROFILER_MP4_FFL_MEMORY && param->size != 0)
		readSize = param->size;
	else if (param->smallCache)
		readSize = MP4_SMALL_READ_SIZE;

	opened = new (VideoProfilerGetHeap()) VideoProfilerMp4FflHndl;
	if (opened == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	ret = opened->Open(cacheSize, readSize, param->mode, path);
	if (ret != 0) {
		delete opened;
		return ret;
	}
	*handle = opened;
	return 0;
}

int VideoProfilerCreateMp4Content(void *handle, VideoProfilerContent **content)
{
	VideoProfilerContent *created;
	int ret;

	if (handle == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	created = new (VideoProfilerGetHeap())
		VideoProfilerMp4Content((VideoProfilerMp4FflHndl *)handle);
	if (created == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	ret = created->Open();
	if (ret != 0) {
		delete created;
		return ret;
	}
	*content = created;
	return 0;
}

int VideoProfilerCloseMp4Handle(void *handle)
{
	if (handle == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	delete (VideoProfilerMp4FflHndl *)handle;
	return 0;
}

int VideoProfilerDestroyMp4Content(VideoProfilerContent *content)
{
	if (content == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	delete content;
	return 0;
}

int VideoProfilerOpenEtsHandle(const char *path, void **handle, VideoProfilerOpenParam *param)
{
	VideoProfilerEtsHndl *opened;
	int ret;

	if (path == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	opened = new (VideoProfilerGetHeap()) VideoProfilerEtsHndl(path);
	if (opened == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	ret = opened->Open();
	if (ret != 0) {
		delete opened;
		return ret;
	}
	*handle = opened;
	return 0;
}

int VideoProfilerCreateEtsContent(void *handle, VideoProfilerContent **content)
{
	VideoProfilerContent *created;
	int ret;

	if (handle == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	created = new (VideoProfilerGetHeap())
		VideoProfilerEtsContent((VideoProfilerEtsHndl *)handle);
	if (created == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	ret = created->Open();
	if (ret != 0) {
		delete created;
		return ret;
	}
	*content = created;
	return 0;
}

int VideoProfilerCloseEtsHandle(void *handle)
{
	if (handle == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	delete (VideoProfilerEtsHndl *)handle;
	return 0;
}

int VideoProfilerDestroyEtsContent(VideoProfilerContent *content)
{
	if (content == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	delete content;
	return 0;
}
