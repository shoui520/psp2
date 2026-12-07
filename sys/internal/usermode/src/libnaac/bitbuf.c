/* the encoder's bit buffers: a ring of bits in 32-bit words, filled from bit 0 of each word, with a CRC over
 * the next crcRemaining bits written */
#include "naac_front.h"


#define NAAC_BITBUF_TOP_BIT 0x80000000u

/* runs the CRC over the leading bits, then stores count bits of value, most significant first */
void naacBitBufPutBits(NaacBitBuf *bb, SceUInt32 value, SceInt32 count)
{
	SceInt32 remaining, crcCount, available, i;
	SceUInt32 crcValue, mask, bit, index, pos, size;
	SceUInt16 reg;
	int dataBit;

	if (bb->crcRemaining != 0) {
		if (bb->crcRemaining < count) {
			remaining = 0;
			crcCount = bb->crcRemaining;
			crcValue = value >> (count - crcCount);
		} else {
			remaining = bb->crcRemaining - count;
			crcCount = count;
			crcValue = value;
		}
		if (crcCount > 0) {
			reg = bb->crcRegister;
			dataBit = (crcValue & (1u << (crcCount - 1))) != 0;
			for (i = 0; i < crcCount; i++) {
				if (((reg & bb->crcMask) != 0) != dataBit)
					reg = (SceUInt16)(reg << 1) ^ bb->crcPolynomial;
				else
					reg = (SceUInt16)(reg << 1);
			}
			bb->crcRegister = reg;
		}
		bb->crcRemaining = remaining;
	}

	size = bb->size;
	pos = bb->writePos;
	available = size - pos;
	if (count >= available) {
		mask = 1u << (count - 1);
		for (i = 0; i < count; i++) {
			if (value & mask)
				bb->data[pos >> 5] |= 1u << (pos & 31);
			else
				bb->data[pos >> 5] &= ~(1u << (pos & 31));
			pos++;
			if (pos == size)
				pos = 0;
			mask >>= 1;
		}
		bb->writePos = pos;
	} else {
		index = pos >> 5;
		bit = 1u << (pos & 31);
		for (mask = 1u << (count - 1); mask != 0; mask >>= 1) {
			if (value & mask)
				bb->data[index] |= bit;
			else
				bb->data[index] &= ~bit;
			if (bit & NAAC_BITBUF_TOP_BIT) {
				index++;
				bit = 1;
			} else {
				bit <<= 1;
			}
		}
		bb->writePos = count + pos;
	}
}

/* takes count bits, the first one most significant */
SceUInt32 naacBitBufGetBits(NaacBitBuf *bb, SceInt32 count)
{
	SceUInt32 value, bit, index;
	SceInt32 pos, size, available, i;

	size = bb->size;
	pos = bb->readPos;
	available = size - pos;
	if (count >= available) {
		if (count <= 0)
			return 0;
		value = 0;
		for (i = 0; i < count; i++) {
			value = (value << 1) | ((bb->data[(SceUInt32)pos >> 5] & (1u << (pos & 31))) != 0);
			pos++;
			if (pos == size)
				pos = 0;
		}
		bb->readPos = pos;
	} else {
		value = 0;
		if (count > 0) {
			index = (SceUInt32)pos >> 5;
			bit = 1u << (pos & 31);
			for (i = 0; i < count; i++) {
				value = (value << 1) | ((bb->data[index] & bit) != 0);
				if (bit & NAAC_BITBUF_TOP_BIT) {
					index++;
					bit = 1;
				} else {
					bit <<= 1;
				}
			}
		}
		bb->readPos = count + pos;
	}
	return value;
}

/* moves the read position by offset bits, wrapping around the ring; returns the old position */
static inline NaacBitBuf *naacBitBufDescriptor(NaacWork *memory, SceInt32 index)
{
	switch (index) {
	case NAAC_BITBUF_FRAME:
		return &memory->bitBuf.buffer[NAAC_BITBUF_FRAME];
	case NAAC_BITBUF_ADIF:
		return &memory->bitBuf.buffer[NAAC_BITBUF_ADIF];
	case NAAC_BITBUF_PCE:
		return &memory->bitBuf.buffer[NAAC_BITBUF_PCE];
	case NAAC_BITBUF_COPYRIGHT:
		return &memory->bitBuf.buffer[NAAC_BITBUF_COPYRIGHT];
	default:
		return NULL;
	}
}

