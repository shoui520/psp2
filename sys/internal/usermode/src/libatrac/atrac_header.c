#include "atrac_internal.h"

/* KSID_ATRAC9 subformat GUID of an ATRAC9 WAVE_FORMAT_EXTENSIBLE header */
static const SceUChar8 g_at9SubFormat[16] = {
	0xd2, 0x42, 0xe1, 0x47, 0xba, 0x36, 0x8d, 0x4d,
	0x88, 0xfc, 0x61, 0x65, 0x4f, 0x8c, 0x83, 0x6c,
};

/* ---------------------------------------------------------------------- */
/* RIFF/WAVE header                                                       */

#define ATRAC_FOURCC(a, b, c, d)	((a) | (b) << 8 | (c) << 16 | (d) << 24)
#define ATRAC_CHUNK_RIFF		ATRAC_FOURCC('R', 'I', 'F', 'F')
#define ATRAC_CHUNK_WAVE		ATRAC_FOURCC('W', 'A', 'V', 'E')
#define ATRAC_CHUNK_FMT			ATRAC_FOURCC('f', 'm', 't', ' ')
#define ATRAC_CHUNK_FACT		ATRAC_FOURCC('f', 'a', 'c', 't')
#define ATRAC_CHUNK_SMPL		ATRAC_FOURCC('s', 'm', 'p', 'l')
#define ATRAC_CHUNK_DATA		ATRAC_FOURCC('d', 'a', 't', 'a')
#define ATRAC_WAVE_FORMAT_EXTENSIBLE	0xfffe

/* little endian value of the size bytes at buffer[offset] */
static inline SceUInt32 atracReadLe(const SceUChar8 *buffer, SceUInt32 offset, int size)
{
	const SceUChar8 *p = buffer + offset + size;
	SceUInt32 value = 0;
	SceUInt32 shift = size * 8;

	do {
		shift -= 8;
		--p;
		--size;
		value |= *p << shift;
	} while (size != 0);
	return value;
}

SceInt32 atracParseHeader(AtracHeader *header, const SceUChar8 *buffer, SceUInt32 size)
{
	SceInt32 ret = SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
	SceUInt32 offset = 0, need = ATRAC_RIFF_HEADER_SIZE;
	SceUInt32 riffSize, start, pos, id, length, rest, loops, channels;
	const SceUChar8 *riff;

	header->atracType = 0;
	header->channels = 0;
	header->blockAlign = 0;
	header->dataOffset = 0;
	header->dataSize = 0;
	header->totalSamples = 0;
	header->delaySamples = 0;
	header->loopStart = -1;
	header->loopEnd = -1;

	/* the RIFF chunk of form WAVE */
	for (;;) {
		start = offset;
		if (need > size)
			return SCE_ATRAC_ERROR_READ_SIZE_IS_TOO_SMALL;
		riff = buffer + offset;
		if (atracReadLe(riff, 0, 4) != ATRAC_CHUNK_RIFF)
			return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
		riffSize = atracReadLe(riff, 4, 4) - 4;
		riffSize += riffSize & 1;
		offset += ATRAC_RIFF_HEADER_SIZE;
		id = atracReadLe(buffer, offset - 4, 4);
		if (id == ATRAC_CHUNK_WAVE)
			break;
		offset += riffSize;
		if (size < offset)
			return SCE_ATRAC_ERROR_READ_SIZE_IS_TOO_SMALL;
		need = offset + ATRAC_RIFF_HEADER_SIZE;
	}

	if (start + 0x14 < size) {
		do {
			pos = offset;
			id = atracReadLe(buffer, pos, 4);
			offset = pos + 8;
			length = atracReadLe(buffer, pos + 4, 4);
			length += length & 1;
			if (size < length + offset && id != ATRAC_CHUNK_DATA)
				return SCE_ATRAC_ERROR_READ_SIZE_IS_TOO_SMALL;
			rest = length;
			switch (id) {
			case ATRAC_CHUNK_FMT:
				if (ret != SCE_ATRAC_ERROR_UNSUPPORTED_DATA || length < 0x34)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				if ((SceUInt16)atracReadLe(buffer, pos + 8, 2) != ATRAC_WAVE_FORMAT_EXTENSIBLE)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				header->channels = atracReadLe(buffer, pos + 0xa, 2);
				if (header->channels == 0 || header->channels > SCE_ATRAC_AT9_MAX_CH_IN_DECODER)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				header->samplingRate = atracReadLe(buffer, pos + 0xc, 4);
				if (header->samplingRate != 48000 && header->samplingRate != 24000 &&
				    header->samplingRate != 12000)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				header->blockAlign = atracReadLe(buffer, pos + 0x14, 2);
				if (header->blockAlign == 0)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				header->blockSamples = atracReadLe(buffer, pos + 0x1a, 2);
				if (compareBytes(&buffer[pos + 0x20], g_at9SubFormat, sizeof(g_at9SubFormat)) != 0)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				copyBytes(header->configData, &buffer[pos + 0x34], sizeof(header->configData));
				/* channel config of the ATRAC9 config word: 0 mono, 1-2 stereo */
				switch ((header->configData[1] >> 1) & 7) {
				case 0:
					channels = 1;
					break;
				case 1:
				case 2:
					channels = 2;
					break;
				default:
					channels = 0;
					break;
				}
				if (channels != header->channels)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				header->atracType = SCE_ATRAC_TYPE_AT9;
				offset = pos + 0x3c;
				ret = 0;
				rest = length - 0x34;
				break;
			case ATRAC_CHUNK_FACT:
				if (length < 12)
					return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
				header->totalSamples = atracReadLe(buffer, pos + 8, 4);
				offset = pos + 0x14;
				header->delaySamples = atracReadLe(buffer, pos + 0x10, 4);
				rest = length - 12;
				break;
			case ATRAC_CHUNK_DATA:
				header->dataOffset = offset;
				header->dataSize = length;
				return ret;
			case ATRAC_CHUNK_SMPL:
				if (header->loopStart < 0) {
					if (length < 0x20)
						return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
					rest = length - 0x20;
					offset = pos + 0x28;
					loops = atracReadLe(buffer, pos + 0x24, 4);
					if (loops != 0) {
						if (rest < 0x14)
							return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
						rest = length - 0x34;
						header->loopStart = atracReadLe(buffer, pos + 0x34, 4);
						offset = pos + 0x3c;
						header->loopEnd = atracReadLe(buffer, pos + 0x38, 4);
						if (header->loopEnd < header->loopStart)
							return SCE_ATRAC_ERROR_INVALID_DATA;
						if (header->loopEnd < header->loopStart +
						    SCE_ATRAC_AT9_MIN_LOOP_SAMPLES - 1)
							return SCE_ATRAC_ERROR_UNSUPPORTED_DATA;
					}
				}
				break;
			}
			offset += rest;
		} while (offset <= size && offset + 8 < size);
	}
	return SCE_ATRAC_ERROR_READ_SIZE_IS_TOO_SMALL;
}
