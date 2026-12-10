/*
 * The H.264 parameter sets and the frame packing SEI, read bit by bit from a NAL unit with its
 * emulation prevention bytes skipped.
 */
#include <scetypes.h>
#include <std/string.h>
#include "videoprofiler_avc_parser.h"

#define NAL_UNIT_TYPE_SPS	7
#define NAL_UNIT_TYPE_PPS	8

/* Ceil(Log2(num_slice_groups_minus1 + 1)), the size of a slice_group_id */
static SceUInt8 s_sliceGroupIdBits[8] = { 1, 1, 2, 2, 3, 3, 3, 3 };

int VideoProfilerBitReaderInit(VideoProfilerBitReader *reader, const SceUInt8 *data, int size)
{
	int ret;

	reader->bitOffset = 0;
	reader->next = data;
	reader->byteCount = 1;
	reader->size = size;
	ret = -1;
	if (size >= 1) {
		reader->next = data + 1;
		reader->current = *data;
		ret = 0;
	}
	return ret;
}

int VideoProfilerBitReaderRead(VideoProfilerBitReader *reader, int bits, void *value, int width)
{
	int byteCount = reader->byteCount;
	int size = reader->size;
	int bitOffset;
	int remaining;
	int newOffset;
	SceUInt32 result;
	SceUInt32 mask;
	int i;

	if (size < byteCount || bits <= 0 || bits > 32)
		return -1;

	bitOffset = reader->bitOffset;
	remaining = bits;
	if (bits > 8 - bitOffset) {
		const SceUInt8 *byte;
		SceUInt8 current;

		byteCount++;
		if (8 - bitOffset <= 0) {
			result = 0;
		} else {
			SceUInt8 last = reader->current;

			mask = 1;
			for (i = 7 - bitOffset; i > 0; i--)
				mask = (mask << 1) | 1;
			remaining = bits + bitOffset - 8;
			result = (mask << remaining) & (last << remaining);
		}
		for (;;) {
			reader->bitOffset = 0;
			reader->byteCount = byteCount;
			if (size < byteCount)
				return -1;
			byte = reader->next++;
			current = *byte;
			reader->current = current;
			/* 0x000003: an emulation prevention byte */
			if (current == 3 && byteCount >= 3 && byte[-2] == 0 && byte[-1] == 0) {
				byteCount++;
				reader->byteCount = byteCount;
				if (size < byteCount)
					return -1;
				reader->next = byte + 2;
				current = byte[1];
				reader->current = current;
			}
			if (remaining <= 8)
				break;
			remaining -= 8;
			result |= current << remaining;
			byteCount++;
		}
		result |= current >> (8 - remaining);
		bitOffset = 0;
		newOffset = remaining;
	} else {
		mask = 1;
		for (i = bits - 1; i > 0; i--)
			mask = (mask << 1) | 1;
		result = (reader->current >> (8 - bits - bitOffset)) & mask;
		newOffset = bits;
	}
	reader->bitOffset = bitOffset + newOffset;

	if (width > 8) {
		if (width > 16)
			*(SceUInt32 *)value = result;
		else
			*(SceUInt16 *)value = result;
	} else {
		*(SceUInt8 *)value = result;
	}
	return 0;
}

/* ue(v); overflow tells a 32-bit code of 2^32 - 1 + 0 or + 1 */
static int ReadExpGolomb(VideoProfilerBitReader *reader, SceUInt32 *value, int *overflow)
{
	SceUInt32 bits;
	int zeros;

	if (overflow != NULL)
		*overflow = 0;
	for (zeros = 0; zeros < 33; zeros++) {
		VideoProfilerBitReaderRead(reader, 1, &bits, 32);
		if (bits == 1)
			break;
	}
	if (zeros >= 33)
		return -1;
	if (zeros == 0) {
		*value = 0;
		return 0;
	}

	VideoProfilerBitReaderRead(reader, zeros, &bits, 32);
	if (zeros != 32) {
		*value = (1 << zeros) - 1 + bits;
		return 0;
	}
	if (overflow != NULL && bits <= 1) {
		*overflow = 1;
		*value = 0xFFFFFFFF + bits;
		return 0;
	}
	if (overflow == NULL && bits == 0) {
		*value = 0xFFFFFFFF;
		return 0;
	}
	return -1;
}