static inline SceUInt32 *naacBitBufStorage(NaacWork *memory, SceInt32 index)
{
	switch (index) {
	case NAAC_BITBUF_FRAME:
		return memory->bitBuf.frame;
	case NAAC_BITBUF_ADIF:
		return memory->bitBuf.adif;
	case NAAC_BITBUF_PCE:
		return memory->bitBuf.programConfig;
	case NAAC_BITBUF_COPYRIGHT:
		return memory->bitBuf.copyright;
	default:
		return NULL;
	}
}

/* hands out one of the bit buffers in the core memory, emptied, holding size bits */
NaacBitBuf *naacGetBitBuffer(void *work, SceInt32 index, SceInt32 size)
{
	NaacBitBuf *bb;

	bb = naacBitBufDescriptor(work, index);
	if (bb != NULL) {
		bb->data = naacBitBufStorage(work, index);
		if (bb->data != NULL) {
			bb->size = size;
			bb->readPos = 0;
			bb->writePos = 0;
			bb->crcLength = 0;
			bb->crcRemaining = 0;
		} else {
			bb = NULL;
		}
	}
	return bb;
}

SceInt32 naacBitBufWindRead(NaacBitBuf *bb, SceInt32 offset)
{
	SceInt32 old = bb->readPos;

	bb->readPos += offset;
	while (bb->readPos < 0)
		bb->readPos += bb->size;
	while (bb->readPos >= bb->size)
		bb->readPos -= bb->size;
	return old;
}

SceInt32 naacBitBufWindWrite(NaacBitBuf *bb, SceInt32 offset)
{
	SceInt32 old = bb->writePos;

	bb->writePos += offset;
	while (bb->writePos < 0)
		bb->writePos += bb->size;
	while (bb->writePos >= bb->size)
		bb->writePos -= bb->size;
	return old;
}

/* runs the CRC on over zero bits to the end of its length */
void naacBitBufFlushCrc(NaacBitBuf *bb)
{
	SceUInt16 crc;
	SceInt32 i;

	if (bb->crcRemaining > 0) {
		crc = bb->crcRegister;
		for (i = 0; i < bb->crcRemaining; i++) {
			if ((crc & bb->crcMask) != 0)
				crc = (SceUInt16)(crc << 1) ^ bb->crcPolynomial;
			else
				crc = crc << 1;
		}
		bb->crcRegister = crc;
	}
	bb->crcRemaining = 0;
}

SceInt32 naacBitBufWrite(NaacBitBuf *bb, SceUInt32 value, SceInt32 count)
{
	if (count != 0)
		naacBitBufPutBits(bb, value, count);
	return 1;
}

SceUInt32 naacBitBufRead(NaacBitBuf *bb, SceInt32 count)
{
	if (count != 0)
		return naacBitBufGetBits(bb, count);
	return 0;
}

/* the bits written and not yet read */
SceInt32 naacBitBufGetValidBits(const NaacBitBuf *bb)
{
	if (bb->writePos < bb->readPos)
		return bb->writePos + bb->size - bb->readPos;
	return bb->writePos - bb->readPos;
}

void naacBitBufSetCrcRegister(NaacBitBuf *bb, SceUInt16 value)
{
	bb->crcRegister = value;
}

void naacBitBufSetCrcPolynomial(NaacBitBuf *bb, SceUInt16 polynomial, SceUInt16 mask)
{
	bb->crcPolynomial = polynomial;
	bb->crcMask = mask;
}

SceUInt16 naacBitBufGetCrcRegister(const NaacBitBuf *bb)
{
	return bb->crcRegister;
}

/* starts a CRC over the next count bits written, when CRCs are enabled */
void naacBitBufStartCrc(NaacBitBuf *bb, SceInt32 count)
{
	if (bb->crcLength != 0)
		bb->crcRemaining = count;
}

