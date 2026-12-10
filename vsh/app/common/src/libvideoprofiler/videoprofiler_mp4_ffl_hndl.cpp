/*
 * SceVideoProfilerMp4FflHndl: an MP4 file opened through SceLibFflMp4.
 */
#include <std/string.h>

#include "ffl_vu_mp4.h"
#include "videoprofiler_error.h"
#include "videoprofiler_ffl_callback.h"
#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mp4_ffl_hndl.h"
#include "videoprofiler_read_cache.h"
#include "videoprofiler_stream.h"

/* SceLibFflMp4's FF4 session */
extern "C" int Ff4CreateSession(const FflVuMp4Callbacks *callbacks, Ff4SessionImpl **session);
extern "C" int Ff4DestroySession(Ff4SessionImpl *session);

/* what Open asks of SceLibFflMp4 when reopening a file */
#define VIDEO_PROFILER_MP4_FFL_MEMORY_SIZE	0x360000
#define VIDEO_PROFILER_MP4_FFL_BUFFER_SIZE	0x100000
#define VIDEO_PROFILER_MP4_FFL_CACHE_PERCENT	60

/* releases every list of one kind, then forgets them */
template <typename Key, typename Value>
static inline void VideoProfilerReleaseFflLists(FflMp4File *const *file,
						VideoProfilerFflListCache<Key, Value *> *lists,
						int (*release)(FflMp4File *, Value *))
{
	for (int i = 0; i < lists->GetCount(); i++) {
		Value **list = lists->GetAt(i);
		if (list != NULL)
			release(*file, *list);
	}
	lists->Clear();
}

VideoProfilerMp4FflHndl::VideoProfilerMp4FflHndl()
	: m_cache(NULL), m_session(NULL), m_file(NULL), m_mtsmList(NULL),
	  m_openError(VIDEO_PROFILER_ERROR_FAILED), m_lastError(VIDEO_PROFILER_ERROR_FAILED),
	  m_mutex("SceVideoProfilerMp4FflHndl", 0),
	  m_internalMutex("SceVideoProfilerMp4FflHndlInternal", 0),
	  m_type(VIDEO_PROFILER_MP4_FFL_FILE)
{
}

VideoProfilerMp4FflHndl::VideoProfilerMp4FflHndl(const char *path)
	: m_cache(NULL), m_session(NULL), m_file(NULL), m_mtsmList(NULL),
	  m_openError(VIDEO_PROFILER_ERROR_FAILED), m_lastError(VIDEO_PROFILER_ERROR_FAILED),
	  m_mutex("SceVideoProfilerMp4FflHndl", 0),
	  m_internalMutex("SceVideoProfilerMp4FflHndlInternal", 0),
	  m_type(VIDEO_PROFILER_MP4_FFL_FILE)
{
	if (sce_paf_strlen(path) + 1 <= sizeof(m_path)) {
		sce_paf_strncpy(m_path, path, sce_paf_strlen(path));
		m_path[sce_paf_strlen(path)] = '\0';
	}
}

int VideoProfilerMp4FflHndl::Close()
{
	m_internalMutex.Lock();

	VideoProfilerReleaseFflLists(&m_file, &m_boxLists, SceLibFflMp4_1A3C7F0D);
	VideoProfilerReleaseFflLists(&m_file, &m_uuidLists, SceLibFflMp4_F88C3AEB);
	VideoProfilerReleaseFflLists(&m_file, &m_odLists, SceLibFflMp4_70A704DE);
	VideoProfilerReleaseFflLists(&m_file, &m_sampleDescLists, SceLibFflMp4_9BB8AC98);
	VideoProfilerReleaseFflLists(&m_file, &m_drefLists, SceLibFflMp4_5D840AE1);
	VideoProfilerReleaseFflLists(&m_file, &m_elstLists, SceLibFflMp4_0109864F);
	VideoProfilerReleaseFflLists(&m_file, &m_trefLists, SceLibFflMp4_B9807A53);
	VideoProfilerReleaseFflLists(&m_file, &m_mtdfLists, SceLibFflMp4_9EAF433C);
	VideoProfilerReleaseFflLists(&m_file, &m_mtdtLists, SceLibFflMp4_CB87C83D);

	if (m_mtsmList != NULL) {
		SceLibFflMp4_48FF3DD2(m_file, m_mtsmList);
		m_mtsmList = NULL;
	}
	if (m_file != NULL) {
		SceLibFflMp4_BFEEF435(m_file);
		m_file = NULL;
	}
	if (m_session != NULL) {
		Ff4DestroySession(m_session);
		m_session = NULL;
	}
	if (m_cache != NULL) {
		if (m_type == VIDEO_PROFILER_MP4_FFL_MEMORY)
			VideoProfilerDestroyStream(m_stream);
		else
			VideoProfilerDestroyFileReadCache(m_cache);
		m_cache = NULL;
	}

	m_internalMutex.Unlock();
	return 0;
}