/* se(v), 0x80000000 for the code that overflows */
static inline void ReadSignedExpGolomb(VideoProfilerBitReader *reader, int *value)
{
	SceUInt32 code;
	int overflow;

	ReadExpGolomb(reader, &code, &overflow);
	if (overflow == 1 && code == 0) {
		*value = 0x80000000;
	} else {
		*value = code >> 1;
		if ((code & 1) == 0)
			*value = -(code >> 1);
	}
}

/* se(v) into a byte field (the range test lets every value through) */
static inline int ReadSignedExpGolombByte(VideoProfilerBitReader *reader, SceInt8 *value)
{
	int code;

	ReadSignedExpGolomb(reader, &code);
	if (code >= -128 || code <= 127) {
		*value = code;
		return 0;
	}
	return -1;
}

/* ue(v) into a byte field */
static inline int ReadExpGolombByte(VideoProfilerBitReader *reader, SceUInt8 *value)
{
	SceUInt32 code;
	int ret = ReadExpGolomb(reader, &code, NULL);

	if (ret == 0) {
		if (code > 0xFF)
			ret = -1;
		else
			*value = code;
	}
	return ret;
}

/* scaling_list(): the lists themselves are not kept */
static inline int SkipScalingLists(VideoProfilerBitReader *reader, int chromaFormatIdc)
{
	int count = 8;
	int ret = 0;
	int i;
	int j;

	if (chromaFormatIdc == 3)
		count = 12;
	for (i = 0; i < count; i++) {
		int present = 0;

		ret = VideoProfilerBitReaderRead(reader, 1, &present, 8);
		if (ret < 0)
			break;
		if (present != 0) {
			int size = 64;
			int lastScale = 8;
			int nextScale = 8;

			if (i < 6)
				size = 16;
			for (j = 0; j < size; j++) {
				if (nextScale != 0) {
					int delta;

					ReadSignedExpGolomb(reader, &delta);
					nextScale = (delta + lastScale + 256) % 256;
				}
				if (nextScale != 0)
					lastScale = nextScale;
			}
		}
	}
	return ret;
}