void naacBitBufSetCrcLength(NaacBitBuf *bb, SceInt32 length)
{
	bb->crcLength = length;
	if (length == 0)
		bb->crcRemaining = 0;
}

/* the CRC regions of a frame (bit_aac.c and bit_enc.c fill them), and the CRC over them */

static const SceUInt16 naacCrcTable[256] = {
	0x0000, 0x8005, 0x800f, 0x000a, 0x801b, 0x001e, 0x0014, 0x8011,
	0x8033, 0x0036, 0x003c, 0x8039, 0x0028, 0x802d, 0x8027, 0x0022,
	0x8063, 0x0066, 0x006c, 0x8069, 0x0078, 0x807d, 0x8077, 0x0072,
	0x0050, 0x8055, 0x805f, 0x005a, 0x804b, 0x004e, 0x0044, 0x8041,
	0x80c3, 0x00c6, 0x00cc, 0x80c9, 0x00d8, 0x80dd, 0x80d7, 0x00d2,
	0x00f0, 0x80f5, 0x80ff, 0x00fa, 0x80eb, 0x00ee, 0x00e4, 0x80e1,
	0x00a0, 0x80a5, 0x80af, 0x00aa, 0x80bb, 0x00be, 0x00b4, 0x80b1,
	0x8093, 0x0096, 0x009c, 0x8099, 0x0088, 0x808d, 0x8087, 0x0082,
	0x8183, 0x0186, 0x018c, 0x8189, 0x0198, 0x819d, 0x8197, 0x0192,
	0x01b0, 0x81b5, 0x81bf, 0x01ba, 0x81ab, 0x01ae, 0x01a4, 0x81a1,
	0x01e0, 0x81e5, 0x81ef, 0x01ea, 0x81fb, 0x01fe, 0x01f4, 0x81f1,
	0x81d3, 0x01d6, 0x01dc, 0x81d9, 0x01c8, 0x81cd, 0x81c7, 0x01c2,
	0x0140, 0x8145, 0x814f, 0x014a, 0x815b, 0x015e, 0x0154, 0x8151,
	0x8173, 0x0176, 0x017c, 0x8179, 0x0168, 0x816d, 0x8167, 0x0162,
	0x8123, 0x0126, 0x012c, 0x8129, 0x0138, 0x813d, 0x8137, 0x0132,
	0x0110, 0x8115, 0x811f, 0x011a, 0x810b, 0x010e, 0x0104, 0x8101,
	0x8303, 0x0306, 0x030c, 0x8309, 0x0318, 0x831d, 0x8317, 0x0312,
	0x0330, 0x8335, 0x833f, 0x033a, 0x832b, 0x032e, 0x0324, 0x8321,
	0x0360, 0x8365, 0x836f, 0x036a, 0x837b, 0x037e, 0x0374, 0x8371,
	0x8353, 0x0356, 0x035c, 0x8359, 0x0348, 0x834d, 0x8347, 0x0342,
	0x03c0, 0x83c5, 0x83cf, 0x03ca, 0x83db, 0x03de, 0x03d4, 0x83d1,
	0x83f3, 0x03f6, 0x03fc, 0x83f9, 0x03e8, 0x83ed, 0x83e7, 0x03e2,
	0x83a3, 0x03a6, 0x03ac, 0x83a9, 0x03b8, 0x83bd, 0x83b7, 0x03b2,
	0x0390, 0x8395, 0x839f, 0x039a, 0x838b, 0x038e, 0x0384, 0x8381,
	0x0280, 0x8285, 0x828f, 0x028a, 0x829b, 0x029e, 0x0294, 0x8291,
	0x82b3, 0x02b6, 0x02bc, 0x82b9, 0x02a8, 0x82ad, 0x82a7, 0x02a2,
	0x82e3, 0x02e6, 0x02ec, 0x82e9, 0x02f8, 0x82fd, 0x82f7, 0x02f2,
	0x02d0, 0x82d5, 0x82df, 0x02da, 0x82cb, 0x02ce, 0x02c4, 0x82c1,
	0x8243, 0x0246, 0x024c, 0x8249, 0x0258, 0x825d, 0x8257, 0x0252,
	0x0270, 0x8275, 0x827f, 0x027a, 0x826b, 0x026e, 0x0264, 0x8261,
	0x0220, 0x8225, 0x822f, 0x022a, 0x823b, 0x023e, 0x0234, 0x8231,
	0x8213, 0x0216, 0x021c, 0x8219, 0x0208, 0x820d, 0x8207, 0x0202,
};