VideoProfilerMp4FflHndl::~VideoProfilerMp4FflHndl()
{
	Close();
}

struct FflErrorMapping {
	int fflError;
	int error;
};

int VideoProfilerConvertFflError(int error)
{
	const FflErrorMapping mappings[] = {
		{ 0, 0 },
		{ FFL_VU_MP4_ERROR_INVALID_ARGUMENT, VIDEO_PROFILER_ERROR_INVALID_ARGUMENT },
		{ FFL_VU_MP4_ERROR_NOT_READY, VIDEO_PROFILER_ERROR_NOT_READY },
		{ FFL_VU_MP4_ERROR_NO_MEMORY, VIDEO_PROFILER_ERROR_NO_MEMORY },
		{ FFL_VU_MP4_ERROR_INTERNAL, VIDEO_PROFILER_ERROR_INTERNAL },
		{ FFL_VU_MP4_ERROR_NOT_AVAILABLE, VIDEO_PROFILER_ERROR_NOT_AVAILABLE },
		{ FFL_VU_MP4_ERROR_FAILED, VIDEO_PROFILER_ERROR_FAILED },
		{ FFL_VU_MP4_ERROR_TOO_LARGE, VIDEO_PROFILER_ERROR_TOO_LARGE },
		{ FFL_VU_MP4_ERROR_FATAL, VIDEO_PROFILER_ERROR_FAILED }
	};
	int ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	for (int i = 0; i < (int)(sizeof(mappings) / sizeof(mappings[0])); i++) {
		if (mappings[i].fflError == error) {
			ret = mappings[i].error;
			break;
		}
	}
	return ret;
}

/*
 * opens source (a path, or with VIDEO_PROFILER_MP4_FFL_MEMORY a buffer of bufferSize bytes),
 * letting SceLibFflMp4 use memorySize bytes
 */
int VideoProfilerMp4FflHndl::Open(SceUInt32 memorySize, SceUInt32 bufferSize, int type,
				  const char *source)
{
	FflVuMp4Callbacks fileCallbacks = {
		NULL,
		(FflVuMp4ReadFunction)VideoProfilerFileReadCacheRead,
		(FflVuMp4SyncFunction)VideoProfilerStreamSync,
		(FflVuMp4SeekFunction)VideoProfilerFileReadCacheSeek,
		(FflVuMp4TellFunction)VideoProfilerFileReadCacheTell,
		(FflVuMp4GetSizeFunction)VideoProfilerFileReadCacheGetSize,
		VideoProfilerFflMalloc,
		VideoProfilerFflFree,
		VideoProfilerFflStrncmp,
		VideoProfilerFflStrncpy,
		VideoProfilerFflMemcmp,
		VideoProfilerFflMemcpy,
		VideoProfilerFflMemmove,
		VideoProfilerFflMemset
	};
	FflVuMp4Callbacks streamCallbacks = {
		NULL,
		(FflVuMp4ReadFunction)VideoProfilerStreamTransfer,
		(FflVuMp4SyncFunction)VideoProfilerStreamSync,
		(FflVuMp4SeekFunction)VideoProfilerStreamSeek,
		(FflVuMp4TellFunction)VideoProfilerStreamTell,
		(FflVuMp4GetSizeFunction)VideoProfilerStreamGetSize,
		VideoProfilerFflMalloc,
		VideoProfilerFflFree,
		VideoProfilerFflStrncmp,
		VideoProfilerFflStrncpy,
		VideoProfilerFflMemcmp,
		VideoProfilerFflMemcpy,
		VideoProfilerFflMemmove,
		VideoProfilerFflMemset
	};

	if (type != VIDEO_PROFILER_MP4_FFL_MEMORY) {
		sce_paf_strncpy(m_path, source, sce_paf_strlen(source));
		m_path[sce_paf_strlen(source)] = '\0';

		VideoProfilerFileStat stat;
		if (g_videoProfilerFileGetstat(m_path, &stat) != 0)
			return m_openError;
	}

	if (m_cache != NULL)
		Close();
	if (m_cache == NULL) {
		int ret;

		m_type = type;
		if (type == VIDEO_PROFILER_MP4_FFL_MEMORY) {
			ret = VideoProfilerCreateStream(VIDEO_PROFILER_STREAM_MEMORY, source, bufferSize,
							false, &m_stream);
		} else {
			if (sce_paf_strlen(source) + 1 > sizeof(m_path))
				return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
			ret = VideoProfilerCreateFileReadCache(m_path, &m_cache, bufferSize);
		}
		if (ret != 0) {
			m_openError = VIDEO_PROFILER_ERROR_INTERNAL;
			return VIDEO_PROFILER_ERROR_INTERNAL;
		}
	}

	if (m_session == NULL) {
		int ret;

		if (type == VIDEO_PROFILER_MP4_FFL_MEMORY)
			ret = Ff4CreateSession(&streamCallbacks, &m_session);
		else
			ret = Ff4CreateSession(&fileCallbacks, &m_session);
		m_openError = VideoProfilerConvertFflError(ret);
		if (m_openError != 0)
			return m_openError;
	}

	if (m_file == NULL) {
		FflMp4OpenParam param;

		param.memory_size = memorySize;
		param.cache_percent = VIDEO_PROFILER_MP4_FFL_CACHE_PERCENT;
		param.scan_all = 0;
		m_openError = VideoProfilerConvertFflError(
			SceLibFflMp4_B087B0FA(m_session, m_cache, &param, &m_file, &m_boxes));
		if (m_openError != 0)
			return m_openError;
	}

	if (m_mtsmList == NULL)
		SceLibFflMp4_7E7F4DB3(m_file, &m_mtsmList);
	return m_openError;
}

