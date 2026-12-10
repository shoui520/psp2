/*
 * MPEG-4 headers read from a track's decoder specific information: the visual object sequence
 * header up to the video object layer, and the AAC AudioSpecificConfig.
 */
#include <scetypes.h>
#include <std/string.h>
#include "videoprofiler_avc_parser.h"
#include "videoprofiler_mpeg4_parser.h"

#define VISUAL_OBJECT_SEQUENCE_START_CODE	0xB0
#define VISUAL_OBJECT_SEQUENCE_END_CODE		0xB1
#define USER_DATA_START_CODE			0xB2
#define VISUAL_OBJECT_START_CODE		0xB5
#define VIDEO_OBJECT_START_CODE_LAST		0x1F
#define VIDEO_OBJECT_LAYER_START_CODE_FIRST	0x20
#define VIDEO_OBJECT_LAYER_START_CODE_LAST	0x2F

#define VISUAL_OBJECT_TYPE_VIDEO		1
#define VISUAL_OBJECT_TYPE_STILL_TEXTURE	2

#define VOL_SHAPE_RECTANGULAR			0
#define VOL_SHAPE_BINARY_ONLY			2
#define VOL_SHAPE_GRAYSCALE			3

#define SPRITE_STATIC				1
#define SPRITE_GMC				0x10

#define ASPECT_RATIO_EXTENDED_PAR		15

#define AUDIO_OBJECT_TYPE_AAC_LC		2
#define AUDIO_OBJECT_TYPE_SBR			5
#define SAMPLING_FREQUENCY_ESCAPE		15
#define SYNC_EXTENSION_TYPE_SBR			0x2B7

/* the auxiliary components of each video_object_layer_shape_extension */
static const SceUInt8 s_auxCompCount[16] = { 1, 1, 2, 2, 3, 1, 2, 1, 1, 2, 3, 2, 3, 0, 0, 0 };

/* a start code, the prefix 0x000001 and the value, kept big-endian; the low byte is the value */
union VideoProfilerStartCode {
	SceUInt32 code;
	SceUInt8 bytes[4];
};

