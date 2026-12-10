/*
 * A bit reader over the payload of an H.264 NAL unit (emulation prevention bytes skipped), and
 * the parameter sets and the frame packing SEI the profiler reads from an AVC track's
 * decoder configuration.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_AVC_PARSER_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_AVC_PARSER_H

#include <scetypes.h>

struct VideoProfilerBitReader {
	const SceUInt8 *next;		/* the byte after the current one */
	SceUInt8 current;
	int bitOffset;			/* bits of the current byte already read */
	int byteCount;			/* bytes read, the current one included */
	int size;
};

/* seq_parameter_set_rbsp() */
struct VideoProfilerAvcSps {
	SceUInt8 nalRefIdc;
	SceUInt8 nalUnitType;
	SceUInt8 profileIdc;
	SceUInt8 constraintSet0;
	SceUInt8 constraintSet1;
	SceUInt8 constraintSet2;
	SceUInt8 levelIdc;
	SceUInt8 seqParameterSetId;
	SceUInt8 log2MaxFrameNumMinus4;
	SceUInt8 picOrderCntType;
	SceUInt8 log2MaxPicOrderCntLsbMinus4;
	SceUInt8 deltaPicOrderAlwaysZero;
	int offsetForNonRefPic;
	int offsetForTopToBottomField;
	SceUInt8 numRefFramesInPicOrderCntCycle;
	SceUInt8 maxNumRefFrames;
	SceUInt8 gapsInFrameNumValueAllowed;
	SceUInt32 picWidthInMbsMinus1;
	SceUInt32 picHeightInMapUnitsMinus1;
	SceUInt8 frameMbsOnly;
	SceUInt8 mbAdaptiveFrameField;
	SceUInt8 direct8x8Inference;
	SceUInt8 frameCropping;
	SceUInt32 frameCropLeftOffset;
	SceUInt32 frameCropRightOffset;
	SceUInt32 frameCropTopOffset;
	SceUInt32 frameCropBottomOffset;
	SceUInt8 vuiParametersPresent;
	VideoProfilerBitReader offsetForRefFrame;	/* where offset_for_ref_frame[] starts */
};

/* pic_parameter_set_rbsp() up to redundant_pic_cnt_present_flag */
struct VideoProfilerAvcPps {
	SceUInt8 nalRefIdc;
	SceUInt8 nalUnitType;
	SceUInt8 picParameterSetId;
	SceUInt8 seqParameterSetId;
	SceUInt8 entropyCodingMode;
	SceUInt8 bottomFieldPicOrderInFramePresent;
	SceUInt8 numSliceGroupsMinus1;
	SceUInt8 sliceGroupMapType;			/* 0xFF without slice groups */
	SceUInt8 sliceGroupChangeDirection;
	SceUInt8 sliceGroupChangeRateMinus1;
	SceUInt8 picSizeInMapUnitsMinus1;
	SceUInt8 numRefIdxL0DefaultActiveMinus1;
	SceUInt8 numRefIdxL1DefaultActiveMinus1;
	SceUInt8 weightedPred;
	SceUInt8 weightedBipredIdc;
	SceInt8 picInitQpMinus26;
	SceInt8 picInitQsMinus26;
	SceInt8 chromaQpIndexOffset;
	SceUInt8 deblockingFilterControlPresent;
	SceUInt8 constrainedIntraPred;
	SceUInt8 redundantPicCntPresent;
	VideoProfilerBitReader sliceGroups;		/* where the slice group map starts */
};

/* frame_packing_arrangement() */
struct VideoProfilerAvcFramePacking {
	SceUInt32 id;
	SceUInt8 cancel;
	SceUInt8 type;
	SceUInt8 quincunxSampling;
	SceUInt8 contentInterpretationType;
	SceUInt8 spatialFlipping;
	SceUInt8 frame0Flipped;
	SceUInt8 fieldViews;
	SceUInt8 currentFrameIsFrame0;
	SceUInt8 frame0SelfContained;
	SceUInt8 frame1SelfContained;
	SceUInt8 frame0GridPositionX;
	SceUInt8 frame0GridPositionY;
	SceUInt8 frame1GridPositionX;
	SceUInt8 frame1GridPositionY;
	SceUInt8 arrangementReservedByte;
	SceUInt32 repetitionPeriod;
	SceUInt8 extension;
};

int VideoProfilerBitReaderInit(VideoProfilerBitReader *reader, const SceUInt8 *data, int size);
/* reads bits (1..32) into value, stored as a byte, a halfword or a word by width */
int VideoProfilerBitReaderRead(VideoProfilerBitReader *reader, int bits, void *value, int width);

int VideoProfilerAvcParseSps(const SceUInt8 *data, int size, VideoProfilerAvcSps *sps);
int VideoProfilerAvcGetOffsetForRefFrame(const VideoProfilerAvcSps *sps, int index, int *offset);
int VideoProfilerAvcParsePps(const SceUInt8 *data, int size, VideoProfilerAvcPps *pps);
int VideoProfilerAvcGetRunLength(const VideoProfilerAvcPps *pps, int index, SceUInt32 *runLength);
int VideoProfilerAvcGetSliceGroupRect(const VideoProfilerAvcPps *pps, int index,
				      SceUInt32 *topLeft, SceUInt32 *bottomRight);
int VideoProfilerAvcGetSliceGroupId(const VideoProfilerAvcPps *pps, int index, SceUInt8 *id);
int VideoProfilerAvcParseFramePacking(const SceUInt8 *data, int size,
				      VideoProfilerAvcFramePacking *packing);
int VideoProfilerAvcCeilLog2(SceUInt32 value);
void VideoProfilerAvcFinalize(void);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_AVC_PARSER_H */
