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
	int language;			/* VIDEO_PROFILER_LANGUAGE_UNKNOWN for a sidecar image */
	SceUInt16 languageCode;		/* the packed ISO 639-2 code, when the file has one */
	SceUInt32 size;
	int width;
	int height;
	bool isProtected;
	SceUInt32 track;		/* the thumbnail track's number, for a track image */
	SceInt64 offset;
	char path[512];
};

/* what a metadata item is */
struct VideoProfilerMetaDataInfo {
	SceUInt32 index;		/* the item's number in the file */
	int type;			/* VIDEO_PROFILER_META_* */
	int language;
	SceUInt16 languageCode;
	int encoding;			/* VIDEO_PROFILER_META_ENCODING_* */
	bool utf16;
	SceSize size;
};

/* a metadata item copied out of the file */
struct VideoProfilerMetaData : VideoProfilerMetaDataInfo {
	void *data;
};

/* a list of values read from a metadata item */
struct VideoProfilerValueList {
	SceUInt32 count;
	int key;
	SceUInt32 *values;
};

/* where and when a video was recorded: the EXIF GPS fields */
struct VideoProfilerRecordingInfo {
	SceUInt64 flags;		/* VIDEO_PROFILER_GPS_*: the fields present */
	SceUInt8 version[4];
	char latitudeRef[2];
	SceUInt32 latitude[3][2];	/* degrees, minutes, seconds as rationals */
	char longitudeRef[2];
	SceUInt32 longitude[3][2];
	SceUInt8 altitudeRef;
	SceUInt32 altitude[2];
	SceUInt32 timeStamp[3][2];
	char status[2];
	char measureMode[2];
	SceUInt32 dop[2];
	char speedRef[2];
	SceUInt32 speed[2];
	char trackRef[2];
	SceUInt32 track[2];
	char imageDirectionRef[2];
	SceUInt32 imageDirection[2];
	char mapDatum[16];
	char dateStamp[11];
	SceUInt16 differential;
};

#define VIDEO_PROFILER_GPS_VERSION		0x00001
#define VIDEO_PROFILER_GPS_LATITUDE_REF		0x00002
#define VIDEO_PROFILER_GPS_LATITUDE		0x00004
#define VIDEO_PROFILER_GPS_LONGITUDE_REF	0x00008
#define VIDEO_PROFILER_GPS_LONGITUDE		0x00010
#define VIDEO_PROFILER_GPS_ALTITUDE_REF		0x00020
#define VIDEO_PROFILER_GPS_ALTITUDE		0x00040
#define VIDEO_PROFILER_GPS_TIME_STAMP		0x00080
#define VIDEO_PROFILER_GPS_STATUS		0x00100
#define VIDEO_PROFILER_GPS_MEASURE_MODE		0x00200
#define VIDEO_PROFILER_GPS_DOP			0x00400
#define VIDEO_PROFILER_GPS_SPEED_REF		0x00800
#define VIDEO_PROFILER_GPS_SPEED		0x01000
#define VIDEO_PROFILER_GPS_TRACK_REF		0x02000
#define VIDEO_PROFILER_GPS_TRACK		0x04000
#define VIDEO_PROFILER_GPS_IMAGE_DIRECTION_REF	0x08000
#define VIDEO_PROFILER_GPS_IMAGE_DIRECTION	0x10000
#define VIDEO_PROFILER_GPS_MAP_DATUM		0x20000
#define VIDEO_PROFILER_GPS_DATE_STAMP		0x40000
#define VIDEO_PROFILER_GPS_DIFFERENTIAL		0x80000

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