static inline int ReadStartCode(VideoProfilerBitReader *reader, VideoProfilerStartCode *startCode)
{
	int ret = VideoProfilerBitReaderRead(reader, 8, &startCode->bytes[3], 8);

	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(reader, 8, &startCode->bytes[2], 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(reader, 8, &startCode->bytes[1], 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(reader, 8, &startCode->bytes[0], 8);
	return ret;
}

/* the size of vop_time_increment */
static inline int TimeIncrementBits(SceUInt16 resolution)
{
	SceUInt32 rest;
	SceUInt32 bits;
	SceUInt32 mask;
	int log2;

	if (resolution == 0)
		return -1;
	if (resolution == 1)
		return 0;
	for (bits = 2, rest = resolution >> 2; rest != 0; bits++)
		rest >>= 1;
	mask = (1 << bits) - 2;
	log2 = 1;
	for (; bits > 2; bits--)
		log2++;
	return log2 + ((SceUInt16)(resolution & mask) != 0);
}

int VideoProfilerMpeg4ParseVol(const SceUInt8 *data, int size, VideoProfilerMpeg4Vol *vol)
{
	SceUInt8 grayscaleQuantMat[2][64];	/* non-intra, intra */
	SceUInt8 marker;
	SceUInt8 isVisualObjectIdentifier = 0;
	SceUInt8 randomAccessibleVol = 0;
	SceUInt8 isObjectLayerIdentifier = 0;
	SceUInt8 verid = 0;
	SceUInt8 priority = 0;
	SceUInt8 aspectRatioInfo;
	SceUInt8 volControlParameters;
	SceUInt8 shapeExtension = 0;
	SceUInt8 fixedVopRate;
	SceUInt8 interlaced;
	SceUInt8 obmcDisable;
	SceUInt8 warpingPoints;
	SceUInt8 warpingAccuracy;
	SceUInt8 brightnessChange;
	SceUInt8 not8Bit;
	SceUInt8 bitsPerPixel;
	SceUInt8 compositionMethod;
	SceUInt8 linearComposition;
	SceUInt8 quantType;
	SceUInt8 loadNonIntraQuantMat;
	SceUInt8 complexityEstimationDisable;
	SceUInt8 textureSet1Disable;
	SceUInt8 textureSet2Disable;
	SceUInt8 motionCompensationDisable;
	SceUInt8 resyncMarkerDisable;
	SceUInt8 visualObjectVerid;
	SceUInt8 visualObjectPriority;
	SceUInt8 videoSignalType;
	SceUInt8 videoFormat;
	SceUInt8 videoRange;
	SceUInt8 colourDescription;
	SceUInt8 colourPrimaries;
	SceUInt8 transferCharacteristics;
	SceUInt8 matrixCoefficients;
	SceUInt8 parWidth;
	SceUInt8 parHeight;
	SceUInt8 chromaFormat;
	SceUInt8 lowDelay;
	SceUInt8 vbvParameters;
	SceUInt8 latterHalfVbvBufferSize;
	SceUInt8 lowLatencySprite;
	SceUInt8 sadctDisable;
	SceUInt8 quantPrecision;
	SceUInt8 noGrayQuantUpdate;
	SceUInt8 loadIntraQuantMat;
	SceUInt8 intraQuantMat;
	SceUInt8 nonIntraQuantMat;
	SceUInt8 loadIntraQuantMatGrayscale;
	SceUInt8 loadNonIntraQuantMatGrayscale;
	SceUInt8 estimationMethod;
	SceUInt8 shapeComplexityDisable;
	SceUInt8 shapeComplexity;
	SceUInt8 textureSet1;
	SceUInt8 textureSet2;
	SceUInt8 motionCompensation;
	SceUInt8 version2Disable;
	SceUInt8 version2;
	SceUInt8 nonIntraValue;
	SceUInt8 value;
	SceUInt8 shape;
	SceUInt16 timeIncrementResolution;
	SceUInt16 firstHalfBitRate;
	SceUInt16 latterHalfBitRate;
	SceUInt16 firstHalfVbvOccupancy;
	SceUInt16 latterHalfVbvOccupancy;
	SceUInt16 firstHalfVbvBufferSize;
	SceUInt16 width;
	SceUInt16 height;
	SceUInt16 spriteWidth;
	SceUInt16 spriteHeight;
	SceUInt16 spriteLeft;
	SceUInt16 spriteTop;
	VideoProfilerStartCode startCode;
	SceUInt32 fixedVopTimeIncrement;
	VideoProfilerBitReader reader;
	int ret;

	ret = VideoProfilerBitReaderInit(&reader, data, size);
	if (ret < 0)
		return ret;
	sce_paf_memset(vol, 0, sizeof(*vol));

	ret = ReadStartCode(&reader, &startCode);
	if (ret < 0)
		return ret;
	for (;;) {
		if ((SceUInt8)startCode.code != VISUAL_OBJECT_SEQUENCE_START_CODE)
			return -1;
		ret = VideoProfilerBitReaderRead(&reader, 8, &vol->profileAndLevelIndication, 8);
		if (ret < 0)
			return ret;
		ret = ReadStartCode(&reader, &startCode);
		if (ret < 0)
			return ret;
		while ((SceUInt8)startCode.code == USER_DATA_START_CODE) {
			ret = ReadStartCode(&reader, &startCode);
			if (ret < 0)
				return ret;
		}
		if ((SceUInt8)startCode.code != VISUAL_OBJECT_START_CODE)
			return -1;

		/* VisualObject() */
		ret = VideoProfilerBitReaderRead(&reader, 1, &isVisualObjectIdentifier, 8);
		if (ret < 0)
			return ret;
		if (isVisualObjectIdentifier != 0) {
			ret = VideoProfilerBitReaderRead(&reader, 4, &visualObjectVerid, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 3, &visualObjectPriority, 8);
			if (ret < 0)
				return ret;
		}
		ret = VideoProfilerBitReaderRead(&reader, 4, &vol->visualObjectType, 8);
		if (ret < 0)
			return ret;
		if (vol->visualObjectType == VISUAL_OBJECT_TYPE_VIDEO ||
		    vol->visualObjectType == VISUAL_OBJECT_TYPE_STILL_TEXTURE) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &videoSignalType, 8);
			if (ret < 0)
				return ret;
			if (videoSignalType != 0) {
				ret = VideoProfilerBitReaderRead(&reader, 3, &videoFormat, 8);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 1, &videoRange, 8);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 1, &colourDescription, 8);
				if (ret < 0)
					return ret;
				if (colourDescription != 0) {
					ret = VideoProfilerBitReaderRead(&reader, 8, &colourPrimaries, 8);
					if (ret < 0)
						return ret;
					ret = VideoProfilerBitReaderRead(&reader, 8,
									 &transferCharacteristics, 8);
					if (ret < 0)
						return ret;
					ret = VideoProfilerBitReaderRead(&reader, 8, &matrixCoefficients, 8);
					if (ret < 0)
						return ret;
				}
			}
		}

		/* next_start_code() */
		reader.next++;
		reader.bitOffset = 0;
		reader.byteCount++;

		ret = ReadStartCode(&reader, &startCode);
		if (ret < 0)
			return ret;
		while ((SceUInt8)startCode.code == USER_DATA_START_CODE) {
			ret = ReadStartCode(&reader, &startCode);
			if (ret < 0)
				return ret;
		}
		if (vol->visualObjectType == VISUAL_OBJECT_TYPE_VIDEO)
			break;
		ret = ReadStartCode(&reader, &startCode);
		if (ret < 0)
			return ret;
		if ((SceUInt8)startCode.code == VISUAL_OBJECT_SEQUENCE_END_CODE)
			return 0;
	}

	if ((SceUInt8)startCode.code > VIDEO_OBJECT_START_CODE_LAST)
		return -1;
	ret = ReadStartCode(&reader, &startCode);
	if (ret < 0)
		return ret;
	if ((SceUInt8)startCode.code < VIDEO_OBJECT_LAYER_START_CODE_FIRST ||
	    (SceUInt8)startCode.code > VIDEO_OBJECT_LAYER_START_CODE_LAST)
		return -1;

	/* VideoObjectLayer() */
	ret = VideoProfilerBitReaderRead(&reader, 1, &randomAccessibleVol, 8);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 8, &vol->videoObjectTypeIndication, 8);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 1, &isObjectLayerIdentifier, 8);
	if (ret < 0)
		return ret;
	verid = 1;
	if (isObjectLayerIdentifier != 0) {
		ret = VideoProfilerBitReaderRead(&reader, 4, &verid, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 3, &priority, 8);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 4, &aspectRatioInfo, 8);
	if (ret < 0)
		return ret;
	if (aspectRatioInfo == ASPECT_RATIO_EXTENDED_PAR) {
		ret = VideoProfilerBitReaderRead(&reader, 8, &parWidth, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 8, &parHeight, 8);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &volControlParameters, 8);
	if (ret < 0)
		return ret;
	if (volControlParameters != 0) {
		ret = VideoProfilerBitReaderRead(&reader, 2, &chromaFormat, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 1, &lowDelay, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 1, &vbvParameters, 8);
		if (ret < 0)
			return ret;
		if (vbvParameters != 0) {
			ret = VideoProfilerBitReaderRead(&reader, 15, &firstHalfBitRate, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 15, &latterHalfBitRate, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 15, &firstHalfVbvBufferSize, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 3, &latterHalfVbvBufferSize, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 11, &firstHalfVbvOccupancy, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 15, &latterHalfVbvOccupancy, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
		}
	}
	ret = VideoProfilerBitReaderRead(&reader, 2, &shape, 8);
	if (ret < 0)
		return ret;
	if (shape == VOL_SHAPE_GRAYSCALE && verid != 1) {
		ret = VideoProfilerBitReaderRead(&reader, 4, &shapeExtension, 8);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 16, &timeIncrementResolution, 16);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 1, &fixedVopRate, 8);
	if (ret < 0)
		return ret;
	if (fixedVopRate != 0) {
		ret = VideoProfilerBitReaderRead(&reader, TimeIncrementBits(timeIncrementResolution),
						 &fixedVopTimeIncrement, 32);
		if (ret < 0)
			return ret;
	}

	if (shape != VOL_SHAPE_BINARY_ONLY) {
		if (shape == VOL_SHAPE_RECTANGULAR) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 13, &width, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 13, &height, 16);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
		}
		ret = VideoProfilerBitReaderRead(&reader, 1, &interlaced, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 1, &obmcDisable, 8);
		if (ret < 0)
			return ret;
		if (verid == 1) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &vol->spriteEnable, 8);
			if (ret < 0)
				return ret;
		} else {
			ret = VideoProfilerBitReaderRead(&reader, 2, &vol->spriteEnable, 8);
			if (ret < 0)
				return ret;
		}
		if (vol->spriteEnable == SPRITE_STATIC || vol->spriteEnable == SPRITE_GMC) {
			if (vol->spriteEnable != SPRITE_GMC) {
				ret = VideoProfilerBitReaderRead(&reader, 13, &spriteWidth, 16);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 13, &spriteHeight, 16);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 13, &spriteLeft, 16);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 13, &spriteTop, 16);
				if (ret < 0)
					return ret;
				ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
				if (ret < 0)
					return ret;
			}
			ret = VideoProfilerBitReaderRead(&reader, 6, &warpingPoints, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 2, &warpingAccuracy, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &brightnessChange, 8);
			if (ret < 0)
				return ret;
			if (vol->spriteEnable != SPRITE_GMC) {
				ret = VideoProfilerBitReaderRead(&reader, 1, &lowLatencySprite, 8);
				if (ret < 0)
					return ret;
			}
		}
		if (verid != 1 && shape != VOL_SHAPE_RECTANGULAR) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &sadctDisable, 8);
			if (ret < 0)
				return ret;
		}
		ret = VideoProfilerBitReaderRead(&reader, 1, &not8Bit, 8);
		if (ret < 0)
			return ret;
		if (not8Bit != 0) {
			ret = VideoProfilerBitReaderRead(&reader, 4, &quantPrecision, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 4, &bitsPerPixel, 8);
			if (ret < 0)
				return ret;
		}
		if (shape == VOL_SHAPE_GRAYSCALE) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &noGrayQuantUpdate, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &compositionMethod, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &linearComposition, 8);
			if (ret < 0)
				return ret;
		}
		ret = VideoProfilerBitReaderRead(&reader, 1, &quantType, 8);
		if (ret < 0)
			return ret;
		if (quantType != 0) {
			/* the matrices themselves are not read */
			ret = VideoProfilerBitReaderRead(&reader, 1, &loadIntraQuantMat, 8);
			if (ret < 0)
				return ret;
			if (loadIntraQuantMat != 0) {
				ret = VideoProfilerBitReaderRead(&reader, 1, &intraQuantMat, 8);
				if (ret < 0)
					return ret;
			}
			ret = VideoProfilerBitReaderRead(&reader, 1, &loadNonIntraQuantMat, 8);
			if (ret < 0)
				return ret;
			if (loadNonIntraQuantMat != 0) {
				ret = VideoProfilerBitReaderRead(&reader, 1, &nonIntraQuantMat, 8);
				if (ret < 0)
					return ret;
			}
			if (shape == VOL_SHAPE_GRAYSCALE && s_auxCompCount[shapeExtension] != 0) {
				SceUInt32 i = 0;

				do {
					ret = VideoProfilerBitReaderRead(&reader, 1,
									 &loadIntraQuantMatGrayscale, 8);
					if (ret < 0)
						return ret;
					if (loadIntraQuantMatGrayscale != 0) {
						SceUInt8 last = 1;

						SceUInt8 *entry = grayscaleQuantMat[1];

						value = 1;
						ret = 0;
						for (int j = 0; j < 64; j++) {
							if (value != 0) {
								ret = VideoProfilerBitReaderRead(&reader, 8,
												 &value, 8);
								if (value != 0)
									last = value;
							}
							*entry++ = last;
						}
						if (ret < 0)
							return ret;
					}
					ret = VideoProfilerBitReaderRead(&reader, 1,
									 &loadNonIntraQuantMatGrayscale, 8);
					if (ret < 0)
						return ret;
					if (loadNonIntraQuantMatGrayscale != 0) {
						SceUInt8 last = 1;

						SceUInt8 *entry = grayscaleQuantMat[0];

						nonIntraValue = 1;
						ret = 0;
						for (int j = 0; j < 64; j++) {
							if (nonIntraValue != 0) {
								ret = VideoProfilerBitReaderRead(&reader, 8,
												 &nonIntraValue, 8);
								if (nonIntraValue != 0)
									last = nonIntraValue;
							}
							*entry++ = last;
						}
						if (ret < 0)
							return ret;
					}
				} while (++i < s_auxCompCount[shapeExtension]);
			}
		}
	}

	if (verid != 1) {
		ret = VideoProfilerBitReaderRead(&reader, 1, &vol->quarterSample, 8);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &complexityEstimationDisable, 8);
	if (ret < 0)
		return ret;
	if (complexityEstimationDisable == 0) {
		/* define_vop_complexity_estimation_header() */
		ret = VideoProfilerBitReaderRead(&reader, 2, &estimationMethod, 8);
		if (ret < 0)
			return ret;
		if (estimationMethod == 0 || estimationMethod == 1) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &shapeComplexityDisable, 8);
			if (ret < 0)
				return ret;
			if (shapeComplexityDisable == 0) {
				ret = VideoProfilerBitReaderRead(&reader, 6, &shapeComplexity, 8);
				if (ret < 0)
					return ret;
			}
			ret = VideoProfilerBitReaderRead(&reader, 1, &textureSet1Disable, 8);
			if (ret < 0)
				return ret;
			if (textureSet1Disable == 0) {
				ret = VideoProfilerBitReaderRead(&reader, 4, &textureSet1, 8);
				if (ret < 0)
					return ret;
			}
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			ret = VideoProfilerBitReaderRead(&reader, 1, &textureSet2Disable, 8);
			if (ret < 0)
				return ret;
			if (textureSet2Disable == 0) {
				ret = VideoProfilerBitReaderRead(&reader, 4, &textureSet2, 8);
				if (ret < 0)
					return ret;
			}
			ret = VideoProfilerBitReaderRead(&reader, 1, &motionCompensationDisable, 8);
			if (ret < 0)
				return ret;
			if (motionCompensationDisable == 0) {
				ret = VideoProfilerBitReaderRead(&reader, 6, &motionCompensation, 8);
				if (ret < 0)
					return ret;
			}
			ret = VideoProfilerBitReaderRead(&reader, 1, &marker, 8);
			if (ret < 0)
				return ret;
			if (estimationMethod == 1) {
				ret = VideoProfilerBitReaderRead(&reader, 1, &version2Disable, 8);
				if (ret < 0)
					return ret;
				if (version2Disable == 0) {
					ret = VideoProfilerBitReaderRead(&reader, 2, &version2, 8);
					if (ret < 0)
						return ret;
				}
			}
		}
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &resyncMarkerDisable, 8);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 1, &vol->dataPartitioned, 8);
	if (ret < 0)
		return ret;
	return 0;
}

