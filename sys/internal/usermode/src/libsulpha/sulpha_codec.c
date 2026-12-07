/*
 * SceSulpha BER/TLV stream encoder and decoder.
 */

#include "sulpha_internal.h"

static inline SceUInt16 sulphaBerSwap16(SceUInt16 val)
{
	return (SceUInt16)((val >> 8) | (val << 8));
}

static inline SceUInt32 sulphaBerHeaderSize(const SceUInt8 *data, SceUInt32 pos)
{
	SceUInt8 lenByte = data[pos + 1];
	return ((lenByte & 0x80U) != 0) ? (SceUInt32)(lenByte & 0x7FU) + 2U : 2U;
}

static inline __attribute__((always_inline)) SceBool sulphaBerValidateCurrent(const SulphaBerReader *reader)
{
	if (reader->data == NULL)
		return false;

	SceUInt32 hdrEnd = reader->pos + sulphaBerHeaderSize(reader->data, reader->pos);
	if (hdrEnd > reader->end)
		return false;

	return (hdrEnd + sulphaBerReadLength(reader)) <= reader->end;
}

static inline __attribute__((always_inline)) SceUInt32 sulphaBerDecodeLength(const SulphaBerReader *reader)
{
	SceUInt32 raw = 0;
	SceUInt32 len = reader->data[reader->pos + 1];

	/*
	 * The long forms copy the length bytes to the start of a zeroed word and then convert it
	 * as if they had landed at its end: a two-byte length reads as 0, a three-byte length
	 * comes out shifted.  Only the four-byte form is decoded correctly.
	 */
	if ((SceInt8)len < 0) {
		switch (len & 0x7FU) {
		case 0:
			len = 0;
			break;
		case 1:
			len = reader->data[reader->pos + 2];
			break;
		case 2:
			sulphaMemcpy(&raw, &reader->data[reader->pos + 2], 2);
			len = sulphaBerSwap16((SceUInt16)(raw >> 16));
			break;
		case 3:
			sulphaMemcpy(&raw, &reader->data[reader->pos + 2], 3);
			raw >>= 8;
			len = ((raw & 0xFFU) << 24) | ((raw & 0xFF00U) << 8) | ((raw & 0xFF0000U) >> 8);
			break;
		case 4:
			sulphaMemcpy(&raw, &reader->data[reader->pos + 2], 4);
			len = __builtin_bswap32(raw);
			break;
		default:
			len = 0xFFFFU;
			break;
		}
	}

	return len;
}

SceUInt32 sulphaBerReadLength(const SulphaBerReader *reader)
{
	return sulphaBerDecodeLength(reader);
}

/* A BER length field: the prefix byte, then size - 1 big-endian length bytes. */
typedef struct SulphaBerLength {
	union {
		SceUInt8 bytes[8];
		SceUInt16 be16;
		SceUInt32 be32;
		SceUInt64 be64;
	};
	SceUInt8 prefix;
	SceUInt8 size;
} SulphaBerLength;

static inline __attribute__((always_inline)) void sulphaBerEncodeLength(SulphaBerLength *field, SceUInt64 len)
{
	if (len == 0)
		return;

	if (len >= 0x80U) {
		if (len >= 0x100U) {
			if (len >= 0x10000U) {
				field->prefix = 0x84U;
				field->be32 = __builtin_bswap32((SceUInt32)len);
				field->size = 5;
			} else {
				SceUInt16 len16 = (SceUInt16)len;
				field->prefix = 0x82U;
				field->be16 = (SceUInt16)((len16 >> 8) | (len16 << 8));
				field->size = 3;
			}
		} else {
			field->prefix = 0x81U;
			field->bytes[0] = (SceUInt8)len;
			field->size = 2;
		}
	} else {
		field->prefix = (SceUInt8)len;
		field->size = 1;
	}
}

