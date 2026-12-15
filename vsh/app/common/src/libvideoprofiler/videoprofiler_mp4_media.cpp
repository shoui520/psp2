/*
 * SceVideoProfilerMp4Media: an MP4 file's media. Initialize copies every MTDT item out of the
 * file, in the CPU's byte order, and the getters search the copies.
 */
#include <scetypes.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>
#include <vsh/app/common/src/libFflMp4/fflmp4.h>

#include "ffl_vu_mp4.h"
#include "videoprofiler.h"
#include "videoprofiler_byte_order.h"
#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mp4_media.h"
#include "videoprofiler_track.h"

/* the largest thumbnail the shell shows, and the largest file it reads one from */
#define THUMBNAIL_MAX_WIDTH	432
#define THUMBNAIL_MAX_HEIGHT	240
#define THUMBNAIL_MAX_SIZE	0x100000

/* the longest title read, in bytes */
#define TITLE_MAX_SIZE		256

/* VideoProfilerMp4ImageList.selection: the first usable image is the thumbnail */
#define IMAGE_LIST_FIRST	2

/* one image of a VIDEO_PROFILER_META_THUMBNAIL_LIST item: an MDST entry of an MTSM sample */
struct VideoProfilerMp4ImagePair {
	SceUInt32 sample;
	SceUInt32 entry;
	SceUInt32 reserved;
};

/* a VIDEO_PROFILER_META_THUMBNAIL_LIST item */
struct VideoProfilerMp4ImageList {
	SceUInt32 selection;
	SceUInt32 reserved;
	SceUInt32 count;
	VideoProfilerMp4ImagePair pairs[1];
};

/* one list of a VIDEO_PROFILER_META_VALUE_LIST item; count values follow */
struct VideoProfilerMp4ValueEntry {
	SceUInt32 key;
	SceUInt32 reserved;
	SceUInt32 attribute;
	SceUInt16 count;
	SceUInt32 values[1];
};

/* a VIDEO_PROFILER_META_VALUE_LIST item */
struct VideoProfilerMp4ValueTable {
	SceUInt8 version;
	SceUInt16 count;
	VideoProfilerMp4ValueEntry entries[1];
};

VideoProfilerMp4Media::VideoProfilerMp4Media(VideoProfilerMp4FflHndl *handle)
	: VideoProfilerMedia(handle), m_valueList(NULL)
{
}

int VideoProfilerMp4Media::Terminate()
{
	for (int i = 0; i < m_metaData.GetCount(); i++) {
		VideoProfilerMetaData *meta = m_metaData.GetAt(i);

		if (meta != NULL && meta->data != NULL) {
			delete[] (SceUInt8 *)meta->data;
			meta->data = NULL;
		}
	}
	m_metaData.Clear();
	if (m_valueList != NULL) {
		if (m_valueList->values != NULL) {
			delete[] m_valueList->values;
			m_valueList->values = NULL;
		}
		if (m_valueList != NULL)
			delete m_valueList;
		m_valueList = NULL;
	}
	return TerminateMedia();
}

VideoProfilerMp4Media::~VideoProfilerMp4Media()
{
	Terminate();
}

int VideoProfilerMp4Media::GetLanguageScore(int language, int wanted)
{
	if (language == wanted)
		return 2;
	return language == VIDEO_PROFILER_LANGUAGE_ENGLISH;
}

int VideoProfilerMp4Media::GetMetaDataAt(int type, int index, VideoProfilerMetaData **meta)
{
	int ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	int found = 0;

	for (int i = 0; i < m_metaData.GetCount(); i++) {
		VideoProfilerMetaData *item = m_metaData.GetAt(i);

		if (item != NULL && item->type == type) {
			if (found == index) {
				*meta = item;
				return 0;
			}
			found++;
		}
	}
	return ret;
}

int VideoProfilerMp4Media::FindMetaDataByLanguage(int type, int language, int fallback,
						  VideoProfilerMetaData **meta)
{
	int ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	int bestScore = 0;
	VideoProfilerMetaData *best = NULL;
	int index = 0;
	int found;

	do {
		VideoProfilerMetaData *item;

		found = GetMetaDataAt(type, index, &item);
		if (found == 0) {
			if (fallback != 0) {
				if (best == NULL) {
					best = item;
					bestScore = GetLanguageScore(item->language, language);
				} else if (GetLanguageScore(item->language, language) > bestScore) {
					best = item;
					bestScore = GetLanguageScore(item->language, language);
				}
			} else if (item->language == language) {
				best = item;
				break;
			}
		}
		index++;
	} while (found == 0);

	if (best == NULL)
		return ret;
	*meta = best;
	return 0;
}