/* a 24-bit sampling frequency after the escape index, one byte at a time */
static inline int ReadSamplingFrequency(VideoProfilerBitReader *reader, SceUInt32 *frequency,
					SceUInt8 *byte)
{
	int ret;

	*frequency = 0;
	ret = VideoProfilerBitReaderRead(reader, 8, byte, 8);
	if (ret < 0)
		return ret;
	*frequency |= *byte << 16;
	ret = VideoProfilerBitReaderRead(reader, 8, byte, 8);
	if (ret < 0)
		return ret;
	*frequency |= *byte << 8;
	ret = VideoProfilerBitReaderRead(reader, 8, byte, 8);
	if (ret < 0)
		return ret;
	*frequency |= *byte;
	return ret;
}

int VideoProfilerAacParseConfig(const SceUInt8 *data, int size, VideoProfilerAacConfig *config)
{
	SceUInt8 audioObjectType;
	SceUInt8 extensionAudioObjectType;
	SceUInt8 value;
	VideoProfilerBitReader reader;
	SceUInt8 syncExtensionType;
	int bitsLeft;
	int ret;

	sce_paf_memset(config, 0, sizeof(*config));
	ret = VideoProfilerBitReaderInit(&reader, data, size);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 5, &audioObjectType, 8);
	if (ret < 0)
		return ret;
	config->audioObjectType = audioObjectType;
	ret = VideoProfilerBitReaderRead(&reader, 4, &config->samplingFrequencyIndex, 8);
	if (ret < 0)
		return ret;
	if (config->samplingFrequencyIndex == SAMPLING_FREQUENCY_ESCAPE) {
		ret = ReadSamplingFrequency(&reader, &config->samplingFrequency, &value);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 4, &config->channelConfiguration, 8);
	if (ret < 0)
		return ret;

	if (audioObjectType == AUDIO_OBJECT_TYPE_SBR) {
		extensionAudioObjectType = AUDIO_OBJECT_TYPE_SBR;
		ret = VideoProfilerBitReaderRead(&reader, 4,
						 &config->extensionSamplingFrequencyIndex, 8);
		if (ret < 0)
			return ret;
		/* tests the core's index, not the extension's */
		if (config->samplingFrequencyIndex == SAMPLING_FREQUENCY_ESCAPE) {
			ret = ReadSamplingFrequency(&reader, &config->extensionSamplingFrequency,
						    &value);
			if (ret < 0)
				return ret;
		}
		ret = VideoProfilerBitReaderRead(&reader, 5, &audioObjectType, 8);
		if (ret < 0)
			return ret;
	} else {
		extensionAudioObjectType = 0;
	}
	if (audioObjectType != AUDIO_OBJECT_TYPE_AAC_LC)
		return 0;

	/* GASpecificConfig() */
	ret = VideoProfilerBitReaderRead(&reader, 1, &config->frameLengthFlag, 8);
	if (ret < 0)
		return ret;
	ret = VideoProfilerBitReaderRead(&reader, 1, &config->dependsOnCoreCoder, 8);
	if (ret < 0)
		return ret;
	if (config->dependsOnCoreCoder != 0) {
		ret = VideoProfilerBitReaderRead(&reader, 14, &config->coreCoderDelay, 16);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &config->extensionFlag, 8);
	if (ret < 0)
		return ret;
	if (config->extensionFlag != 0) {
		ret = VideoProfilerBitReaderRead(&reader, 1, &config->version3ExtensionFlag, 8);
		if (ret < 0)
			return ret;
	}
	if (config->channelConfiguration == 0) {
		/* program_config_element(): the channel elements are counted */
		ret = VideoProfilerBitReaderRead(&reader, 4, &value, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 2, &value, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 4, &value, 8);
		if (ret < 0)
			return ret;
		ret = VideoProfilerBitReaderRead(&reader, 4, &value, 8);
		if (ret < 0)
			return ret;
		config->channelCount += value;
		ret = VideoProfilerBitReaderRead(&reader, 4, &value, 8);
		if (ret < 0)
			return ret;
		config->channelCount += value;
		ret = VideoProfilerBitReaderRead(&reader, 4, &value, 8);
		if (ret < 0)
			return ret;
		config->channelCount += value;
		ret = VideoProfilerBitReaderRead(&reader, 2, &value, 8);
		if (ret < 0)
			return ret;
		config->channelCount += value;
	}

	/* the backward compatible SBR signalling after the GASpecificConfig */
	bitsLeft = reader.bitOffset;
	if (bitsLeft == 8)
		bitsLeft = 0;
	if (8 * reader.size - 8 * reader.byteCount + bitsLeft < 16 ||
	    extensionAudioObjectType == AUDIO_OBJECT_TYPE_SBR)
		return 0;
	ret = VideoProfilerBitReaderRead(&reader, 8, &value, 8);
	if (ret < 0)
		return ret;
	syncExtensionType = value;
	ret = VideoProfilerBitReaderRead(&reader, 3, &value, 8);
	if (ret < 0)
		return ret;
	if ((syncExtensionType << 3 | value) != SYNC_EXTENSION_TYPE_SBR)
		return 0;
	ret = VideoProfilerBitReaderRead(&reader, 5, &extensionAudioObjectType, 8);
	if (ret < 0)
		return ret;
	if (extensionAudioObjectType != AUDIO_OBJECT_TYPE_SBR)
		return 0;
	ret = VideoProfilerBitReaderRead(&reader, 1, &config->sbrPresent, 8);
	if (ret < 0)
		return ret;
	if (config->sbrPresent != 1)
		return 0;
	ret = VideoProfilerBitReaderRead(&reader, 4, &config->extensionSamplingFrequencyIndex, 8);
	if (ret < 0)
		return ret;
	if (config->extensionSamplingFrequencyIndex == SAMPLING_FREQUENCY_ESCAPE) {
		ret = ReadSamplingFrequency(&reader, &config->extensionSamplingFrequency, &value);
		if (ret < 0)
			return ret;
	}
	return 0;
}
