#ifndef SKYHOOK_BIT_READER_H
#define SKYHOOK_BIT_READER_H

#include "wps_spi.h"

#include <cstddef>
#include <stdint.h>

namespace WPS {

class BitReader {
public:
	BitReader() {}

	/* 0x81047d9c */
	BitReader(const unsigned char *data, size_t bitOffset, size_t bitLen)
		: _data(data)
		, _bitOffset(bitOffset)
		, _totalBits(bitOffset + bitLen)
	{
		if (data == NULL)
			_totalBits = 0;
	}

	/* 0x81024174 */
	bool readBits(unsigned char *dst, size_t numBits);
	/* 0x81024204 */
	uint32_t readUint32(uint8_t numBits);
	/* 0x81024242 */
	int32_t readInt32(uint8_t numBits);
	/* 0x81024292 */
	uint64_t readUint64(uint8_t numBits);
	/* 0x810242ea */
	bool readVarUint64(uint64_t &outVal);

	/* 0x81058828 (uint64_t), 0x810588bc (uint8_t) */
	template <typename T>
	bool readBigEndianBits(T &outVal, size_t numBits)
	{
		outVal = 0;
		if (numBits > sizeof(T) * 8)
			return false;
		if (_bitOffset + numBits > _totalBits)
			return false;

		const unsigned char *src = _data + (_bitOffset >> 3);
		size_t bitRem = _bitOffset & 7;
		_bitOffset += numBits;

		unsigned char *dst = reinterpret_cast<unsigned char *>(&outVal) + ((numBits + 7) >> 3) - 1;
		if (bitRem == 0) {
			while (numBits >= 8) {
				*dst-- = *src++;
				numBits -= 8;
			}
		}

		size_t shiftLeft = 8 - bitRem;
		int cur = static_cast<int>(*src) >> bitRem;
		while (numBits >= 8) {
			unsigned char next = *++src;
			numBits -= 8;
			*dst-- = static_cast<unsigned char>(cur | (next << shiftLeft));
			cur = static_cast<int>(next) >> bitRem;
		}

		if (numBits != 0) {
			unsigned char mask = static_cast<unsigned char>(~(0xFF << numBits));
			if (numBits > shiftLeft)
				*dst = static_cast<unsigned char>(((src[1] << shiftLeft) | cur) & mask);
			else
				*dst = static_cast<unsigned char>(cur & mask);
		}
		return true;
	}

	size_t bitOffset() const { return _bitOffset; }
	void setBitOffset(size_t offset) { _bitOffset = offset; }
	size_t remainingBits() const { return _totalBits - _bitOffset; }
	bool atEnd() const { return _bitOffset >= _totalBits; }
	void skipBits(size_t numBits) { _bitOffset += numBits; }

	/* 0x810472d4 */
	BitReader &alignToByte()
	{
		size_t rem = _bitOffset & 7;
		if (rem != 0)
			_bitOffset += 8 - rem;
		return *this;
	}

private:
	const unsigned char *_data;
	size_t _bitOffset;
	size_t _totalBits;
};

class MappedBitReader {
public:
	/* 0x810472e8 */
	MappedBitReader(SPI::FileView *view, size_t bitOffset, size_t bitLen)
		: _view(view)
		, _buf(NULL)
	{
		size_t bitRem = bitOffset & 7;
		size_t totalBits = bitRem + bitLen;
		size_t byteLen = (totalBits >> 3) + ((totalBits & 7) != 0 ? 1 : 0);
		_buf = _view->read(bitOffset >> 3, byteLen);
		_reader = BitReader(_buf, bitRem, bitLen);
	}

	/* 0x8104729c */
	~MappedBitReader()
	{
		if (_buf != NULL) {
			_view->release(_buf);
			_buf = NULL;
		}
	}

	bool isValid() const { return _buf != NULL; }
	BitReader &reader() { return _reader; }

private:
	MappedBitReader(const MappedBitReader &);
	MappedBitReader &operator=(const MappedBitReader &);

	SPI::FileView *_view;
	unsigned char *_buf;
	BitReader _reader;
};

} /* namespace WPS */

#endif /* SKYHOOK_BIT_READER_H */