static inline __attribute__((always_inline)) void sulphaBerPutBytes(SulphaBerStream *stream, const void *src, SceUInt32 size)
{
	if (size > 0x40U) {
		sulphaMemcpy(&stream->buffer[stream->writePos], src, size);
		stream->writePos += size;
		stream->containerLen += size;
	} else {
		const SceUInt8 *bytes = (const SceUInt8 *)src;
		for (SceUInt32 i = 0; i < size; i++) {
			stream->buffer[stream->writePos] = bytes[i];
			stream->writePos++;
			stream->containerLen++;
		}
	}
}

static inline __attribute__((always_inline)) bool sulphaBerPutTagValue(SulphaBerStream *stream, SceUInt8 tag,
	const void *data, SceUInt32 len)
{
	SulphaBerLength field;

	field.be64 = 0;
	field.prefix = 0;
	field.size = 0;

	sulphaBerEncodeLength(&field, len);

	SceUInt32 lenSize = field.size;
	SceUInt32 lenBytes = lenSize - 1U;

	if (stream->state > SULPHA_BER_OK)
		return false;

	if (stream->capacity < stream->writePos + 1U + len + lenSize) {
		stream->state = SULPHA_BER_ERROR;
		return false;
	}

	stream->state = SULPHA_BER_OK;
	stream->buffer[stream->writePos] = tag;
	stream->writePos++;
	stream->containerLen++;
	stream->buffer[stream->writePos] = field.prefix;
	stream->writePos++;
	stream->containerLen++;

	if (lenSize > 1)
		sulphaBerPutBytes(stream, field.bytes, lenBytes);

	if (len != 0 && data != NULL)
		sulphaBerPutBytes(stream, data, len);

	return true;
}

bool sulphaBerWriteTagValue(SulphaBerStream *stream, SceUInt8 tag, const void *data, SceUInt32 len)
{
	return sulphaBerPutTagValue(stream, tag, data, len);
}

SulphaBerReader *sulphaBerReaderCopy(SulphaBerReader *dst, const SulphaBerReader *src)
{
	*dst = *src;
	return dst;
}

/* sulphaBerReaderNext as the readers inline it: the payload length is a sulphaBerReadLength call */
static inline __attribute__((always_inline)) bool sulphaBerNext(SulphaBerReader *reader)
{
	switch (reader->state) {
	case SULPHA_BER_INIT:
		if (reader->pos >= reader->end) {
			reader->state = SULPHA_BER_EOF;
			return false;
		}
		if (sulphaBerValidateCurrent(reader)) {
			reader->state = SULPHA_BER_OK;
			return true;
		}
		reader->state = SULPHA_BER_ERROR;
		return false;

	case SULPHA_BER_OK: {
		SceUInt32 hdrSize = sulphaBerHeaderSize(reader->data, reader->pos);
		SceUInt32 payloadLen = sulphaBerReadLength(reader);
		reader->pos += hdrSize + payloadLen;

		if (reader->state == SULPHA_BER_EOF || reader->pos >= reader->end) {
			reader->state = SULPHA_BER_EOF;
			return false;
		}

		if (!sulphaBerValidateCurrent(reader)) {
			reader->state = SULPHA_BER_ERROR;
			return false;
		}

		return reader->state == SULPHA_BER_OK;
	}

	default:
		return false;
	}
}

bool sulphaBerReaderNext(SulphaBerReader *reader)
{
	switch (reader->state) {
	case SULPHA_BER_INIT:
		if (reader->pos >= reader->end) {
			reader->state = SULPHA_BER_EOF;
			return false;
		}
		if (sulphaBerValidateCurrent(reader)) {
			reader->state = SULPHA_BER_OK;
			return true;
		}
		reader->state = SULPHA_BER_ERROR;
		return false;

	case SULPHA_BER_OK: {
		SceUInt32 hdrSize = sulphaBerHeaderSize(reader->data, reader->pos);
		SceUInt32 payloadLen = sulphaBerDecodeLength(reader);
		reader->pos += hdrSize + payloadLen;

		if (reader->state == SULPHA_BER_EOF || reader->pos >= reader->end) {
			reader->state = SULPHA_BER_EOF;
			return false;
		}

		if (!sulphaBerValidateCurrent(reader)) {
			reader->state = SULPHA_BER_ERROR;
			return false;
		}

		return reader->state == SULPHA_BER_OK;
	}

	default:
		return false;
	}
}

