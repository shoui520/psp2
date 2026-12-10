/*
 * A video file's media: its thumbnails, chapter images, titles and other metadata. The base
 * class finds a thumbnail in the .THM or .JPG file kept beside the video; the MP4 media reads
 * the rest from the file itself.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MEDIA_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MEDIA_H

#include <scetypes.h>

#include "videoprofiler_error.h"
#include "videoprofiler_path.h"

class VideoProfilerContent;
class VideoProfilerMp4FflHndl;

/* where an image is: a range of a file */
struct VideoProfilerImageInfo {
	int format;
	SceUInt16 formatDetail;
	SceUInt32 size;
	int width;
	int height;
	bool embedded;
	int attribute;
	SceInt64 offset;
	char path[512];
};

/* the format of a .THM or .JPG thumbnail */
#define VIDEO_PROFILER_IMAGE_FORMAT_JPEG	19

/* a metadata item copied out of the file */
struct VideoProfilerMetaData {
	int type;
	int language;
	int index;
	int attribute;
	int reserved;
	int encoding;
	SceSize size;
	void *data;
};

/* a list of values read from a metadata item */
struct VideoProfilerValueList {
	SceUInt32 count;
	int key;
	SceUInt32 *values;
};

struct VideoProfilerRecordingInfo;

class VideoProfilerMediaInterface {
public:
	virtual ~VideoProfilerMediaInterface() {}
	virtual int GetTitle(int language, SceSize size, int fallback, int *foundLanguage,
			     char *title) = 0;
	virtual int GetValueCount(int *key, SceUInt32 *count) = 0;
	virtual int GetValues(int *key, VideoProfilerValueList *list) = 0;
	virtual int GetThumbnailInfo(int index, VideoProfilerImageInfo *info) = 0;
	virtual int FindThumbnailInfo(int language, int fallback,
				      VideoProfilerImageInfo *info) = 0;
	virtual int GetChapterImageInfo(int index, VideoProfilerImageInfo *info) = 0;
	virtual int ReadChapterImage(int index, SceSize size, void *buffer) = 0;
	virtual int ReadThumbnail(int index, SceSize size, void *buffer) = 0;
	virtual int FindAndReadThumbnail(int language, int fallback, SceSize size,
					 void *buffer) = 0;
	virtual int GetMetaDataSize(int type, int index, SceSize *size) = 0;
	virtual int FindMetaDataSize(int type, int language, int fallback, SceSize *size) = 0;
	virtual int GetMetaData(int type, int index, SceSize size, VideoProfilerMetaData *data) = 0;
	virtual int FindMetaData(int type, int language, int fallback, SceSize size,
				 VideoProfilerMetaData *data) = 0;
	virtual int SetContent(VideoProfilerContent *content) = 0;
	virtual int GetMetaDataVersion(SceUInt16 *version) = 0;
	virtual int GetMetaDataFlags(SceUInt32 *flags) = 0;
	virtual int GetMetaDataAttributes(SceUInt32 *attributes) = 0;
	virtual int GetRecordingInfo(VideoProfilerRecordingInfo *info) = 0;
	virtual int Initialize() = 0;
	virtual int Terminate() = 0;
};

class VideoProfilerMedia : public VideoProfilerMediaInterface {
public:
	VideoProfilerMedia(VideoProfilerMp4FflHndl *handle);
	virtual ~VideoProfilerMedia();
	virtual int GetTitle(int language, SceSize size, int fallback, int *foundLanguage,
			     char *title);
	virtual int GetValueCount(int *key, SceUInt32 *count);
	virtual int GetValues(int *key, VideoProfilerValueList *list);
	virtual int GetThumbnailInfo(int index, VideoProfilerImageInfo *info);
	virtual int FindThumbnailInfo(int language, int fallback, VideoProfilerImageInfo *info);
	virtual int GetChapterImageInfo(int index, VideoProfilerImageInfo *info)
	{
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	}
	virtual int ReadChapterImage(int index, SceSize size, void *buffer)
	{
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	}
	virtual int ReadThumbnail(int index, SceSize size, void *buffer);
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

	int InitializeMedia();
	int TerminateMedia();
	int LoadSidecarThumbnailInfo(VideoProfilerImageInfo *info);
	int ReadFile(const char *path, SceInt64 offset, SceSize size, void *buffer);

protected:
	VideoProfilerMp4FflHndl *m_handle;
	VideoProfilerImageInfo *m_thumbnailInfo;
	VideoProfilerPath *m_path;
	VideoProfilerContent *m_content;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MEDIA_H */