int VideoProfilerAvcParseSps(const SceUInt8 *data, int size, VideoProfilerAvcSps *sps)
{
	VideoProfilerBitReader reader;
	int bits;
	int ignored;
	int ret = VideoProfilerBitReaderInit(&reader, data, size);

	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &bits, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 2, &sps->nalRefIdc, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 5, &sps->nalUnitType, 8);
	if (ret < 0)
		return ret;
	if ((SceUInt8)bits != 0 || sps->nalUnitType != NAL_UNIT_TYPE_SPS)
		return -1;

	ret = VideoProfilerBitReaderRead(&reader, 8, &sps->profileIdc, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->constraintSet0, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->constraintSet1, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->constraintSet2, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 5, &bits, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 8, &sps->levelIdc, 8);
	if (ret >= 0)
		ret = ReadExpGolombByte(&reader, &sps->seqParameterSetId);
	if (ret < 0)
		return ret;

	if (sps->profileIdc == 100 || sps->profileIdc == 110 || sps->profileIdc == 122 ||
	    sps->profileIdc == 244 || sps->profileIdc == 44 || sps->profileIdc == 83 ||
	    sps->profileIdc == 86 || sps->profileIdc == 118) {
		int chromaFormatIdc = 0;
		int scalingMatrixPresent = 0;
		SceUInt32 value;

		ret = ReadExpGolomb(&reader, (SceUInt32 *)&chromaFormatIdc, NULL);
		if (ret < 0)
			return ret;
		if (chromaFormatIdc == 3) {
			ret = VideoProfilerBitReaderRead(&reader, 1, &ignored, 8);
			if (ret < 0)
				return ret;
		}
		ret = ReadExpGolomb(&reader, &value, NULL);
		if (ret >= 0)
			ret = ReadExpGolomb(&reader, &value, NULL);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &bits, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &scalingMatrixPresent, 8);
		if (ret < 0)
			return ret;
		if (scalingMatrixPresent != 0) {
			ret = SkipScalingLists(&reader, chromaFormatIdc);
			if (ret < 0)
				return ret;
		}
	}

	ret = ReadExpGolombByte(&reader, &sps->log2MaxFrameNumMinus4);
	if (ret >= 0)
		ret = ReadExpGolombByte(&reader, &sps->picOrderCntType);
	if (ret < 0)
		return ret;
	if (sps->picOrderCntType == 0) {
		ret = ReadExpGolombByte(&reader, &sps->log2MaxPicOrderCntLsbMinus4);
		if (ret < 0)
			return ret;
		sps->deltaPicOrderAlwaysZero = 0;
		sps->offsetForNonRefPic = 0;
		sps->offsetForTopToBottomField = 0;
		sps->numRefFramesInPicOrderCntCycle = 0;
	} else if (sps->picOrderCntType == 1) {
		sps->log2MaxPicOrderCntLsbMinus4 = 0;
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->deltaPicOrderAlwaysZero, 8);
		if (ret < 0)
			return ret;
		ReadSignedExpGolomb(&reader, &sps->offsetForNonRefPic);
		ReadSignedExpGolomb(&reader, &sps->offsetForTopToBottomField);
		ret = ReadExpGolombByte(&reader, &sps->numRefFramesInPicOrderCntCycle);
		if (ret < 0)
			return ret;
		sce_paf_memcpy(&sps->offsetForRefFrame, &reader, sizeof(reader));
		for (int i = 0; i < sps->numRefFramesInPicOrderCntCycle; i++)
			ReadSignedExpGolomb(&reader, &ignored);
	} else {
		sps->log2MaxPicOrderCntLsbMinus4 = 0;
		sps->deltaPicOrderAlwaysZero = 0;
		sps->offsetForNonRefPic = 0;
		sps->offsetForTopToBottomField = 0;
		sps->numRefFramesInPicOrderCntCycle = 0;
	}

	ret = ReadExpGolombByte(&reader, &sps->maxNumRefFrames);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->gapsInFrameNumValueAllowed, 8);
	if (ret >= 0)
		ret = ReadExpGolomb(&reader, &sps->picWidthInMbsMinus1, NULL);
	if (ret >= 0)
		ret = ReadExpGolomb(&reader, &sps->picHeightInMapUnitsMinus1, NULL);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->frameMbsOnly, 8);
	if (ret < 0)
		return ret;
	if (sps->frameMbsOnly != 0) {
		sps->mbAdaptiveFrameField = 0;
	} else {
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->mbAdaptiveFrameField, 8);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &sps->direct8x8Inference, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &sps->frameCropping, 8);
	if (ret < 0)
		return ret;
	if (sps->frameCropping == 1) {
		ret = ReadExpGolomb(&reader, &sps->frameCropLeftOffset, NULL);
		if (ret >= 0)
			ret = ReadExpGolomb(&reader, &sps->frameCropRightOffset, NULL);
		if (ret >= 0)
			ret = ReadExpGolomb(&reader, &sps->frameCropTopOffset, NULL);
		if (ret >= 0)
			ret = ReadExpGolomb(&reader, &sps->frameCropBottomOffset, NULL);
		if (ret < 0)
			return ret;
	} else {
		sps->frameCropLeftOffset = 0;
		sps->frameCropRightOffset = 0;
		sps->frameCropTopOffset = 0;
		sps->frameCropBottomOffset = 0;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &sps->vuiParametersPresent, 8);
	if (ret >= 0)
		ret = 0;
	return ret;
}

int VideoProfilerAvcGetOffsetForRefFrame(const VideoProfilerAvcSps *sps, int index, int *offset)
{
	VideoProfilerBitReader reader;

	if (index < 0 || index >= sps->numRefFramesInPicOrderCntCycle || sps->picOrderCntType != 1)
		return -1;
	sce_paf_memcpy(&reader, &sps->offsetForRefFrame, sizeof(reader));
	for (int i = 0; i <= index; i++)
		ReadSignedExpGolomb(&reader, offset);
	return 0;
}