SceUInt32 sulphaBerReaderEnter(SulphaBerReader *reader)
{
	SceUInt32 origPos = reader->pos;
	SceUInt8 tag = reader->data[origPos];

	if ((tag & 0xC0U) != 0x40U && (SceUInt32)((tag & 0x1FU) - 16U) > 1U)
		return 0xFFFFU;

	SceUInt32 payloadLen = sulphaBerDecodeLength(reader);
	SceUInt32 hdrSize = sulphaBerHeaderSize(reader->data, origPos);
	reader->pos = origPos + hdrSize;

	if (payloadLen != 0 &&
	    (reader->data == NULL ||
	     reader->state == SULPHA_BER_EOF ||
	     reader->pos >= reader->end ||
	     !sulphaBerValidateCurrent(reader))) {
		reader->state = SULPHA_BER_ERROR;
		return 0xFFFFU;
	}

	reader->state = SULPHA_BER_INIT;
	return origPos;
}

/* sulphaBerReaderEnter as sulphaBerBeginRead inlines it: the container length is the call, the check is open-coded */
static inline __attribute__((always_inline)) SceUInt32 sulphaBerEnter(SulphaBerReader *reader)
{
	SceUInt32 origPos = reader->pos;
	SceUInt8 tag = reader->data[origPos];

	if ((tag & 0xC0U) != 0x40U && (SceUInt32)((tag & 0x1FU) - 16U) > 1U)
		return 0xFFFFU;

	SceUInt32 payloadLen = sulphaBerReadLength(reader);
	SceUInt32 hdrSize = sulphaBerHeaderSize(reader->data, reader->pos);
	reader->pos += hdrSize;

	if (payloadLen != 0) {
		SceUInt32 hdrEnd;

		if (reader->data == NULL ||
		    reader->state == SULPHA_BER_EOF ||
		    reader->pos >= reader->end ||
		    (hdrEnd = reader->pos + sulphaBerHeaderSize(reader->data, reader->pos)) > reader->end ||
		    (hdrEnd + sulphaBerDecodeLength(reader)) > reader->end) {
			reader->state = SULPHA_BER_ERROR;
			return 0xFFFFU;
		}
	}

	reader->state = SULPHA_BER_INIT;
	return origPos;
}

bool sulphaBerReadUInt8(SulphaBerReader *reader, SceUInt8 expectedTag, SceUInt8 *outVal)
{
	SceUInt8 tag = reader->data[reader->pos];
	if ((tag & 0xC0U) != 0x80U || (tag & 0x1FU) != expectedTag)
		return false;

	SceUInt32 len = sulphaBerDecodeLength(reader);
	if (__builtin_expect(len == 1, 1)) {
		SceUInt8 value = 0;

		sulphaMemcpy(&value, &reader->data[reader->pos + sulphaBerHeaderSize(reader->data, reader->pos)], 1);
		*outVal = value;
	}

	sulphaBerNext(reader);
	return true;
}

bool sulphaBerReadBytes(SulphaBerReader *reader, SceUInt8 expectedTag,
			   const SceUInt8 **outPtr, SceUInt32 *outLen)
{
	SceUInt8 tag = reader->data[reader->pos];
	if ((tag & 0xC0U) != 0x80U || (tag & 0x1FU) != expectedTag || reader->state != SULPHA_BER_OK)
		return false;

	/* The length is decoded once for the payload pointer and again for the caller. */
	if (sulphaBerDecodeLength(reader) != 0) {
		SceUInt32 hdrSize = sulphaBerHeaderSize(reader->data, reader->pos);
		*outPtr = &reader->data[reader->pos + hdrSize];
	}

	if (reader->state != SULPHA_BER_OK)
		return false;

	SceUInt32 len = sulphaBerDecodeLength(reader);
	*outLen = len;
	if (len == 0xFFFFU) {
		reader->state = SULPHA_BER_ERROR;
		return false;
	}

	if (reader->state != SULPHA_BER_OK)
		return false;

	sulphaBerNext(reader);
	return true;
}