int VideoProfilerMp4FflHndl::Reopen()
{
	return Open(VIDEO_PROFILER_MP4_FFL_MEMORY_SIZE, VIDEO_PROFILER_MP4_FFL_BUFFER_SIZE,
		    VIDEO_PROFILER_MP4_FFL_FILE, m_path);
}

int VideoProfilerMp4FflHndl::GetOpenError()
{
	if (m_session != NULL)
		return m_openError;
	return VIDEO_PROFILER_ERROR_NOT_READY;
}

Ff4SessionImpl *VideoProfilerMp4FflHndl::GetSession()
{
	if (CheckOpened() != 0)
		return NULL;
	return m_session;
}

FflMp4File *VideoProfilerMp4FflHndl::GetFile()
{
	if (CheckOpened() != 0)
		return NULL;
	return m_file;
}

void VideoProfilerMp4FflHndl::Lock()
{
	m_mutex.Lock();
}

void VideoProfilerMp4FflHndl::Unlock()
{
	m_mutex.Unlock();
}

FflMp4MtdtList *VideoProfilerMp4FflHndl::GetMtdtList(SceUInt32 track)
{
	if (CheckOpened() != 0)
		return NULL;

	FflMp4MtdtList **cached = m_mtdtLists.Find(track);
	if (cached == NULL) {
		FflMp4MtdtList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(SceLibFflMp4_3F6DA4A5(m_file, track, 0, &list));
		if (m_lastError != 0)
			return NULL;
		m_mtdtLists.Add(track, list);
		cached = m_mtdtLists.Find(track);
	}
	return *cached;
}

FflMp4MtdfList *VideoProfilerMp4FflHndl::GetMtdfList(SceUInt32 track)
{
	if (CheckOpened() != 0)
		return NULL;

	FflMp4MtdfList **cached = m_mtdfLists.Find(track);
	if (cached == NULL) {
		FflMp4MtdfList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(SceLibFflMp4_72F2680A(m_file, track, &list));
		if (m_lastError != 0)
			return NULL;
		m_mtdfLists.Add(track, list);
		cached = m_mtdfLists.Find(track);
	}
	return *cached;
}

FflMp4MtsmList *VideoProfilerMp4FflHndl::GetMtsmList()
{
	if (CheckOpened() != 0)
		return NULL;
	return m_mtsmList;
}

FflMp4TrefList *VideoProfilerMp4FflHndl::GetTrefList(SceUInt32 track, SceUInt32 type)
{
	if (CheckOpened() != 0)
		return NULL;

	VideoProfilerFflTrefKey key = { track, type };
	FflMp4TrefList **cached = m_trefLists.Find(key);
	if (cached == NULL) {
		FflMp4TrefList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(
			SceLibFflMp4_8E78A238(m_file, track, type, &list));
		if (m_lastError != 0)
			return NULL;
		m_trefLists.Add(key, list);
		cached = m_trefLists.Find(key);
	}
	return *cached;
}

VuMp4ElstList *VideoProfilerMp4FflHndl::GetElstList(SceUInt32 track)
{
	if (CheckOpened() != 0)
		return NULL;

	VuMp4ElstList **cached = m_elstLists.Find(track);
	if (cached == NULL) {
		VuMp4ElstList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(SceLibFflMp4_F0EB0865(m_file, track, &list));
		if (m_lastError != 0)
			return NULL;
		m_elstLists.Add(track, list);
		cached = m_elstLists.Find(track);
	}
	return *cached;
}