int VideoProfilerMp4Media::GetTitle(int language, SceSize size, int fallback, int *foundLanguage,
				    char *title)
{
	VideoProfilerMetaData *meta = NULL;
	char text[TITLE_MAX_SIZE];
	int ret;

	sce_paf_memset(text, 0, sizeof(text));
	sce_paf_memset(title, 0, size);
	if (fallback != 0)
		ret = FindMetaDataByLanguage(VIDEO_PROFILER_META_TITLE, language, 1, &meta);
	else
		ret = FindMetaDataByLanguage(VIDEO_PROFILER_META_TITLE, language, 0, &meta);
	if (ret == 0) {
		SceSize length;
		SceSize copy;

		if (meta == NULL)
			return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
		length = meta->size;
		if (length > sizeof(text))
			length = sizeof(text);
		VideoProfilerSwapBytePairs(text, meta->data, length >> 1);
		copy = length;
		if (length >= size)
			copy = size;
		*foundLanguage = meta->language;
		sce_paf_memcpy(title, text, copy);
	}
	return ret;
}

/* copies the value list under *key, or the file's default list, out of the value list item */
int VideoProfilerMp4Media::LoadValueList(int *key)
{
	VideoProfilerMetaData *meta = NULL;
	int ret;

	if (m_valueList != NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	m_valueList = new (VideoProfilerGetHeap()) VideoProfilerValueList;
	if (m_valueList == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	sce_paf_memset(m_valueList, 0, sizeof(*m_valueList));

	ret = GetMetaDataAt(VIDEO_PROFILER_META_VALUE_LIST, 0, &meta);
	if (ret != 0)
		return ret;

	VideoProfilerMp4ValueTable *table = (VideoProfilerMp4ValueTable *)meta->data;
	VideoProfilerMp4ValueEntry *entry = table->entries;
	SceUInt32 *values = NULL;

	ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	for (int i = 0; i < table->count; i++) {
		SceUInt32 entryKey = entry->key;

		if (entryKey == (SceUInt32)*key || entryKey == 0) {
			values = entry->values;
			m_valueList->count = entry->count;
			*key = entryKey;
			ret = 0;
			if (entryKey == (SceUInt32)*key)
				break;
		}
		entry = (VideoProfilerMp4ValueEntry *)&entry->values[entry->count];
	}
	if (ret != 0 || values == NULL)
		return ret;

	if (values[0] == 0) {
		m_valueList->values = (SceUInt32 *)_ZnajPN3paf6memory13HeapAllocatorE(
			m_valueList->count * sizeof(SceUInt32), VideoProfilerGetHeap());
		sce_paf_memcpy(m_valueList->values, values,
			       m_valueList->count * sizeof(SceUInt32));
	} else {
		SceUInt32 *copy;

		m_valueList->count++;
		copy = (SceUInt32 *)_ZnajPN3paf6memory13HeapAllocatorE(m_valueList->count * sizeof(SceUInt32),
							 VideoProfilerGetHeap());
		m_valueList->values = copy;
		copy[0] = 0;
		sce_paf_memcpy(&copy[1], values,
			       m_valueList->count * sizeof(SceUInt32) - sizeof(SceUInt32));
	}
	return ret;
}

int VideoProfilerMp4Media::GetValueCount(int *key, SceUInt32 *count)
{
	int ret = 0;

	if (m_valueList != NULL) {
		*count = m_valueList->count;
	} else {
		ret = LoadValueList(key);
		if (ret == 0)
			*count = m_valueList->count;
	}
	return ret;
}

int VideoProfilerMp4Media::GetValues(int *key, VideoProfilerValueList *list)
{
	int ret;
	SceUInt32 count;

	if (list == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (list->values == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	ret = 0;
	if (m_valueList == NULL)
		ret = LoadValueList(key);
	if (ret == 0) {
		count = list->count;
		if (m_valueList->count <= count)
			count = m_valueList->count;
		list->count = count;
		list->key = m_valueList->key;
		sce_paf_memcpy(list->values, m_valueList->values, count * sizeof(SceUInt32));
	}
	return ret;
}

/* fills info with the movie's thumbnail track */
int VideoProfilerMp4Media::LoadTrackThumbnailInfo(VideoProfilerImageInfo *info)
{
	VideoProfilerMovie *movie;
	VideoProfilerTrackFormat *format;
	VideoProfilerTrack *track;
	VideoProfilerThumbnailInfo *thumbnail;
	SceUInt16 code;
	const char *path;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_path == NULL || m_path->GetPath() == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_content == NULL)
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;

	movie = NULL;
	m_content->GetMovie(&movie);
	if (movie == NULL || movie->GetThumbnailTrack(0, &format) != 0)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	thumbnail = format->thumbnail;
	track = format->track;
	info->offset = thumbnail->offset;
	path = m_path->GetPath();
	sce_paf_strncpy(info->path, path, sce_paf_strlen(m_path->GetPath()) + 1);
	info->language = track->language;
	code = 0;
	VideoProfilerGetCodeFromLanguage(track->language, &code);
	if (code != 0)
		info->languageCode = code;
	info->size = thumbnail->size;
	info->width = thumbnail->width;
	info->height = thumbnail->height;
	info->isProtected = movie->IsProtected();
	info->track = track->index;
	return 0;
}

bool VideoProfilerMp4Media::IsThumbnailSize(SceUInt32 width, SceUInt32 height)
{
	return width <= THUMBNAIL_MAX_WIDTH && height <= THUMBNAIL_MAX_HEIGHT;
}

bool VideoProfilerMp4Media::IsLargerThumbnail(SceUInt32 width, SceUInt32 height,
					      SceUInt32 bestWidth, SceUInt32 bestHeight)
{
	if (!IsThumbnailSize(width, height))
		return false;
	return width * height > bestWidth * bestHeight;
}

bool VideoProfilerMp4Media::IsThumbnailFileSize(SceUInt32 size)
{
	return size <= THUMBNAIL_MAX_SIZE;
}

/* fills info with the largest image of a thumbnail list the shell can show */
int VideoProfilerMp4Media::LoadThumbnailInfo(VideoProfilerMetaData *meta,
					     VideoProfilerImageInfo *info)
{
	bool found;
	SceUInt32 bestWidth = 0;
	SceUInt32 bestHeight = 0;
	int ret = 0;
	FflMp4BoxInfo box;
	VideoProfilerMp4ImageList *list;

	if (meta == NULL || info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_path == NULL || m_path->GetPath() == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (VideoProfilerConvertFflError(SceLibFflMp4_58086C89(m_handle->GetFile(), &box)) != 0)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	list = (VideoProfilerMp4ImageList *)meta->data;
	found = false;
	for (SceUInt32 i = 0; i < list->count; i++) {
		SceUInt32 sample = 0;
		FflMp4MdstInfo mdst;
		FflMp4VisualEntryInfo visual;

		if (VideoProfilerConvertFflError(SceLibFflMp4_7BEFDFBF(
			    m_handle->GetFile(), m_handle->GetMtdtList(0), meta->index, i + 1,
			    m_handle->GetMtsmList(), &sample, &mdst)) != 0)
			continue;
		if (VideoProfilerConvertFflError(SceLibFflMp4_7C8751D6(
			    m_handle->GetFile(), m_handle->GetMtsmList(), sample, mdst.a, &visual)) != 0)
			continue;
		if (IsThumbnailFileSize(mdst.c) && IsThumbnailSize(visual.width, visual.height) &&
		    IsLargerThumbnail(visual.width, visual.height, bestWidth, bestHeight)) {
			info->language = meta->language;
			info->languageCode = meta->languageCode;
			info->size = mdst.c;
			info->width = visual.width;
			info->height = visual.height;
			info->isProtected = false;
			sce_paf_strncpy(info->path, m_path->GetPath(),
					sce_paf_strlen(m_path->GetPath()) + 1);
			info->offset = mdst.b + box.box.offset;
			bestWidth = visual.width;
			bestHeight = visual.height;
			if (list->selection == IMAGE_LIST_FIRST) {
				found = true;
				break;
			}
			found = true;
		}
	}
	if (found)
		return ret;
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

/* fills info from the index-th thumbnail list that has a usable image */
int VideoProfilerMp4Media::LoadThumbnailInfoAt(int index, VideoProfilerImageInfo *info)
{
	VideoProfilerImageInfo image;
	int found;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_path == NULL || m_path->GetPath() == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (sce_paf_strlen(m_path->GetPath()) + 1 > sizeof(info->path))
		return VIDEO_PROFILER_ERROR_NOT_READY;

	found = 0;
	for (int i = 0;; i++) {
		VideoProfilerMetaData *meta;

		if (GetMetaDataAt(VIDEO_PROFILER_META_THUMBNAIL_LIST, i, &meta) != 0)
			return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
		if (LoadThumbnailInfo(meta, &image) != 0)
			continue;
		if (found == index) {
			LoadThumbnailInfo(meta, info);
			return 0;
		}
		found++;
	}
}

int VideoProfilerMp4Media::GetThumbnailInfo(int index, VideoProfilerImageInfo *info)
{
	int ret;

	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_thumbnailInfo != NULL) {
		delete m_thumbnailInfo;
		m_thumbnailInfo = NULL;
	}
	m_thumbnailInfo = new (VideoProfilerGetHeap()) VideoProfilerImageInfo;
	sce_paf_memset(m_thumbnailInfo, 0, sizeof(*m_thumbnailInfo));

	ret = LoadThumbnailInfoAt(index, m_thumbnailInfo);
	if (ret != 0) {
		if (index == 0)
			ret = LoadTrackThumbnailInfo(m_thumbnailInfo);
		if (ret != 0 && index == 0)
			ret = LoadSidecarThumbnailInfo(m_thumbnailInfo);
	}
	if (ret != 0) {
		if (m_thumbnailInfo != NULL) {
			delete m_thumbnailInfo;
			m_thumbnailInfo = NULL;
		}
	} else {
		*info = *m_thumbnailInfo;
	}
	return ret;
}

/* fills info from the thumbnail list in language, or with fallback the best suited usable one */
int VideoProfilerMp4Media::FindThumbnailInfoByLanguage(int language, int fallback,
						       VideoProfilerImageInfo *info)
{
	VideoProfilerImageInfo image;
	VideoProfilerMetaData *meta;
	VideoProfilerMetaData *best;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_path == NULL || m_path->GetPath() == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	meta = NULL;
	if (sce_paf_strlen(m_path->GetPath()) + 1 > sizeof(info->path))
		return VIDEO_PROFILER_ERROR_NOT_READY;

	if (fallback == 0) {
		/* best stays unset when nothing matches, as in the original */
		if (FindMetaDataByLanguage(VIDEO_PROFILER_META_THUMBNAIL_LIST, language, 0, &meta) == 0)
			best = meta;
	} else {
		int bestScore = 0;

		best = NULL;
		for (int i = 0;
		     GetMetaDataAt(VIDEO_PROFILER_META_THUMBNAIL_LIST, i, &meta) == 0; i++) {
			if (best == NULL) {
				if (LoadThumbnailInfo(meta, &image) == 0) {
					best = meta;
					bestScore = GetLanguageScore(meta->language, language);
				}
			} else if (GetLanguageScore(meta->language, language) > bestScore &&
				   LoadThumbnailInfo(meta, &image) == 0) {
				best = meta;
				bestScore = GetLanguageScore(meta->language, language);
			}
		}
	}
	if (best == NULL)
		return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
	LoadThumbnailInfo(best, info);
	return 0;
}

int VideoProfilerMp4Media::FindThumbnailInfo(int language, int fallback,
					     VideoProfilerImageInfo *info)
{
	int ret;

	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_thumbnailInfo != NULL) {
		delete m_thumbnailInfo;
		m_thumbnailInfo = NULL;
	}
	m_thumbnailInfo = new (VideoProfilerGetHeap()) VideoProfilerImageInfo;
	sce_paf_memset(m_thumbnailInfo, 0, sizeof(*m_thumbnailInfo));

	ret = FindThumbnailInfoByLanguage(language, fallback, m_thumbnailInfo);
	if (fallback == 1 && ret != 0) {
		ret = LoadTrackThumbnailInfo(m_thumbnailInfo);
		if (ret != 0)
			ret = LoadSidecarThumbnailInfo(m_thumbnailInfo);
	}
	if (ret != 0) {
		if (m_thumbnailInfo != NULL) {
			delete m_thumbnailInfo;
			m_thumbnailInfo = NULL;
		}
	} else {
		*info = *m_thumbnailInfo;
	}
	return ret;
}

/* the index-th image of all the thumbnail lists */
int VideoProfilerMp4Media::GetChapterImageInfo(int index, VideoProfilerImageInfo *info)
{
	int found;
	bool filled;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_path == NULL || m_path->GetPath() == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	found = 0;
	filled = false;
	for (int i = 0;; i++) {
		VideoProfilerMetaData *meta;
		VideoProfilerMp4ImageList *list;
		FflMp4BoxInfo box;

		if (GetMetaDataAt(VIDEO_PROFILER_META_THUMBNAIL_LIST, i, &meta) != 0)
			break;
		if (VideoProfilerConvertFflError(SceLibFflMp4_58086C89(m_handle->GetFile(),
									&box)) != 0)
			return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

		list = (VideoProfilerMp4ImageList *)meta->data;
		for (SceUInt32 j = 0; j < list->count; j++) {
			SceUInt32 sample = 0;
			FflMp4MdstInfo mdst;
			FflMp4VisualEntryInfo visual;

			if (VideoProfilerConvertFflError(SceLibFflMp4_7BEFDFBF(
				    m_handle->GetFile(), m_handle->GetMtdtList(0), meta->index, j + 1,
				    m_handle->GetMtsmList(), &sample, &mdst)) != 0)
				continue;
			if (VideoProfilerConvertFflError(SceLibFflMp4_7C8751D6(
				    m_handle->GetFile(), m_handle->GetMtsmList(), sample, mdst.a,
				    &visual)) != 0)
				continue;
			if (found == index) {
				sce_paf_memset(info, 0, sizeof(*info));
				info->language = meta->language;
				info->languageCode = meta->languageCode;
				info->size = mdst.c;
				info->width = visual.width;
				info->height = visual.height;
				info->isProtected = false;
				sce_paf_strncpy(info->path, m_path->GetPath(),
						sce_paf_strlen(m_path->GetPath()) + 1);
				info->offset = mdst.b + box.box.offset;
				filled = true;
				break;
			}
			found++;
		}
	}
	if (filled)
		return 0;
	return VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
}

int VideoProfilerMp4Media::ReadChapterImage(int index, SceSize size, void *buffer)
{
	VideoProfilerImageInfo info;
	int ret = GetChapterImageInfo(index, &info);

	if (ret == 0) {
		if (buffer != NULL && size >= info.size)
			ret = ReadFile(info.path, info.offset, info.size, buffer);
		else
			ret = VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	}
	return ret;
}

int VideoProfilerMp4Media::FindAndReadThumbnail(int language, int fallback, SceSize size,
						void *buffer)
{
	VideoProfilerImageInfo info;
	int ret = FindThumbnailInfo(language, fallback, &info);

	if (ret == 0) {
		if (m_thumbnailInfo != NULL) {
			if (buffer != NULL && size >= m_thumbnailInfo->size)
				ret = ReadFile(m_thumbnailInfo->path, m_thumbnailInfo->offset,
					       m_thumbnailInfo->size, buffer);
			else
				ret = VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
		} else {
			ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;
		}
	}
	return ret;
}

int VideoProfilerMp4Media::GetMetaDataSize(int type, int index, SceSize *size)
{
	VideoProfilerMetaData *meta;
	int ret = GetMetaDataAt(type, index, &meta);

	if (ret == 0)
		*size = meta->size;
	return ret;
}

int VideoProfilerMp4Media::FindMetaDataSize(int type, int language, int fallback, SceSize *size)
{
	VideoProfilerMetaData *meta = NULL;
	int ret = FindMetaDataByLanguage(type, language, fallback, &meta);

	if (meta != NULL)
		*size = meta->size;
	return ret;
}

int VideoProfilerMp4Media::GetMetaData(int type, int index, SceSize size,
				       VideoProfilerMetaData *data)
{
	VideoProfilerMetaData *meta;
	SceSize copy;
	int ret = GetMetaDataAt(type, index, &meta);

	if (ret != 0)
		return ret;
	static_cast<VideoProfilerMetaDataInfo &>(*data) = *meta;
	copy = size;
	if (size >= meta->size)
		copy = meta->size;
	sce_paf_memcpy(data->data, meta->data, copy);
	if (size < meta->size)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	return ret;
}

int VideoProfilerMp4Media::FindMetaData(int type, int language, int fallback, SceSize size,
					VideoProfilerMetaData *data)
{
	VideoProfilerMetaData *meta = NULL;
	SceSize copy;
	int ret = FindMetaDataByLanguage(type, language, fallback, &meta);

	if (meta == NULL)
		return ret;
	static_cast<VideoProfilerMetaDataInfo &>(*data) = *meta;
	copy = size;
	if (size >= meta->size)
		copy = meta->size;
	sce_paf_memcpy(data->data, meta->data, copy);
	if (size < meta->size)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	return ret;
}

int VideoProfilerMp4Media::SetContent(VideoProfilerContent *content)
{
	m_content = content;
	return 0;
}

int VideoProfilerMp4Media::GetMetaDataVersion(SceUInt16 *version)
{
	int ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	for (int i = 0; i < m_metaData.GetCount(); i++) {
		VideoProfilerMetaData *meta = m_metaData.GetAt(i);

		if (meta != NULL && meta->type == VIDEO_PROFILER_META_VERSION) {
			SceUInt16 value;

			ret = 0;
			value = 0;
			VideoProfilerReverseBytes(&value, meta->data, sizeof(value));
			*version = value;
			break;
		}
	}
	return ret;
}

int VideoProfilerMp4Media::GetMetaDataFlags(SceUInt32 *flags)
{
	int ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	for (int i = 0; i < m_metaData.GetCount(); i++) {
		VideoProfilerMetaData *meta = m_metaData.GetAt(i);

		if (meta != NULL && meta->type == VIDEO_PROFILER_META_FLAGS) {
			SceUInt32 value;

			ret = 0;
			value = 0;
			VideoProfilerReverseBytes(&value, meta->data, sizeof(value));
			*flags = value;
			break;
		}
	}
	return ret;
}

int VideoProfilerMp4Media::GetMetaDataAttributes(SceUInt32 *attributes)
{
	int ret = VIDEO_PROFILER_ERROR_NOT_AVAILABLE;

	for (int i = 0; i < m_metaData.GetCount(); i++) {
		VideoProfilerMetaData *meta = m_metaData.GetAt(i);

		if (meta != NULL && meta->type == VIDEO_PROFILER_META_ATTRIBUTES) {
			SceUInt32 value;

			ret = 0;
			value = 0;
			VideoProfilerReverseBytes(&value, meta->data, sizeof(value));
			*attributes = value;
			break;
		}
	}
	return ret;
}

/* reads a big-endian rational */
static inline void ReadRational(SceUInt32 (&to)[2], const SceUInt8 *&from)
{
	for (int i = 0; i < 2; i++) {
		VideoProfilerReverseBytes(&to[i], from, sizeof(to[i]));
		from += sizeof(to[i]);
	}
}

/* reads count big-endian rationals */
static inline void ReadRationals(SceUInt32 (*to)[2], const SceUInt8 *&from, int count)
{
	for (int i = 0; i < count; i++)
		ReadRational(to[i], from);
}

int VideoProfilerMp4Media::GetRecordingInfo(VideoProfilerRecordingInfo *info)
{
	VideoProfilerMetaData *meta;
	const SceUInt8 *data;
	int rest;
	SceUInt64 flags;
	int ret;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	sce_paf_memset(info, 0, sizeof(*info));
	ret = GetMetaDataAt(VIDEO_PROFILER_META_RECORDING_INFO, 0, &meta);
	if (ret != 0)
		return ret;

	rest = meta->size;
	data = (const SceUInt8 *)meta->data;
	ret = 0;
	if (rest < (int)sizeof(flags))
		return VIDEO_PROFILER_ERROR_TOO_LARGE;
	flags = 0;
	VideoProfilerReverseBytes(&flags, data, sizeof(flags));
	info->flags = flags;
	data += sizeof(flags);
	rest -= sizeof(flags);

	if (flags & VIDEO_PROFILER_GPS_VERSION) {
		if (rest < (int)sizeof(info->version))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->version, data, sizeof(info->version));
		data += sizeof(info->version);
		rest -= sizeof(info->version);
	}
	if (flags & VIDEO_PROFILER_GPS_LATITUDE_REF) {
		if (rest < (int)sizeof(info->latitudeRef))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->latitudeRef, data, sizeof(info->latitudeRef));
		data += sizeof(info->latitudeRef);
		rest -= sizeof(info->latitudeRef);
	}
	if (flags & VIDEO_PROFILER_GPS_LATITUDE) {
		if (rest < (int)sizeof(info->latitude))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRationals(info->latitude, data, 3);
		rest -= sizeof(info->latitude);
	}
	if (flags & VIDEO_PROFILER_GPS_LONGITUDE_REF) {
		if (rest < (int)sizeof(info->longitudeRef))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->longitudeRef, data, sizeof(info->longitudeRef));
		data += sizeof(info->longitudeRef);
		rest -= sizeof(info->longitudeRef);
	}
	if (flags & VIDEO_PROFILER_GPS_LONGITUDE) {
		if (rest < (int)sizeof(info->longitude))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRationals(info->longitude, data, 3);
		rest -= sizeof(info->longitude);
	}
	if (flags & VIDEO_PROFILER_GPS_ALTITUDE_REF) {
		if (rest < (int)sizeof(info->altitudeRef))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(&info->altitudeRef, data, sizeof(info->altitudeRef));
		data += sizeof(info->altitudeRef);
		rest -= sizeof(info->altitudeRef);
	}
	if (flags & VIDEO_PROFILER_GPS_ALTITUDE) {
		if (rest < (int)sizeof(info->altitude))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRational(info->altitude, data);
		rest -= sizeof(info->altitude);
	}
	if (flags & VIDEO_PROFILER_GPS_TIME_STAMP) {
		if (rest < (int)sizeof(info->timeStamp))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRationals(info->timeStamp, data, 3);
		rest -= sizeof(info->timeStamp);
	}
	if (flags & VIDEO_PROFILER_GPS_STATUS) {
		if (rest < (int)sizeof(info->status))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->status, data, sizeof(info->status));
		data += sizeof(info->status);
		rest -= sizeof(info->status);
	}
	if (flags & VIDEO_PROFILER_GPS_MEASURE_MODE) {
		if (rest < (int)sizeof(info->measureMode))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->measureMode, data, sizeof(info->measureMode));
		data += sizeof(info->measureMode);
		rest -= sizeof(info->measureMode);
	}
	if (flags & VIDEO_PROFILER_GPS_DOP) {
		if (rest < (int)sizeof(info->dop))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRational(info->dop, data);
		rest -= sizeof(info->dop);
	}
	if (flags & VIDEO_PROFILER_GPS_SPEED_REF) {
		if (rest < (int)sizeof(info->speedRef))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->speedRef, data, sizeof(info->speedRef));
		data += sizeof(info->speedRef);
		rest -= sizeof(info->speedRef);
	}
	if (flags & VIDEO_PROFILER_GPS_SPEED) {
		if (rest < (int)sizeof(info->speed))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRational(info->speed, data);
		rest -= sizeof(info->speed);
	}
	if (flags & VIDEO_PROFILER_GPS_TRACK_REF) {
		if (rest < (int)sizeof(info->trackRef))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->trackRef, data, sizeof(info->trackRef));
		data += sizeof(info->trackRef);
		rest -= sizeof(info->trackRef);
	}
	if (flags & VIDEO_PROFILER_GPS_TRACK) {
		if (rest < (int)sizeof(info->track))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRational(info->track, data);
		rest -= sizeof(info->track);
	}
	if (flags & VIDEO_PROFILER_GPS_IMAGE_DIRECTION_REF) {
		if (rest < (int)sizeof(info->imageDirectionRef))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->imageDirectionRef, data, sizeof(info->imageDirectionRef));
		data += sizeof(info->imageDirectionRef);
		rest -= sizeof(info->imageDirectionRef);
	}
	if (flags & VIDEO_PROFILER_GPS_IMAGE_DIRECTION) {
		if (rest < (int)sizeof(info->imageDirection))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		ReadRational(info->imageDirection, data);
		rest -= sizeof(info->imageDirection);
	}
	if (flags & VIDEO_PROFILER_GPS_MAP_DATUM) {
		if (rest < (int)sizeof(info->mapDatum))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->mapDatum, data, sizeof(info->mapDatum));
		data += sizeof(info->mapDatum);
		rest -= sizeof(info->mapDatum);
	}
	if (flags & VIDEO_PROFILER_GPS_DATE_STAMP) {
		if (rest < (int)sizeof(info->dateStamp))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		sce_paf_memcpy(info->dateStamp, data, sizeof(info->dateStamp));
		data += sizeof(info->dateStamp);
		rest -= sizeof(info->dateStamp);
	}
	if (flags & VIDEO_PROFILER_GPS_DIFFERENTIAL) {
		if (rest < (int)sizeof(info->differential))
			return VIDEO_PROFILER_ERROR_TOO_LARGE;
		VideoProfilerReverseBytes(&info->differential, data, sizeof(info->differential));
	}
	return ret;
}