SulphaBerStream *sulphaBerResetBuffer(SulphaBerStream *stream, void *buf, SceUInt32 capacity)
{
	stream->writePos = 4;
	stream->bodyStart = 4;
	stream->containerOffset = 4;
	stream->containerLen = 0;
	stream->state = SULPHA_BER_OK;
	stream->capacity = capacity;
	stream->buffer = (SceUInt8 *)buf;
	return stream;
}

bool sulphaBerWriteRaw(SulphaBerStream *stream, SceUInt8 tag, const void *data, SceUInt32 len)
{
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerPutTagValue(stream, tag, data, len);
}

bool sulphaBerWriteUInt16(SulphaBerStream *stream, SceUInt16 val)
{
	SceUInt64 tmp = val;
	SceUInt16 be = __builtin_bswap16(val);
	const SceUInt8 *bytes = (const SceUInt8 *)&be + 1;
	SceUInt32 len = 1;

	while ((tmp >>= 8) != 0) {
		bytes--;
		len++;
	}

	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, 2, bytes, len);
}

bool sulphaBerWriteUInt32(SulphaBerStream *stream, SceUInt32 val)
{
	SceUInt32 be = __builtin_bswap32(val);
	const SceUInt8 *bytes = (const SceUInt8 *)&be;
	SceUInt32 len = 1;
	SceUInt32 tmp = val >> 8;

	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, 2, bytes + (4U - len), len);
}

bool sulphaBerWriteTaggedUInt16(SulphaBerStream *stream, SceUInt8 tag, SceUInt16 val)
{
	SceUInt64 tmp = val;
	SceUInt16 be = __builtin_bswap16(val);
	const SceUInt8 *bytes = (const SceUInt8 *)&be + 1;
	SceUInt32 len = 1;

	while ((tmp >>= 8) != 0) {
		bytes--;
		len++;
	}

	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;

	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, bytes, len);
}

bool sulphaBerWriteTaggedInt16(SulphaBerStream *stream, SceUInt8 tag, SceInt16 val)
{
	SceUInt64 tmp = (SceUInt64)(SceInt64)val >> 8;
	SceUInt16 be = sulphaBerSwap16((SceUInt16)val);
	SceUInt32 len = 1;

	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, (const SceUInt8 *)&be + (2U - len), len);
}

bool sulphaBerWriteTaggedUInt32(SulphaBerStream *stream, SceUInt8 tag, SceUInt32 val)
{
	SceUInt32 be = __builtin_bswap32(val);
	const SceUInt8 *bytes = (const SceUInt8 *)&be;
	SceUInt32 len = 1;
	SceUInt32 tmp = val >> 8;

	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, bytes + (4U - len), len);
}

bool sulphaBerWriteTaggedInt32(SulphaBerStream *stream, SceUInt8 tag, SceInt32 val)
{
	SceUInt32 be = __builtin_bswap32((SceUInt32)val);
	const SceUInt8 *bytes = (const SceUInt8 *)&be;
	SceUInt32 len = 1;
	SceUInt64 tmp = (SceUInt64)(SceInt64)val >> 8;

	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, bytes + (4U - len), len);
}

bool sulphaBerWriteTaggedUInt64(SulphaBerStream *stream, SceUInt8 tag, SceUInt64 val)
{
	SceUInt32 be[2];
	be[0] = __builtin_bswap32((SceUInt32)(val >> 32));
	be[1] = __builtin_bswap32((SceUInt32)val);

	SceUInt32 len = 1;
	SceUInt64 tmp = val >> 8;
	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, (const SceUInt8 *)be + (8U - len), len);
}