VuMp4DrefList *VideoProfilerMp4FflHndl::GetDrefList(SceUInt32 track)
{
	if (CheckOpened() != 0)
		return NULL;

	VuMp4DrefList **cached = m_drefLists.Find(track);
	if (cached == NULL) {
		VuMp4DrefList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(SceLibFflMp4_54EE5D5E(m_file, track, &list));
		if (m_lastError != 0)
			return NULL;
		m_drefLists.Add(track, list);
		cached = m_drefLists.Find(track);
	}
	return *cached;
}

FflMp4SampleDescList *VideoProfilerMp4FflHndl::GetSampleDescList(SceUInt32 track)
{
	if (CheckOpened() != 0)
		return NULL;

	FflMp4SampleDescList **cached = m_sampleDescLists.Find(track);
	if (cached == NULL) {
		FflMp4SampleDescList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(SceLibFflMp4_B01C79BD(m_file, track, &list));
		if (m_lastError != 0)
			return NULL;
		m_sampleDescLists.Add(track, list);
		cached = m_sampleDescLists.Find(track);
	}
	return *cached;
}

Ff4MetaDataList *VideoProfilerMp4FflHndl::GetOdList(SceUInt32 track, SceUInt32 sample)
{
	if (CheckOpened() != 0)
		return NULL;

	VideoProfilerFflSampleKey key = { track, sample };
	Ff4MetaDataList **cached = m_odLists.Find(key);
	if (cached == NULL) {
		Ff4MetaDataList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(
			SceLibFflMp4_472CA39C(m_file, track, sample, &list));
		if (m_lastError != 0)
			return NULL;
		m_odLists.Add(key, list);
		cached = m_odLists.Find(key);
	}
	return *cached;
}

FflMp4UuidList *VideoProfilerMp4FflHndl::GetUuidList(SceUInt64 offset, SceUInt64 size)
{
	if (CheckOpened() != 0)
		return NULL;

	VideoProfilerFflRangeKey key = { offset, size };
	FflMp4UuidList **cached = m_uuidLists.Find(key);
	if (cached == NULL) {
		FflMp4UuidList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(
			SceLibFflMp4_EE5A519C(m_file, 0, offset, size, &list));
		if (m_lastError != 0)
			return NULL;
		m_uuidLists.Add(key, list);
		cached = m_uuidLists.Find(key);
	}
	return *cached;
}

VuMp4BoxList *VideoProfilerMp4FflHndl::GetBoxList(SceUInt64 offset, SceUInt64 size)
{
	if (CheckOpened() != 0)
		return NULL;

	VideoProfilerFflRangeKey key = { offset, size };
	VuMp4BoxList **cached = m_boxLists.Find(key);
	if (cached == NULL) {
		VuMp4BoxList *list = NULL;
		m_lastError = VideoProfilerConvertFflError(
			SceLibFflMp4_E09A441F(m_file, 0, offset, size, &list));
		if (m_lastError != 0)
			return NULL;
		m_boxLists.Add(key, list);
		cached = m_boxLists.Find(key);
	}
	return *cached;
}

/* hands SceLibFflMp4 the track's duration, unless the file is fragmented without an index */
int VideoProfilerMp4FflHndl::SetTrackDuration(SceUInt32 track, bool withFragments)
{
	FflMp4TrackDuration duration = { track, 0 };
	int ret;

	if ((m_boxes & FFLMP4_HAS_MOOF) != 0 && (m_boxes & FFLMP4_HAS_MFRA) == 0)
		return 0;

	ret = VideoProfilerConvertFflError(
		SceLibFflMp4_C3B2C306(m_file, track, withFragments ? 1 : 0, &duration.duration));
	if (ret == 0)
		SceLibFflMp4_7DED4377(m_file, FFLMP4_SET_TRACK_DURATION, &duration);
	return ret;
}

int VideoProfilerMp4FflHndl::OpenTrack(SceUInt32 track)
{
	int ret = VideoProfilerConvertFflError(SceLibFflMp4_B835995F(m_file, track));
	if (ret == 0)
		ret = SetTrackDuration(track, (m_boxes & FFLMP4_HAS_MOOF) != 0);
	return ret;
}

int VideoProfilerMp4FflHndl::CloseTrack(SceUInt32 track)
{
	return VideoProfilerConvertFflError(SceLibFflMp4_25A5C555(m_file, track));
}
