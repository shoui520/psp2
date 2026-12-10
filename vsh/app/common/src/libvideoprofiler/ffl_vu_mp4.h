/*
 * The parts of SceLibFflVuMp4 (libSenvuabsFFsdk's MP4 reader) the video profiler calls.
 * The library exports no names, so the functions keep their NIDs; the structures hold only
 * the fields read here.
 */
#ifndef LIBVIDEOPROFILER_FFL_VU_MP4_H
#define LIBVIDEOPROFILER_FFL_VU_MP4_H

#include <scetypes.h>

typedef int (*FflVuMp4ReadFunction)(void *file, void *buffer, SceInt64 size, SceInt64 *readSize);
typedef int (*FflVuMp4SyncFunction)(void *file);
typedef int (*FflVuMp4SeekFunction)(void *file, SceInt64 offset, int whence);
typedef int (*FflVuMp4TellFunction)(void *file, SceInt64 *position);
typedef int (*FflVuMp4GetSizeFunction)(void *file, SceInt64 *size);

/* the file functions get the file handle the reader was opened with, the rest context */
struct FflVuMp4Callbacks {
	void *context;
	FflVuMp4ReadFunction read;
	FflVuMp4SyncFunction sync;
	FflVuMp4SeekFunction seek;
	FflVuMp4TellFunction tell;
	FflVuMp4GetSizeFunction getSize;
	void *(*malloc)(void *context, SceUInt64 size);
	void (*free)(void *context, void *ptr);
	int (*strncmp)(void *context, const char *string1, const char *string2, SceUInt64 count);
	char *(*strncpy)(void *context, char *dst, SceUInt64 dstSize, const char *src,
			 SceUInt64 count);
	int (*memcmp)(void *context, const void *buffer1, const void *buffer2, SceUInt64 count);
	void *(*memcpy)(void *context, void *dst, SceUInt64 dstSize, const void *src,
			SceUInt64 count);
	void *(*memmove)(void *context, void *dst, SceUInt64 dstSize, const void *src,
			 SceUInt64 count);
	void *(*memset)(void *context, void *dst, int c, SceUInt64 count);
};

struct FflVuMp4ReaderParam {
	SceUInt32 bufferSize;
	SceUInt32 flags;
};

struct FflVuMp4MovieInfo {
	SceUChar8 reserved[0x170];
};

struct FflVuMp4TrackInfo {
	SceUChar8 reserved[0x20];
};

struct FflVuMp4MediaInfo {
	SceUInt32 reserved[3];
	SceUInt32 timescale;
	SceUInt32 reservedMid[6];
	SceUInt16 entryCount;		/* of the time-to-sample table */
	SceUInt16 reservedTail[7];
};

struct FflVuMp4TimeToSample {
	SceUInt32 reserved[2];
	SceUInt32 duration;		/* in the media's timescale */
	SceUInt32 reservedTail[3];
};

struct FflVuMp4Sample {
	SceUInt32 size;
	SceUInt32 reserved;
	SceUInt64 offset;		/* in the file */
	SceUInt32 duration;
	SceUInt32 reservedTail[23];
};

/* the library's errors, which VideoProfilerConvertFflError turns into the profiler's */
#define FFL_VU_MP4_ERROR_INVALID_ARGUMENT	0x00000001
#define FFL_VU_MP4_ERROR_NOT_READY		0x00000002
#define FFL_VU_MP4_ERROR_NO_MEMORY		0x00000100
#define FFL_VU_MP4_ERROR_INTERNAL		0x00000101
#define FFL_VU_MP4_ERROR_NOT_AVAILABLE		0x00000200
#define FFL_VU_MP4_ERROR_FAILED			0x00000201
#define FFL_VU_MP4_ERROR_TOO_LARGE		0x00001000
#define FFL_VU_MP4_ERROR_FATAL			0x10000000

extern "C" {

int SceLibFflVuMp4_2DD28439(const FflVuMp4Callbacks *callbacks, void **library);
int SceLibFflVuMp4_81BE7CA2(void *library);
int SceLibFflVuMp4_A10EBDA3(void *library, const FflVuMp4ReaderParam *param, void **reader);
int SceLibFflVuMp4_3F40ABF3(void *reader);
int SceLibFflVuMp4_18AF7E91(void *reader, void *file, SceUInt64 offset, SceUInt64 size,
			    void **movie);
int SceLibFflVuMp4_29BD5D63(void *reader, void *movie);
int SceLibFflVuMp4_85737DF2(void *reader, void *movie, FflVuMp4MovieInfo *info);
int SceLibFflVuMp4_C2067EA9(void *reader, void *file, SceUInt64 offset, SceUInt64 size,
			    int trackId, void **track);
int SceLibFflVuMp4_C1C622EC(void *reader, void *track);
int SceLibFflVuMp4_8A7EE21B(void *reader, void *track, FflVuMp4TrackInfo *info);
int SceLibFflVuMp4_BDE7E438(void *reader, void *track, int index, FflVuMp4MediaInfo *info);
int SceLibFflVuMp4_8E4BE7AD(void *reader, void *track, int mediaIndex, int entry,
			    FflVuMp4TimeToSample *timeToSample);
int SceLibFflVuMp4_BB5BDFF8(void *reader, void *track, SceUInt64 time, int mediaIndex,
			    int direction, SceUInt64 *sampleTime, FflVuMp4Sample *sample);

}

int VideoProfilerConvertFflError(int error);

#endif /* LIBVIDEOPROFILER_FFL_VU_MP4_H */