bool sulphaBerWriteTaggedUInt8(SulphaBerStream *stream, SceUInt8 tag, SceUInt8 val)
{
	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, &val, 1);
}

bool sulphaBerWriteTaggedInt8(SulphaBerStream *stream, SceUInt8 tag, SceInt8 val)
{
	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;

	/* the byte count comes from the sign-extended value, as for the wider writers */
	SceUInt32 len = 1;
	SceUInt64 tmp = (SceUInt64)(SceInt64)val >> 8;
	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, &val, len);
}

bool sulphaBerWriteTaggedFloat32(SulphaBerStream *stream, SceUInt8 tag, float val)
{
	union { float f; SceUInt32 u; } conv = { val };
	SceUInt32 be = __builtin_bswap32(conv.u);
	const SceUInt8 *bytes = (const SceUInt8 *)&be;
	SceUInt32 len = 1;
	SceUInt64 tmp = (SceUInt64)conv.u >> 8;

	while (tmp != 0) {
		len++;
		tmp >>= 8;
	}

	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, bytes + (4U - len), len);
}

bool sulphaBerWriteTaggedBytes(SulphaBerStream *stream, SceUInt8 tag, const void *data, SceUInt32 len)
{
	if (len == 0 || data == NULL)
		return true;
	if ((tag & 0xC0U) == 0)
		tag |= 0x80U;
	if (stream->state != SULPHA_BER_OK)
		return false;

	return sulphaBerWriteTagValue(stream, tag, data, len);
}

bool sulphaBerBeginContainer(SulphaBerStream *stream, SceUInt8 tag, SceUInt8 flags,
				SulphaBerMarker *marker)
{
	SceUInt32 state = stream->state;

	marker->prevOffset = 0xFFFFU;
	marker->prevLen = 0xFFFFU;

	if (state != SULPHA_BER_OK)
		return false;
	if (stream->capacity < stream->writePos + 4U) {
		stream->state = SULPHA_BER_ERROR;
		return false;
	}

	stream->state = SULPHA_BER_OK;
	marker->prevLen = (SceUInt16)stream->containerLen;
	marker->prevOffset = (SceUInt16)stream->containerOffset;

	stream->containerOffset = stream->writePos;
	stream->containerLen = 0;

	stream->buffer[stream->writePos] = (SceUInt8)((tag & 0x3FU) | flags | 0x20U);
	stream->writePos++;
	stream->containerLen++;
	stream->buffer[stream->writePos] = 0;
	stream->writePos++;
	stream->containerLen++;
	stream->buffer[stream->writePos] = 0;
	stream->writePos++;
	stream->containerLen++;
	stream->buffer[stream->writePos] = 0;
	stream->writePos++;
	stream->containerLen++;

	return marker->prevOffset != 0xFFFFU && marker->prevLen != 0xFFFFU;
}

bool sulphaBerEndContainer(SulphaBerStream *stream, const SulphaBerMarker *marker)
{
	if (stream->state != SULPHA_BER_OK || marker->prevOffset == 0xFFFFU)
		return false;

	SceUInt16 bodyLen = (SceUInt16)(stream->containerLen - 4U);
	stream->buffer[stream->containerOffset + 1] = 0x82U;
	stream->buffer[stream->containerOffset + 2] = (SceUInt8)(bodyLen >> 8);
	stream->buffer[stream->containerOffset + 3] = (SceUInt8)bodyLen;

	SceUInt16 prevLen = marker->prevLen;
	SceUInt16 prevOffset = marker->prevOffset;
	stream->containerLen += prevLen;
	stream->containerOffset = prevOffset;
	return true;
}

