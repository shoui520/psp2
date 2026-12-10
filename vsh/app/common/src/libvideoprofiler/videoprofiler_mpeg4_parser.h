/*
 * The MPEG-4 headers the profiler reads from a track's decoder specific information: the
 * visual object sequence up to the video object layer (MPEG-4 Part 2), and the AAC
 * AudioSpecificConfig.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MPEG4_PARSER_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MPEG4_PARSER_H

#include <scetypes.h>

struct VideoProfilerMpeg4Vol {
	SceUInt8 profileAndLevelIndication;
	SceUInt8 visualObjectType;
	SceUInt8 videoObjectTypeIndication;
	SceUInt8 spriteEnable;		/* 1 static, 0x10 GMC */
	SceUInt8 quarterSample;
	SceUInt8 dataPartitioned;
};

struct VideoProfilerAacConfig {
	SceUInt8 audioObjectType;
	SceUInt8 samplingFrequencyIndex;
	SceUInt32 samplingFrequency;		/* when the index is 15 */
	SceUInt8 channelConfiguration;
	SceUInt8 channelCount;			/* from the program config element */
	SceUInt8 sbrPresent;
	SceUInt8 extensionSamplingFrequencyIndex;
	SceUInt32 extensionSamplingFrequency;
	SceUInt8 frameLengthFlag;
	SceUInt8 dependsOnCoreCoder;
	SceUInt16 coreCoderDelay;
	SceUInt8 extensionFlag;
	SceUInt8 version3ExtensionFlag;
};

int VideoProfilerMpeg4ParseVol(const SceUInt8 *data, int size, VideoProfilerMpeg4Vol *vol);
int VideoProfilerAacParseConfig(const SceUInt8 *data, int size, VideoProfilerAacConfig *config);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MPEG4_PARSER_H */