/* the byte at a bit offset inside the first size bytes of data; bytes past the end read as zero */
#define NAAC_CRC_BYTE(data, size, index, shift)                                                                        \
	(((index) < (size) ? (SceUInt8)((data)[index] << (shift)) : 0) |                                               \
	 ((index) + 1 < (size) ? (SceUInt8)((data)[(index) + 1] >> (8 - (shift))) : 0))

#define NAAC_CRC_ADD_BYTE(crc, byte) ((crc) = naacCrcTable[(byte) ^ ((crc) >> 8)] ^ (SceUInt16)((crc) << 8))

static SceUInt16 naacCrcAddBits(SceUInt16 crc, SceUInt32 byte, SceInt32 count)
{
	SceUInt16 shifted;
	int top, i;

	for (i = 0; i < count; i++) {
		shifted = (SceUInt16)(crc << 1);
		top = (byte >> 7) == ((SceUInt32)crc >> 15);
		crc = shifted ^ NAAC_CRC_POLYNOMIAL;
		byte = (SceUInt8)(byte << 1);
		if (top)
			crc = shifted;
	}
	return crc;
}

SceInt32 naacCalcCrc(const SceUInt8 *data, SceInt32 size, NaacCrcInfo *info)
{
	const NaacCrcRegion *region;
	SceUInt16 crc;
	SceUInt32 byte;
	SceInt32 first, shift, bytes, rest, last, index;
	int i;

	if (info->numRegions <= 0)
		return 0;
	crc = 0xffff;
	for (i = 0; i < info->numRegions; i++) {
		region = &info->region[i];
		first = region->start >> 3;
		shift = region->start & 7;
		bytes = (region->end - region->start) >> 3;
		rest = (region->end - region->start) & 7;
		switch (region->type) {
		case NAAC_CRC_REGION_BYTES:
			for (index = first; index < first + bytes; index++)
				NAAC_CRC_ADD_BYTE(crc, NAAC_CRC_BYTE(data, size, index, shift));
			break;
		case NAAC_CRC_REGION_BITS:
		case NAAC_CRC_REGION_BITS_TOO:
			for (index = first; index < first + bytes; index++)
				NAAC_CRC_ADD_BYTE(crc, NAAC_CRC_BYTE(data, size, index, shift));
			if (rest != 0) {
				byte = NAAC_CRC_BYTE(data, size, index, shift) & (255 << (8 - rest));
				crc = naacCrcAddBits(crc, byte, rest);
			}
			break;
		case NAAC_CRC_REGION_LONG:
			last = first + NAAC_MIN(bytes, NAAC_CRC_LONG_BYTES);
			for (index = first; index < last; index++)
				NAAC_CRC_ADD_BYTE(crc, NAAC_CRC_BYTE(data, size, index, shift));
			byte = rest != 0 ? NAAC_CRC_BYTE(data, size, index, shift) & (255 << (8 - rest)) : 0;
			for (; index <= first + NAAC_CRC_LONG_BYTES - 1; index++) {
				NAAC_CRC_ADD_BYTE(crc, byte);
				byte = 0;
			}
			break;
		case NAAC_CRC_REGION_SHORT:
			last = first + NAAC_MIN(bytes, NAAC_CRC_SHORT_BYTES);
			for (index = first; index < last; index++)
				NAAC_CRC_ADD_BYTE(crc, NAAC_CRC_BYTE(data, size, index, shift));
			byte = rest != 0 ? NAAC_CRC_BYTE(data, size, index, shift) & (255 << (8 - rest)) : 0;
			for (; index <= first + NAAC_CRC_SHORT_BYTES - 1; index++) {
				NAAC_CRC_ADD_BYTE(crc, byte);
				byte = 0;
			}
			break;
		default:
			break;
		}
	}
	info->crc = crc;
	return 0;
}