void *sulphaBerAllocStream(SulphaBerStream *stream, SulphaAllocator *alloc, SceUInt32 capacity)
{
	void *buf = alloc->alloc(alloc, capacity, 0);
	sulphaBerInitStream(stream, buf, capacity);
	return buf;
}

SulphaBerStream *sulphaBerInitStream(SulphaBerStream *stream, void *buf, SceUInt32 capacity)
{
	stream->writePos = 0;
	stream->bodyStart = 0;
	stream->containerOffset = 0;
	stream->containerLen = 0;
	stream->state = SULPHA_BER_OK;
	stream->capacity = capacity;
	stream->buffer = (SceUInt8 *)buf;

	if (buf != NULL && capacity > 3) {
		stream->header = (SulphaMsgHeader *)buf;
		stream->header->payloadLength = 0;
		stream->writePos = 4;
		stream->bodyStart = 4;
		stream->containerOffset = 4;
	} else {
		stream->header = NULL;
	}
	return stream;
}

SulphaBerStream *sulphaBerResetStream(SulphaBerStream *stream)
{
	stream->writePos = 4;
	stream->bodyStart = 4;
	stream->containerOffset = 4;
	stream->containerLen = 0;
	stream->state = SULPHA_BER_OK;
	return stream;
}

SceUInt8 *sulphaBerGetBuffer(const SulphaBerStream *stream)
{
	return stream->buffer;
}

SceUInt16 sulphaBerGetPayloadLength(const SulphaBerStream *stream)
{
	return sulphaBerSwap16(stream->header->payloadLength);
}

SceUInt8 sulphaBerGetAgentId(const SulphaBerStream *stream)
{
	return stream->header->agentId;
}

SulphaBerStream *sulphaBerSetAgentId(SulphaBerStream *stream, SceUInt8 agentId)
{
	stream->header->agentId = agentId;
	return stream;
}

SulphaBerStream *sulphaBerSetHeader(SulphaBerStream *stream, SceUInt8 flags, SceUInt8 agentId)
{
	stream->header->flags = flags;
	stream->header->agentId = agentId;
	return stream;
}

SceUInt32 sulphaBerFinalize(SulphaBerStream *stream)
{
	SceUInt16 payloadLen = (SceUInt16)(stream->writePos - stream->bodyStart);
	SceUInt16 lengthField = sulphaBerSwap16(payloadLen);

	stream->header->payloadLength = lengthField;
	if (payloadLen != 0)
		return (SceUInt16)(sulphaBerSwap16(lengthField) + 4U);
	return 0;
}

SulphaBerStream *sulphaBerGetReader(SulphaBerStream *stream, SulphaBerReader **outReader)
{
	*outReader = &stream->reader;
	return stream;
}

SulphaBerStream *sulphaBerGetWriter(SulphaBerStream *stream, SulphaBerStream **outWriter)
{
	*outWriter = stream;
	return stream;
}

SceInt32 sulphaBerBeginRead(SulphaBerStream *stream, SceUInt8 *outMsgType)
{
	SulphaBerReader *reader = &stream->reader;
	SceUInt16 payloadLen = sulphaBerGetPayloadLength(stream);

	reader->end = (SceUInt32)payloadLen + 4U;
	reader->pos = 4;
	reader->state = SULPHA_BER_INIT;
	reader->data = stream->buffer;

	if (outMsgType == NULL)
		return 0;

	if (reader->end == 4) {
		reader->state = SULPHA_BER_EOF;
		return SULPHA_ERROR_INTERNAL;
	}

	if (!sulphaBerValidateCurrent(reader)) {
		reader->state = SULPHA_BER_ERROR;
		return SULPHA_ERROR_INTERNAL;
	}

	reader->state = SULPHA_BER_OK;
	*outMsgType = reader->data[reader->pos] & 0x1FU;

	sulphaBerEnter(reader);
	if (!sulphaBerReaderNext(reader))
		return SULPHA_ERROR_INTERNAL;

	return 0;
}
