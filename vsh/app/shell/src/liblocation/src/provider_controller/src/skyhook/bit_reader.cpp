#include "bit_reader.h"

#include <algorithm>
#include <cstring>

namespace WPS {

/* 0x810774f8 */
static const uint8_t s_varintMasks[8] = {
	0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01
};

/* 0x81077500 */
static const uint64_t s_varintOffsets[8] = {
	0x0000000000000000ULL,
	0x0000000000000080ULL,
	0x0000000000004080ULL,
	0x0000000000204080ULL,
	0x0000000010204080ULL,
	0x0000000810204080ULL,
	0x0000040810204080ULL,
	0x0002040810204080ULL
};

/* 0x81077540 */
static const uint32_t s_varintExtraBytes[256] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
	2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
	3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 7, 7
};

/* 0x81024174 */
bool BitReader::readBits(unsigned char *dst, size_t numBits)
{
	if (numBits == 0)
		return true;

	size_t nextBit = _bitOffset + numBits;
	if (nextBit > _totalBits)
		return false;

	size_t curBit = _bitOffset;
	const unsigned char *base = _data;
	_bitOffset = nextBit;

	size_t byteIdx = curBit >> 3;
	size_t bitRem = curBit & 7;
	const unsigned char *src = base + byteIdx;
	size_t numBytes = (numBits + 7) >> 3;
	size_t shiftLeft = 8 - bitRem;

	if (bitRem == 0) {
		std::copy(src, src + numBytes, dst);
		return true;
	}

	int cur = static_cast<int>(base[byteIdx]) >> bitRem;
	while (numBits >= 8) {
		unsigned char next = *++src;
		numBits -= 8;
		*dst++ = static_cast<unsigned char>(cur | (next << shiftLeft));
		cur = static_cast<int>(next) >> bitRem;
	}

	if (numBits != 0) {
		if (numBits <= shiftLeft) {
			*dst = static_cast<unsigned char>(cur);
			return true;
		}
		*dst = static_cast<unsigned char>(cur | (src[1] << shiftLeft));
	}
	return true;
}

/* 0x81024204 */
uint32_t BitReader::readUint32(uint8_t numBits)
{
	uint32_t val = 0;
	readBits(reinterpret_cast<unsigned char *>(&val), numBits);
	if (numBits != 32)
		val &= (1U << numBits) - 1;
	return val;
}

/* 0x81024242 */
int32_t BitReader::readInt32(uint8_t numBits)
{
	int32_t val = 0;
	readBits(reinterpret_cast<unsigned char *>(&val), numBits);
	if (numBits != 32) {
		int32_t mask = ~(-1 << numBits);
		val &= mask;
		if ((val & (1 << (numBits - 1))) != 0)
			val |= ~mask;
	}
	return val;
}

/* 0x81024292 */
uint64_t BitReader::readUint64(uint8_t numBits)
{
	uint64_t val = 0;
	readBits(reinterpret_cast<unsigned char *>(&val), numBits);
	if (numBits != 48)
		val &= (1ULL << numBits) - 1;
	return val;
}

/* 0x810242ea */
bool BitReader::readVarUint64(uint64_t &outVal)
{
	uint8_t firstByte;
	if (!readBigEndianBits(firstByte, 8))
		return false;

	uint32_t extraBytes = s_varintExtraBytes[firstByte];
	if (extraBytes == 0) {
		outVal = firstByte;
		return true;
	}

	if (((_totalBits - _bitOffset) >> 3) < extraBytes)
		return false;

	uint64_t tail = 0;
	if (!readBigEndianBits(tail, extraBytes * 8))
		return false;

	uint64_t high = static_cast<uint64_t>(static_cast<uint8_t>(firstByte & s_varintMasks[extraBytes])) << (extraBytes * 8);
	outVal = high + s_varintOffsets[extraBytes] + tail;
	return true;
}

} /* namespace WPS */
