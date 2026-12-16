#include "tile_format.h"
#include "md4.h"

#include <algorithm>
#include <cstring>

namespace WPS {

/* 0x81014690 */
static bool parseSubheaderV3(BitReader &reader,
                             uint32_t baseBitOffset,
                             uint32_t numExtra,
                             const std::vector<uint8_t> &attrBitWidths,
                             uint8_t baseResBits,
                             TileSubheader &out,
                             uint32_t tailBits)
{
	uint32_t resExp = reader.readUint32(3);
	if (resExp == 0)
		return false;

	uint32_t resBits = baseResBits + resExp;
	out.baseLat = reader.readInt32(static_cast<uint8_t>(resBits + 8));
	out.baseLon = reader.readInt32(static_cast<uint8_t>(resBits + 9));
	out.latBits = static_cast<uint8_t>(reader.readUint32(5));
	out.lonBits = static_cast<uint8_t>(reader.readUint32(5));
	if (out.latBits == 0 || out.lonBits == 0)
		return false;

	reader.alignToByte();

	uint64_t numBlocks = 0;
	if (!reader.readVarUint64(numBlocks) || !fitsInInt32(static_cast<int64_t>(numBlocks)))
		return false;

	out.numBlocks = static_cast<uint32_t>(numBlocks);
	if (numExtra != 0) {
		out.extraValues.resize(numExtra);
		for (uint32_t i = 0; i < numExtra; ++i) {
			if (!reader.readVarUint64(out.extraValues[i]))
				return false;
		}
	}

	uint32_t curBit = static_cast<uint32_t>(reader.bitOffset());
	out.indexBitOffset = baseBitOffset + curBit;
	out.totalDataBits = static_cast<uint32_t>(reader.remainingBits()) + tailBits;
	if (out.baseLat == 0 && out.baseLon == 0)
		return false;

	out.attrBitWidths = attrBitWidths;
	out.resolution = 1.0 / static_cast<double>(1ULL << resBits);
	return true;
}

/* 0x810147e8 */
static std::vector<uint8_t> readAttrBitWidths(BitReader &reader, uint32_t minCount)
{
	uint32_t count = reader.readUint32(3);
	std::vector<uint8_t> widths(std::max(count, minCount));
	for (uint32_t i = 0; i < count; ++i)
		widths[i] = static_cast<uint8_t>(reader.readUint32(5));
	reader.alignToByte();
	return widths;
}

/* 0x81014840 */
static bool parseSectionV3(BitReader &reader,
                           SPI::FileView *view,
                           uint32_t &dataBitOffset,
                           uint32_t minAttrs,
                           uint32_t minExtra,
                           uint8_t baseResBits,
                           std::vector<TileSubheader> &outSubheaders)
{
	uint32_t numExtra = reader.readUint32(2);
	if (minExtra > numExtra)
		return false;

	std::vector<uint8_t> attrBitWidths = readAttrBitWidths(reader, minAttrs);
	uint32_t subCount = reader.readUint32(24);
	outSubheaders.resize(subCount);

	for (size_t i = 0; i < outSubheaders.size(); ++i) {
		uint32_t subTotalBits = reader.readUint32(24) * 8;
		uint32_t maxHeaderBits = 337;
		uint32_t mapBits = std::min(subTotalBits, maxHeaderBits);
		MappedBitReader subReader(view, dataBitOffset, mapBits);
		if (!subReader.isValid() ||
		    !parseSubheaderV3(subReader.reader(),
		                      dataBitOffset,
		                      numExtra,
		                      attrBitWidths,
		                      baseResBits,
		                      outSubheaders[i],
		                      subTotalBits - mapBits)) {
			return false;
		}
		dataBitOffset += subTotalBits;
	}
	return true;
}

/* 0x81014952 */
static double computeWeightStep(const std::vector<TileSubheader> &subheaders)
{
	if (subheaders.empty())
		return 0.0;
	return 1.0 / ((SPI::pow(2.0, static_cast<double>(subheaders[0].attrBitWidths[1])) - 1.0) * 3.0);
}

/* 0x81014994 */
bool TileFormatWPS3::parseFooter(SPI::FileView *view)
{
	uint32_t footerLenOffset = (view->size() - 24) * 8;
	MappedBitReader footerLenReader(view, footerLenOffset, 32);
	if (!footerLenReader.isValid())
		return false;

	uint32_t footerBytes = footerLenReader.reader().readUint32(32);
	uint32_t footerOffset = footerLenOffset - footerBytes * 8;
	MappedBitReader footerReader(view, footerOffset, footerBytes * 8);
	if (!footerReader.isValid())
		return false;

	bool hasApSection = false;
	uint32_t dataBitOffset = 48;
	while (!footerReader.reader().atEnd()) {
		uint32_t sectionType = footerReader.reader().readUint32(5);
		switch (sectionType) {
		case 0:
			if (!parseSectionV3(footerReader.reader(), view, dataBitOffset, 2, 0, 15, _apSubheaders))
				return false;
			_apWeightStep = computeWeightStep(_apSubheaders);
			hasApSection = true;
			break;
		case 1:
			if (!parseSectionV3(footerReader.reader(), view, dataBitOffset, 2, 0, 15, _staticApSubheaders))
				return false;
			_staticApWeightStep = computeWeightStep(_staticApSubheaders);
			hasApSection = true;
			break;
		case 2:
			if (!parseSectionV3(footerReader.reader(), view, dataBitOffset, 2, 1, 15, _venueApSubheaders))
				return false;
			_venueApWeightStep = computeWeightStep(_venueApSubheaders);
			hasApSection = true;
			break;
		case 3:
		case 4:
			hasApSection = true;
			/* fall through */
		default: {
			uint32_t attrCount = footerReader.reader().readUint32(3);
			footerReader.reader().skipBits(attrCount * 5);
			uint32_t subCount = footerReader.reader().alignToByte().readUint32(24);
			for (uint32_t i = 0; i < subCount; ++i)
				dataBitOffset += footerReader.reader().readUint32(24) * 8;
			break;
		}
		case 5:
			if (!parseSectionV3(footerReader.reader(), view, dataBitOffset, 0, 0, 11, _cellSubheaders))
				return false;
			break;
		}
	}

	uint32_t prefixLenOffset = footerOffset - 32;
	MappedBitReader prefixLenReader(view, prefixLenOffset, 32);
	if (!prefixLenReader.isValid())
		return false;

	uint32_t prefixBytes = prefixLenReader.reader().readUint32(32);
	uint32_t prefixOffset = prefixLenOffset - prefixBytes * 8;
	MappedBitReader prefixReader(view, prefixOffset, prefixBytes * 8);
	if (!prefixReader.isValid())
		return false;

	if (hasApSection) {
		_apPrefixTable.reset(new TilePrefixTable(24, prefixReader.reader(), prefixOffset));
		uint32_t one = 1;
		uint32_t bits = ceilLog2(_apPrefixTable->entryCount());
		_apKeyBits = static_cast<uint8_t>(std::max(one, bits) + 24);
	}
	if (!_cellSubheaders.empty()) {
		_cellPrefixTable.reset(new TilePrefixTable(20, prefixReader.reader(), prefixOffset));
		uint32_t one = 1;
		uint32_t bits = ceilLog2(_cellPrefixTable->entryCount());
		_cellKeyBits = static_cast<uint8_t>(std::max(one, bits) + 32);
	}
	return true;
}

/* 0x81014caa */
static bool verifySignatureV3(SPI::FileView *view,
                              const std::vector<uint8_t> &headerBytes,
                              const std::string &key)
{
	if (view->size() < 26)
		return false;

	MappedBitReader sigReader(view, (view->size() - 20) * 8, 160);
	if (!sigReader.isValid())
		return false;

	unsigned char salt[4];
	sigReader.reader().readBits(salt, 32);

	MD4_CTX ctx;
	unsigned char digest[16];
	MD4Init(&ctx);
	MD4Update(&ctx, &headerBytes[0], headerBytes.size());
	MD4Update(&ctx, salt, 4);
	MD4Update(&ctx, reinterpret_cast<const unsigned char *>(key.c_str()), key.size());
	MD4Final(digest, &ctx);

	unsigned char expected[16];
	sigReader.reader().readBits(expected, 128);
	return memEqual(digest, expected, 16);
}

/* 0x81014d78 */
static bool readHeaderV3(SPI::FileView *view, std::vector<uint8_t> &outHeader)
{
	if (view->size() < 6)
		return false;

	ScopedFileView hdrView(view, 0, 6);
	if (hdrView.data() == NULL)
		return false;

	BitReader reader(hdrView.data(), 0, 48);
	reader.skipBits(32);
	uint16_t expiryDay = static_cast<uint16_t>(reader.readUint32(16));

	uint64_t nowMs = 0;
	SPI::getCurrentUtcTimeMs(&nowMs);
	uint32_t curDay = static_cast<uint32_t>(nowMs / 1000ULL) / 86400U;
	if (expiryDay != 0xFFFF && expiryDay < curDay)
		return false;

	outHeader.resize(6);
	memcpy(&outHeader[0], hdrView.data(), 6);
	return true;
}

/* 0x81014e3c */
bool TileFormatWPS3::init(SPI::FileView *view, const std::string &key)
{
	_key = key;
	std::vector<uint8_t> headerBytes;
	if (!readHeaderV3(view, headerBytes))
		return false;
	if (!verifySignatureV3(view, headerBytes, key))
		return false;
	return parseFooter(view);
}

/* 0x81014ec4 */
static bool searchSectionV3(uint64_t key,
                            SPI::FileView *view,
                            std::vector<TileSubheader> &subheaders,
                            const TilePrefixTable *prefixTable,
                            uint8_t keyBits,
                            uint8_t prefixShift,
                            double &outLat,
                            double &outLon,
                            std::vector<uint64_t> &outExtra,
                            std::vector<uint32_t> &outAttrs,
                            bool &outCorrupt)
{
	outCorrupt = false;
	if (prefixTable == NULL)
		return false;

	uint32_t prefix = static_cast<uint32_t>(shiftRight64(key, prefixShift));
	int32_t prefixIdx = prefixTable->find(prefix, view);
	if (prefixIdx == -1)
		return false;

	uint64_t mappedKey = replaceHighBits64(key, static_cast<uint32_t>(prefixIdx), prefixShift);
	for (size_t i = 0; i < subheaders.size(); ++i) {
		if (searchTile(mappedKey, view, subheaders[i], keyBits, outLat, outLon, outAttrs, outCorrupt)) {
			moveSubheaderToFront(subheaders, i);
			outExtra = subheaders[i].extraValues;
			return true;
		}
		if (outCorrupt)
			break;
	}
	return false;
}

/* 0x81014fd2 */
bool TileFormatWPS3::findAPInSection(const MAC &mac,
                                     SPI::FileView *view,
                                     std::vector<TileSubheader> &subheaders,
                                     double weightStep,
                                     APLocation &outLoc,
                                     std::vector<uint64_t> &outExtra)
{
	std::vector<uint32_t> attrs;
	double lat = 0.0;
	double lon = 0.0;
	bool corrupt = false;
	if (searchSectionV3(mac.toUint64(),
	                    view,
	                    subheaders,
	                    _apPrefixTable.get(),
	                    _apKeyBits,
	                    24,
	                    lat,
	                    lon,
	                    outExtra,
	                    attrs,
	                    corrupt)) {
		uint32_t range = attrs[0] + 18;
		double weight = weightStep;
		if (weightStep != 0.0)
			weight = (1.0 / 6.0) + static_cast<double>(attrs[1]) * weightStep;
		outLoc = APLocation(mac, lat, lon, range, weight);
		return true;
	}
	outLoc = APLocation();
	return !corrupt;
}

/* 0x810150dc */
bool TileFormatWPS3::findAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc)
{
	std::vector<uint64_t> extra;
	return findAPInSection(mac, view, _apSubheaders, _apWeightStep, outLoc, extra);
}