/* puts a thumbnail list item in the CPU's byte order */
int VideoProfilerMp4Media::ConvertThumbnailList(void *data, SceSize size)
{
	VideoProfilerMp4ImageList *list = (VideoProfilerMp4ImageList *)data;
	VideoProfilerMp4ImagePair *pair;
	SceUInt32 value;
	SceSize offset;

	if (size < 8)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	VideoProfilerReverseBytes(&value, &list->selection, sizeof(value));
	sce_paf_memcpy(&list->selection, &value, sizeof(value));
	offset = 12;
	if (size < 12)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	VideoProfilerReverseBytes(&value, &list->count, sizeof(value));
	sce_paf_memcpy(&list->count, &value, sizeof(value));

	pair = list->pairs;
	for (SceUInt16 i = 0; i < list->count; i++) {
		if (offset + sizeof(pair->sample) > size)
			return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
		VideoProfilerReverseBytes(&value, &pair->sample, sizeof(value));
		sce_paf_memcpy(&pair->sample, &value, sizeof(value));
		offset += sizeof(*pair);
		if (offset > size)
			return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
		VideoProfilerReverseBytes(&value, &pair->entry, sizeof(value));
		sce_paf_memcpy(&pair->entry, &value, sizeof(value));
		pair++;
	}
	return 0;
}