int VideoProfilerAvcParsePps(const SceUInt8 *data, int size, VideoProfilerAvcPps *pps)
{
	VideoProfilerBitReader reader;
	SceUInt8 bits;
	SceUInt32 value;
	int ret = VideoProfilerBitReaderInit(&reader, data, size);

	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &bits, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 2, &pps->nalRefIdc, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 5, &pps->nalUnitType, 8);
	if (ret < 0)
		return ret;
	if (bits != 0 || pps->nalUnitType != NAL_UNIT_TYPE_PPS)
		return -1;

	ret = ReadExpGolombByte(&reader, &pps->picParameterSetId);
	if (ret >= 0)
		ret = ReadExpGolombByte(&reader, &pps->seqParameterSetId);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &pps->entropyCodingMode, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1,
						 &pps->bottomFieldPicOrderInFramePresent, 8);
	if (ret >= 0)
		ret = ReadExpGolombByte(&reader, &pps->numSliceGroupsMinus1);
	if (ret < 0)
		return ret;

	if (pps->numSliceGroupsMinus1 == 0) {
		pps->sliceGroupMapType = 0xFF;
		pps->sliceGroupChangeDirection = 0;
		pps->sliceGroupChangeRateMinus1 = 0;
		pps->picSizeInMapUnitsMinus1 = 0;
	} else {
		ret = ReadExpGolombByte(&reader, &pps->sliceGroupMapType);
		if (ret < 0)
			return ret;
		switch (pps->sliceGroupMapType) {
		case 0:
			sce_paf_memcpy(&pps->sliceGroups, &reader, sizeof(reader));
			for (int i = 0; i < pps->numSliceGroupsMinus1; i++) {
				ret = ReadExpGolomb(&reader, &value, NULL);
				if (ret < 0)
					return ret;
			}
			pps->sliceGroupChangeDirection = 0;
			pps->sliceGroupChangeRateMinus1 = 0;
			pps->picSizeInMapUnitsMinus1 = 0;
			break;
		case 2:
			sce_paf_memcpy(&pps->sliceGroups, &reader, sizeof(reader));
			for (int i = 0; i < pps->numSliceGroupsMinus1; i++) {
				ret = ReadExpGolomb(&reader, &value, NULL);
				if (ret < 0)
					return ret;
				ret = ReadExpGolomb(&reader, &value, NULL);
				if (ret < 0)
					return ret;
			}
			pps->sliceGroupChangeDirection = 0;
			pps->sliceGroupChangeRateMinus1 = 0;
			pps->picSizeInMapUnitsMinus1 = 0;
			break;
		case 3:
		case 4:
		case 5:
			ret = VideoProfilerBitReaderRead(&reader, 1, &pps->sliceGroupChangeDirection, 8);
			if (ret < 0)
				return ret;
			ret = ReadExpGolombByte(&reader, &pps->sliceGroupChangeRateMinus1);
			if (ret < 0)
				return ret;
			pps->picSizeInMapUnitsMinus1 = 0;
			break;
		case 6:
			ret = ReadExpGolombByte(&reader, &pps->picSizeInMapUnitsMinus1);
			if (ret < 0)
				return ret;
			sce_paf_memcpy(&pps->sliceGroups, &reader, sizeof(reader));
			if (pps->numSliceGroupsMinus1 > 7)
				return -1;
			for (int i = 0; i <= pps->picSizeInMapUnitsMinus1; i++) {
				ret = VideoProfilerBitReaderRead(&reader,
						s_sliceGroupIdBits[pps->numSliceGroupsMinus1], &bits, 8);
				if (ret < 0)
					return ret;
			}
			pps->sliceGroupChangeDirection = 0;
			pps->sliceGroupChangeRateMinus1 = 0;
			break;
		default:
			pps->sliceGroupChangeDirection = 0;
			pps->sliceGroupChangeRateMinus1 = 0;
			pps->picSizeInMapUnitsMinus1 = 0;
			break;
		}
	}

	ret = ReadExpGolombByte(&reader, &pps->numRefIdxL0DefaultActiveMinus1);
	if (ret >= 0)
		ret = ReadExpGolombByte(&reader, &pps->numRefIdxL1DefaultActiveMinus1);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &pps->weightedPred, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 2, &pps->weightedBipredIdc, 8);
	if (ret < 0)
		return ret;
	ret = ReadSignedExpGolombByte(&reader, &pps->picInitQpMinus26);
	if (ret >= 0)
		ret = ReadSignedExpGolombByte(&reader, &pps->picInitQsMinus26);
	if (ret >= 0)
		ret = ReadSignedExpGolombByte(&reader, &pps->chromaQpIndexOffset);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &pps->deblockingFilterControlPresent, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &pps->constrainedIntraPred, 8);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &pps->redundantPicCntPresent, 8);
	if (ret >= 0)
		ret = 0;
	return ret;
}

int VideoProfilerAvcGetRunLength(const VideoProfilerAvcPps *pps, int index, SceUInt32 *runLength)
{
	VideoProfilerBitReader reader;

	if (index < 0 || index >= pps->numSliceGroupsMinus1 || pps->sliceGroupMapType != 0)
		return -1;
	sce_paf_memcpy(&reader, &pps->sliceGroups, sizeof(reader));
	for (int i = 0; i <= index; i++) {
		int ret = ReadExpGolomb(&reader, runLength, NULL);

		if (ret < 0)
			return ret;
	}
	return 0;
}