/* 0x81015126 */
bool TileFormatWPS3::findStaticAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc)
{
	std::vector<uint64_t> extra;
	return findAPInSection(mac, view, _staticApSubheaders, _staticApWeightStep, outLoc, extra);
}

/* 0x81015170 */
bool TileFormatWPS3::findVenueAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc, int32_t &outVenueId)
{
	std::vector<uint64_t> extra;
	if (!findAPInSection(mac, view, _venueApSubheaders, _venueApWeightStep, outLoc, extra))
		return false;

	uint64_t venueId = extra.empty() ? 0ULL : extra[0];
	outVenueId = static_cast<int32_t>(venueId);
	return fitsInInt32(static_cast<int64_t>(venueId));
}

/* 0x8101520c */
bool TileFormatWPS3::findCell(const CellId &cell, SPI::FileView *view, CellLocation &outLoc)
{
	std::vector<uint64_t> extra;
	std::vector<uint32_t> attrs;
	double lat = 0.0;
	double lon = 0.0;
	bool corrupt = false;
	if (searchSectionV3(cell.toUint64(),
	                    view,
	                    _cellSubheaders,
	                    _cellPrefixTable.get(),
	                    _cellKeyBits,
	                    32,
	                    lat,
	                    lon,
	                    extra,
	                    attrs,
	                    corrupt)) {
		outLoc = CellLocation(cell, lat, lon);
		return true;
	}
	outLoc = CellLocation();
	return !corrupt;
}

} /* namespace WPS */