/* puts a value list item in the CPU's byte order */
int VideoProfilerMp4Media::ConvertValueList(void *data, SceSize size)
{
	VideoProfilerMp4ValueTable *table = (VideoProfilerMp4ValueTable *)data;
	VideoProfilerMp4ValueEntry *entry;
	SceUInt16 count;
	SceUInt32 value;
	SceSize offset;
	int ret;

	if (size < 2)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	if (table->version != 0)
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	offset = 4;
	if (size < 4)
		return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
	VideoProfilerReverseBytes(&count, &table->count, sizeof(count));
	sce_paf_memcpy(&table->count, &count, sizeof(count));

	ret = 0;
	entry = table->entries;
	for (SceUInt16 i = 0; i < table->count; i++) {
		SceUInt32 *values;

		if (offset + 8 > size)
			return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
		VideoProfilerReverseBytes(&value, &entry->key, sizeof(value));
		sce_paf_memcpy(&entry->key, &value, sizeof(value));
		if (offset + 12 > size)
			return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
		VideoProfilerReverseBytes(&value, &entry->attribute, sizeof(value));
		sce_paf_memcpy(&entry->attribute, &value, sizeof(value));
		offset += 16;
		if (offset > size)
			return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
		VideoProfilerReverseBytes(&count, &entry->count, sizeof(count));
		sce_paf_memcpy(&entry->count, &count, sizeof(count));

		values = entry->values;
		for (SceUInt16 j = 0; j < entry->count; j++) {
			offset += sizeof(*values);
			if (offset > size)
				return VIDEO_PROFILER_ERROR_BUFFER_TOO_SMALL;
			VideoProfilerReverseBytes(&value, values, sizeof(value));
			sce_paf_memcpy(values, &value, sizeof(value));
			values++;
		}
		entry = (VideoProfilerMp4ValueEntry *)values;
	}
	return ret;
}