int VideoProfilerAvcGetSliceGroupRect(const VideoProfilerAvcPps *pps, int index,
				      SceUInt32 *topLeft, SceUInt32 *bottomRight)
{
	VideoProfilerBitReader reader;

	if (index < 0 || index >= pps->numSliceGroupsMinus1 || pps->sliceGroupMapType != 2)
		return -1;
	sce_paf_memcpy(&reader, &pps->sliceGroups, sizeof(reader));
	for (int i = 0; i <= index; i++) {
		int ret = ReadExpGolomb(&reader, topLeft, NULL);

		if (ret < 0)
			return ret;
		ret = ReadExpGolomb(&reader, bottomRight, NULL);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int VideoProfilerAvcGetSliceGroupId(const VideoProfilerAvcPps *pps, int index, SceUInt8 *id)
{
	VideoProfilerBitReader reader;

	if (index < 0 || index > pps->picSizeInMapUnitsMinus1 || pps->sliceGroupMapType != 6)
		return -1;
	sce_paf_memcpy(&reader, &pps->sliceGroups, sizeof(reader));
	for (int i = 0; i <= index; i++) {
		int ret = VideoProfilerBitReaderRead(&reader,
				s_sliceGroupIdBits[pps->numSliceGroupsMinus1], id, 8);

		if (ret < 0)
			return ret;
	}
	return 0;
}

int VideoProfilerAvcParseFramePacking(const SceUInt8 *data, int size,
				      VideoProfilerAvcFramePacking *packing)
{
	VideoProfilerBitReader reader;
	int ret;

	if (data == NULL || packing == NULL)
		return -1;
	sce_paf_memset(packing, 0, sizeof(*packing));
	ret = VideoProfilerBitReaderInit(&reader, data, size);
	if (ret >= 0)
		ret = ReadExpGolomb(&reader, &packing->id, NULL);
	if (ret >= 0)
		ret = VideoProfilerBitReaderRead(&reader, 1, &packing->cancel, 8);
	if (ret < 0)
		return ret;
	if (packing->cancel == 0) {
		ret = VideoProfilerBitReaderRead(&reader, 7, &packing->type, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->quincunxSampling, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 6,
							 &packing->contentInterpretationType, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->spatialFlipping, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->frame0Flipped, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->fieldViews, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->currentFrameIsFrame0, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->frame0SelfContained, 8);
		if (ret >= 0)
			ret = VideoProfilerBitReaderRead(&reader, 1, &packing->frame1SelfContained, 8);
		if (ret < 0)
			return ret;
		if (packing->quincunxSampling == 0 && packing->type != 5) {
			ret = VideoProfilerBitReaderRead(&reader, 4, &packing->frame0GridPositionX, 8);
			if (ret >= 0)
				ret = VideoProfilerBitReaderRead(&reader, 4,
								 &packing->frame0GridPositionY, 8);
			if (ret >= 0)
				ret = VideoProfilerBitReaderRead(&reader, 4,
								 &packing->frame1GridPositionX, 8);
			if (ret >= 0)
				ret = VideoProfilerBitReaderRead(&reader, 4,
								 &packing->frame1GridPositionY, 8);
			if (ret < 0)
				return ret;
		}
		ret = VideoProfilerBitReaderRead(&reader, 8, &packing->arrangementReservedByte, 8);
		if (ret >= 0)
			ret = ReadExpGolomb(&reader, &packing->repetitionPeriod, NULL);
		if (ret < 0)
			return ret;
	}
	ret = VideoProfilerBitReaderRead(&reader, 1, &packing->extension, 8);
	if (ret >= 0)
		ret = 0;
	return ret;
}

int VideoProfilerAvcCeilLog2(SceUInt32 value)
{
	SceUInt32 rest;
	SceUInt32 bits;
	SceUInt32 mask;
	int log2;

	if (value == 0)
		return -1;
	if (value == 1)
		return 0;
	for (bits = 2, rest = value >> 2; rest != 0; bits++)
		rest >>= 1;
	mask = (1 << bits) - 2;
	log2 = 1;
	for (SceUInt32 i = 2; i < bits; i++)
		log2++;
	return log2 + ((value & mask) != 0);
}

void VideoProfilerAvcFinalize(void)
{
}
