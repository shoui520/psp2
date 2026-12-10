/*
 * An MP4 file's media: titles, thumbnails, chapter images and the rest of the metadata the
 * file's MTDT boxes carry, read through SceLibFflMp4.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MP4_MEDIA_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MP4_MEDIA_H

#include <scetypes.h>

#include "videoprofiler_media.h"
#include "videoprofiler_mp4_ffl_hndl.h"

/* metadata item types (VideoProfilerMetaData.type) */
#define VIDEO_PROFILER_META_TITLE		1
#define VIDEO_PROFILER_META_VERSION		11
#define VIDEO_PROFILER_META_VALUE_LIST		13
#define VIDEO_PROFILER_META_THUMBNAIL_LIST	0x0A04
#define VIDEO_PROFILER_META_FLAGS		0x0A0A
#define VIDEO_PROFILER_META_ATTRIBUTES		0x0A0B
#define VIDEO_PROFILER_META_RECORDING_INFO	0x0E04

/* VideoProfilerMetaData.encoding */
#define VIDEO_PROFILER_META_ENCODING_BINARY	0
#define VIDEO_PROFILER_META_ENCODING_ASCII	1
#define VIDEO_PROFILER_META_ENCODING_UTF16	2
#define VIDEO_PROFILER_META_ENCODING_JPEG	3
#define VIDEO_PROFILER_META_ENCODING_UNKNOWN	4

class VideoProfilerMp4Media : public VideoProfilerMedia {
public:
	VideoProfilerMp4Media(VideoProfilerMp4FflHndl *handle);
	virtual ~VideoProfilerMp4Media();
	virtual int GetTitle(int language, SceSize size, int fallback, int *foundLanguage,
			     char *title);
	virtual int GetValueCount(int *key, SceUInt32 *count);
	virtual int GetValues(int *key, VideoProfilerValueList *list);
	virtual int GetThumbnailInfo(int index, VideoProfilerImageInfo *info);
	virtual int FindThumbnailInfo(int language, int fallback, VideoProfilerImageInfo *info);
	virtual int GetChapterImageInfo(int index, VideoProfilerImageInfo *info);
	virtual int ReadChapterImage(int index, SceSize size, void *buffer);
	virtual int ReadThumbnail(int index, SceSize size, void *buffer)
	{
		return VideoProfilerMedia::ReadThumbnail(index, size, buffer);
	}
	virtual int FindAndReadThumbnail(int language, int fallback, SceSize size, void *buffer);
	virtual int GetMetaDataSize(int type, int index, SceSize *size);
	virtual int FindMetaDataSize(int type, int language, int fallback, SceSize *size);
	virtual int GetMetaData(int type, int index, SceSize size, VideoProfilerMetaData *data);
	virtual int FindMetaData(int type, int language, int fallback, SceSize size,
				 VideoProfilerMetaData *data);
	virtual int SetContent(VideoProfilerContent *content);
	virtual int GetMetaDataVersion(SceUInt16 *version);
	virtual int GetMetaDataFlags(SceUInt32 *flags);
	virtual int GetMetaDataAttributes(SceUInt32 *attributes);
	virtual int GetRecordingInfo(VideoProfilerRecordingInfo *info);
	virtual int Initialize();
	virtual int Terminate();

	/* how well an item's language suits the one asked for: 2 the same, 1 English, 0 other */
	int GetLanguageScore(int language, int wanted);
	/* the index-th item of a type */
	int GetMetaDataAt(int type, int index, VideoProfilerMetaData **meta);
	/* the item of a type in a language, or with fallback the best suited one */
	int FindMetaDataByLanguage(int type, int language, int fallback,
				   VideoProfilerMetaData **meta);
	int LoadValueList(int *key);
	int LoadTrackThumbnailInfo(VideoProfilerImageInfo *info);
	static bool IsThumbnailSize(SceUInt32 width, SceUInt32 height);
	static bool IsLargerThumbnail(SceUInt32 width, SceUInt32 height, SceUInt32 bestWidth,
				      SceUInt32 bestHeight);
	static bool IsThumbnailFileSize(SceUInt32 size);
	int LoadThumbnailInfo(VideoProfilerMetaData *meta, VideoProfilerImageInfo *info);
	int LoadThumbnailInfoAt(int index, VideoProfilerImageInfo *info);
	int FindThumbnailInfoByLanguage(int language, int fallback, VideoProfilerImageInfo *info);
	int ConvertThumbnailList(void *data, SceSize size);
	int ConvertValueList(void *data, SceSize size);
	int ConvertMetaData(int type, void *data, SceSize size);
	int ConvertEncoding(SceUInt16 encoding);
	int LoadMetaData();
	static bool IsDefaultThumbnailSize(SceUInt32 width, SceUInt32 height);

private:
	VideoProfilerValueList *m_valueList;
	VideoProfilerFflListCache<int, VideoProfilerMetaData> m_metaData;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MP4_MEDIA_H */
