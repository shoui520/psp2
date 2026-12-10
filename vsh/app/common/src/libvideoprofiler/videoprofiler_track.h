/*
 * A movie's track as the profiler keeps it, and the format details read for each kind of
 * track: AVC and MPEG-4 Part 2 video, AAC audio.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_TRACK_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_TRACK_H

#include <scetypes.h>

#define VIDEO_PROFILER_CODEC_MPEG4	0
#define VIDEO_PROFILER_CODEC_AVC	1
#define VIDEO_PROFILER_CODEC_AAC	100
#define VIDEO_PROFILER_CODEC_TEXT	200
#define VIDEO_PROFILER_CODEC_JPEG	300
#define VIDEO_PROFILER_CODEC_UNKNOWN	(-1)

#define VIDEO_PROFILER_AVC_PROFILE_BASELINE	3
#define VIDEO_PROFILER_AVC_PROFILE_MAIN		4
#define VIDEO_PROFILER_AVC_PROFILE_HIGH		5
#define VIDEO_PROFILER_AVC_PROFILE_OTHER	6

struct VideoProfilerTrack {
	SceUInt32 language;
	SceUInt32 index;		/* the file's track number */
	SceUInt32 flags;		/* the track header's */
	SceUInt64 duration;
	SceUInt32 timescale;
	int codecType;			/* VIDEO_PROFILER_CODEC_* */
	SceUInt8 reserved[2];		/* never written */
	SceInt16 alternateGroup;
	SceInt16 layer;
	SceUInt8 playable;
	SceUInt32 trackId;
	SceInt32 matrix[9];
	int protection;			/* the file's, VIDEO_PROFILER_DRM_TYPE_* */
	SceUInt32 reservedTail;
};

struct VideoProfilerAvcInfo {
	SceUInt32 width;
	SceUInt32 height;
	int profile;			/* VIDEO_PROFILER_AVC_PROFILE_* */
	SceUInt8 levelMajor;
	SceUInt8 levelMinor;
	SceUInt8 profileIdc;
	SceUInt8 levelIdc;
	SceUInt8 profileCompatibility;
	SceUInt8 constraintSet0;
	SceUInt8 constraintSet1;
	SceUInt8 constraintSet2;
	SceUInt8 entropyCodingMode;
	SceUInt32 widthInMbs;
	SceUInt32 heightInMapUnits;
	SceUInt8 hasFramePacking;
	int framePackingType;		/* -1 without frame packing */
	SceUInt32 averageBitrate;
	SceUInt32 maxBitrate;
	SceUInt16 profileValues[6];	/* from the track's profile box, as they come */
	SceUInt8 protectedContent;
};

struct VideoProfilerMpeg4Info {
	SceUInt32 width;
	SceUInt32 height;
	int profile;
	SceUInt8 level;
	SceUInt8 levelMinor;
	SceUInt32 configSize;
	SceUInt8 *config;		/* the decoder specific information */
	SceUInt32 averageBitrate;
	SceUInt32 maxBitrate;
	SceUInt16 profileValues[6];	/* from the track's profile box, as they come */
};

struct VideoProfilerAacInfo {
	SceUInt32 maxBitrate;
	SceUInt32 averageBitrate;
	SceUInt32 sampleRate;
	SceUInt32 channelCount;
	SceUInt8 profileFlag;		/* bit 2 of the track's profile box flags */
	SceUInt32 configSize;
	SceUInt8 *config;		/* the AudioSpecificConfig */
	SceUInt8 sbrPresent;
	SceUInt32 extensionSamplingFrequencyIndex;
	SceUInt32 extensionSamplingFrequency;
	SceUInt8 audioObjectType;
};

/* a movie's thumbnail track: one image sample */
struct VideoProfilerThumbnailInfo {
	SceUInt32 size;
	SceUInt32 width;
	SceUInt32 height;
	char path[260];			/* the movie's, not terminated */
	SceUInt64 offset;
};

/* a track and its format details */
struct VideoProfilerTrackFormat {
	VideoProfilerTrack *track;
	union {
		VideoProfilerAvcInfo *avc;
		VideoProfilerMpeg4Info *mpeg4;
		VideoProfilerAacInfo *aac;
		VideoProfilerThumbnailInfo *thumbnail;
	};
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_TRACK_H */
