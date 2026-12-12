/*
 * How the MP4 demultiplexer passes a sample on: AVC samples have their NAL unit lengths turned
 * into start codes, and a sync sample gets the parameter sets before it; AC-3, AAC, E-AC-3 and
 * text samples go out as they are.
 */
#include "be_isobmfdec.h"
#include "be_avc_config.h"

/* The size of an AVC start code, which takes the place of each NAL unit's length. */
#define BE_ISOBMFDEC_START_CODE_SIZE	4

/* The NAL unit type of an access unit delimiter. */
#define BE_AVC_NAL_TYPE_MASK		0x1F
#define BE_AVC_NAL_ACCESS_UNIT_DELIMITER	9

/* The output may grow to this many times the sample before the sample counts as broken. */
#define BE_ISOBMFDEC_MAX_GROWTH		10

/* Reads a big-endian NAL unit length of lengthSize bytes. */
static inline SceUInt32 beIsobmfdecReadNalLength(const uint8_t *data, int lengthSize)
{
	union {
		SceUInt32 value;
		uint8_t bytes[4];
	} length;

	length.value = 0;
	g_beClibMemcpy(&length.bytes[sizeof(length.bytes) - lengthSize], data, lengthSize);
	length.bytes[0] ^= length.bytes[3];
	length.bytes[3] ^= length.bytes[0];
	length.bytes[0] ^= length.bytes[3];
	length.bytes[1] ^= length.bytes[2];
	length.bytes[2] ^= length.bytes[1];
	length.bytes[1] ^= length.bytes[2];
	return length.value;
}

bool beIsobmfdecWriteSample(const void *data, SceUInt32 size, BeIsobmfdecTrack *track,
	BeIsobmfSampleInfo *info, BeIsobmfdecSampleSink *sink)
{
	uint8_t startCode[BE_ISOBMFDEC_START_CODE_SIZE] = { 0, 0, 0, 1 };
	const uint8_t *bytes = (const uint8_t *)data;
	const uint8_t *parameterSet;
	SceUInt32 nalLength;
	SceUInt32 total;
	SceUInt32 offset;
	SceUInt32 written;
	SceUInt32 next;
	int lengthSize;
	int setLength;
	int setSize;
	bool updated;
	bool first;
	int i;

	if (track == 0 || data == 0 || size == 0 || info == 0 || sink == 0)
		return false;
	if (info->size > size)
		return false;
	switch (track->track.GetType()) {
	case BE_ISOBMF_TRACK_AC3:
	case BE_ISOBMF_TRACK_AAC:
	case BE_ISOBMF_TRACK_EAC3:
	case BE_ISOBMF_TRACK_TEXT:
		info->reserved = 0;
		return sink->WriteSample(track->index, info, true, data, info->size);
	case BE_ISOBMF_TRACK_AVC:
		break;
	default:
		return false;
	}

	updated = track->track.UpdateSampleEntry();
	if (track->track.GetDecoderConfig() == 0)
		return false;
	BeAvcConfig config(track->track.GetDecoderConfig());

	lengthSize = config.GetNalLengthSize();
	info->reserved = 0;
	if (lengthSize <= 0)
		return false;

	/* the size of the output: an access unit delimiter and the parameter sets first */
	total = 0;
	offset = 0;
	if (info->sync) {
		nalLength = beIsobmfdecReadNalLength(bytes, lengthSize);
		written = 0;
		if ((bytes[lengthSize] & BE_AVC_NAL_TYPE_MASK) == BE_AVC_NAL_ACCESS_UNIT_DELIMITER) {
			offset = lengthSize + nalLength;
			written = nalLength + BE_ISOBMFDEC_START_CODE_SIZE;
		}
		total = written + config.GetSpsTotalLength() + BE_ISOBMFDEC_START_CODE_SIZE * config.GetSpsCount();
		total += config.GetPpsTotalLength() + BE_ISOBMFDEC_START_CODE_SIZE * config.GetPpsCount();
	}
	while (offset < info->size) {
		nalLength = beIsobmfdecReadNalLength(bytes + offset, lengthSize);
		offset += nalLength + lengthSize;
		total += nalLength + BE_ISOBMFDEC_START_CODE_SIZE;
		if (offset > info->size)
			total -= offset - info->size;
	}
	if (total > BE_ISOBMFDEC_MAX_GROWTH * size || info->size == 0)
		return false;

	offset = 0;
	written = 0;
	first = true;
	if (info->sync || updated) {
		nalLength = beIsobmfdecReadNalLength(bytes, lengthSize);
		if (nalLength > info->size)
			nalLength = info->size;
		if ((bytes[lengthSize] & BE_AVC_NAL_TYPE_MASK) == BE_AVC_NAL_ACCESS_UNIT_DELIMITER) {
			if (nalLength + BE_ISOBMFDEC_START_CODE_SIZE <= total) {
				sink->WriteSample(track->index, info, true, startCode, BE_ISOBMFDEC_START_CODE_SIZE);
				sink->WriteSample(track->index, info, false, bytes + lengthSize, nalLength);
				first = false;
				written = nalLength + BE_ISOBMFDEC_START_CODE_SIZE;
			}
			offset = nalLength + lengthSize;
		}
		for (i = 0; i < config.GetSpsCount(); i++) {
			parameterSet = config.GetSps(i, &setSize);
			setLength = config.GetSpsLength(i);
			if (parameterSet != 0 && setLength + BE_ISOBMFDEC_START_CODE_SIZE <= total - written) {
				sink->WriteSample(track->index, info, first, startCode, BE_ISOBMFDEC_START_CODE_SIZE);
				sink->WriteSample(track->index, info, false, parameterSet, setLength);
				written += setLength + BE_ISOBMFDEC_START_CODE_SIZE;
				first = false;
			}
		}
		for (i = 0; i < config.GetPpsCount(); i++) {
			parameterSet = config.GetPps(i, &setSize);
			setLength = config.GetPpsLength(i);
			if (parameterSet != 0 && setLength + BE_ISOBMFDEC_START_CODE_SIZE <= total - written) {
				sink->WriteSample(track->index, info, first, startCode, BE_ISOBMFDEC_START_CODE_SIZE);
				sink->WriteSample(track->index, info, false, parameterSet, setLength);
				written += setLength + BE_ISOBMFDEC_START_CODE_SIZE;
				first = false;
			}
		}
	}
	while (offset < info->size) {
		nalLength = beIsobmfdecReadNalLength(bytes + offset, lengthSize);
		next = offset + lengthSize;
		sink->WriteSample(track->index, info, first, startCode, BE_ISOBMFDEC_START_CODE_SIZE);
		written += BE_ISOBMFDEC_START_CODE_SIZE;
		if (next + nalLength > info->size)
			nalLength = info->size - next;
		if (nalLength <= total - written) {
			sink->WriteSample(track->index, info, false, bytes + next, nalLength);
			written += nalLength;
		}
		offset = next + nalLength;
		first = false;
	}
	return true;
}