int VideoProfilerMp4Media::ConvertMetaData(int type, void *data, SceSize size)
{
	int ret = 0;

	switch (type) {
	case VIDEO_PROFILER_META_VALUE_LIST:
		return ConvertValueList(data, size);
	case VIDEO_PROFILER_META_THUMBNAIL_LIST:
		return ConvertThumbnailList(data, size);
	}
	return ret;
}

/* the file's MTDT encodings */
int VideoProfilerMp4Media::ConvertEncoding(SceUInt16 encoding)
{
	switch ((SceInt16)encoding) {
	case 0:
		return VIDEO_PROFILER_META_ENCODING_BINARY;
	case 1:
		return VIDEO_PROFILER_META_ENCODING_ASCII;
	case 2:
		return VIDEO_PROFILER_META_ENCODING_UTF16;
	case 0x101:
		return VIDEO_PROFILER_META_ENCODING_JPEG;
	}
	return VIDEO_PROFILER_META_ENCODING_UNKNOWN;
}

/* copies every MTDT item out of the file */
int VideoProfilerMp4Media::LoadMetaData()
{
	SceUInt32 count = 0;
	int ret;

	ret = VideoProfilerConvertFflError(SceLibFflMp4_9EC15646(m_handle->GetFile(),
								  m_handle->GetMtdtList(0), &count));
	if (ret != 0)
		return ret;
	for (SceUInt32 i = 1; i < count + 1; i++) {
		FflMp4MetadataInfo item;
		VideoProfilerMetaData meta;

		ret = VideoProfilerConvertFflError(SceLibFflMp4_A8C64E59(
			m_handle->GetFile(), m_handle->GetMtdtList(0), i, &item));
		if (ret != 0)
			break;
		meta.index = i;
		meta.type = item.type;
		meta.languageCode = item.language;
		VideoProfilerGetLanguageFromCode(item.language, &meta.language);
		meta.encoding = ConvertEncoding(item.encoding);
		meta.size = item.size;
		meta.utf16 = item.utf16 != 0;
		meta.data = NULL;
		meta.data = _ZnajPN3paf6memory13HeapAllocatorE(item.size, VideoProfilerGetHeap());
		if (meta.data == NULL)
			break;
		ret = VideoProfilerConvertFflError(SceLibFflMp4_93606451(
			m_handle->GetFile(), m_handle->GetMtdtList(0), i, meta.size, meta.data));
		if (ret != 0) {
			if (meta.data != NULL) {
				delete[] (SceUInt8 *)meta.data;
				meta.data = NULL;
			}
			continue;
		}
		ret = ConvertMetaData(meta.type, meta.data, meta.size);
		if (ret != 0) {
			if (meta.data != NULL) {
				delete[] (SceUInt8 *)meta.data;
				meta.data = NULL;
			}
		} else {
			m_metaData.Add(meta.type, meta);
		}
	}
	return ret;
}

int VideoProfilerMp4Media::Initialize()
{
	int ret;

	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	ret = InitializeMedia();
	if (ret != 0)
		return ret;
	LoadMetaData();
	return 0;
}

bool VideoProfilerMp4Media::IsDefaultThumbnailSize(SceUInt32 width, SceUInt32 height)
{
	return width == THUMBNAIL_MAX_WIDTH && height == THUMBNAIL_MAX_HEIGHT;
}
