#include "tile_search.h"

namespace WPS {

/* 0x810243b0 */
size_t TileSubheader::entryPayloadBits() const
{
	uint8_t attrBits = 0;
	for (std::vector<uint8_t>::const_iterator it = attrBitWidths.begin();
	     it != attrBitWidths.end(); ++it) {
		attrBits = static_cast<uint8_t>(attrBits + *it);
	}
	return static_cast<size_t>(latBits) + static_cast<size_t>(lonBits) + attrBits;
}

/* 0x810243da */
bool searchTile(uint64_t targetKey,
                SPI::FileView *fileView,
                const TileSubheader &subheader,
                const uint8_t &keyBits,
                double &outLat,
                double &outLon,
                std::vector<uint32_t> &outAttrs,
                bool &outCorrupt)
{
	outCorrupt = false;
	uint32_t numBlocks = subheader.numBlocks;
	uint32_t indexBits = numBlocks * (16 + keyBits) - 16;
	uint32_t dataStartByte = ((subheader.indexBitOffset + indexBits) >> 3) +
	                         (((subheader.indexBitOffset + indexBits) & 7) != 0 ? 1 : 0);

	uint64_t blockKey = 0;
	uint32_t blockBitOffset = 0;
	uint32_t blockBitLen = 0;
	uint32_t blockIdx = 1;
	{
		MappedBitReader indexReader(fileView, subheader.indexBitOffset, indexBits);
		if (!indexReader.isValid())
			return false;

		blockKey = indexReader.reader().readUint64(keyBits);
		if (subheader.numBlocks == 1)
			blockBitLen = subheader.totalDataBits - indexBits;
		if (targetKey < blockKey)
			return false;

		if (subheader.numBlocks > 1) {
			for (blockIdx = 1; blockIdx < subheader.numBlocks; ++blockIdx) {
				uint64_t nextKey = indexReader.reader().readUint64(keyBits);
				uint32_t nextLen = indexReader.reader().readUint32(16);
				blockBitLen = nextLen;
				if (targetKey < nextKey)
					break;
				blockKey = nextKey;
				blockBitOffset += nextLen;
				if (targetKey == nextKey) {
					blockBitLen = static_cast<uint32_t>(subheader.entryPayloadBits()) + 8;
					break;
				}
			}
		}
	}

	if (blockIdx == subheader.numBlocks && targetKey > blockKey)
		return false;

	int64_t delta = static_cast<int64_t>(targetKey - blockKey);
	MappedBitReader dataReader(fileView, blockBitOffset + (dataStartByte << 3), blockBitLen);
	if (!dataReader.isValid())
		return false;

	while (dataReader.reader().remainingBits() >= 8) {
		uint64_t step = 0;
		if (!dataReader.reader().readVarUint64(step)) {
			outCorrupt = true;
			return false;
		}
		delta -= static_cast<int64_t>(step);
		if (delta == 0) {
			int64_t latInt = static_cast<int64_t>(subheader.baseLat) +
			                 static_cast<uint64_t>(dataReader.reader().readUint32(subheader.latBits));
			outLat = static_cast<double>(latInt) * subheader.resolution;

			int64_t lonInt = static_cast<int64_t>(subheader.baseLon) +
			                 static_cast<uint64_t>(dataReader.reader().readUint32(subheader.lonBits));
			outLon = static_cast<double>(lonInt) * subheader.resolution;
			if (outLon >= 180.0)
				outLon -= 360.0;

			outAttrs.resize(subheader.attrBitWidths.size());
			for (size_t i = 0; i < outAttrs.size(); ++i)
				outAttrs[i] = dataReader.reader().readUint32(subheader.attrBitWidths[i]);
			return true;
		}
		if (delta < 0)
			return false;
		dataReader.reader().skipBits(subheader.entryPayloadBits());
	}
	return false;
}

/* 0x81024728 */
uint64_t shiftRight64(uint64_t val, uint32_t shift)
{
	return val >> shift;
}

/* 0x81024732 */
uint64_t replaceHighBits64(uint64_t val, uint32_t highBits, uint32_t shift)
{
	return (static_cast<uint64_t>(highBits) << shift) | (val & ~(~0ULL << shift));
}

/* 0x81024772 */
bool fitsInInt32(int64_t val)
{
	return val >= -2147483648LL && val <= 2147483647LL;
}

} /* namespace WPS */
