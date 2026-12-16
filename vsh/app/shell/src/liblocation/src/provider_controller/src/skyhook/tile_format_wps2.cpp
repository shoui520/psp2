#include "tile_format.h"
#include "md4.h"

#include <cstring>

namespace WPS {

/* 0x81013e14 */
static bool parseSubheaderV2(BitReader &reader, uint32_t baseBitOffset, TileSubheader &out)
{
	uint32_t resExp = reader.readUint32(3);
	if (resExp == 0)
		return false;

	uint32_t resBits = resExp + 11;
	out.baseLat = reader.readInt32(static_cast<uint8_t>(ceilLog2(180) + resBits));
	out.baseLon = reader.readInt32(static_cast<uint8_t>(ceilLog2(360) + resBits));
	out.latBits = static_cast<uint8_t>(reader.readUint32(5));
	out.lonBits = static_cast<uint8_t>(reader.readUint32(5));
	if (out.latBits == 0 || out.lonBits == 0)
		return false;

	out.attrBitWidths.resize(2);
	out.attrBitWidths[0] = static_cast<uint8_t>(reader.readUint32(3));
	out.attrBitWidths[1] = static_cast<uint8_t>(reader.readUint32(3));
	reader.alignToByte();

	uint64_t varVal = 0;
	if (!reader.readVarUint64(varVal))
		return false;
	if (!reader.readVarUint64(varVal) || !fitsInInt32(static_cast<int64_t>(varVal)))
		return false;

	out.numBlocks = static_cast<uint32_t>(varVal);
	out.indexBitOffset = baseBitOffset + static_cast<uint32_t>(reader.bitOffset());
	out.totalDataBits = (out.numBlocks << 6) - 16;
	if (out.baseLat == 0 && out.baseLon == 0)
		return false;

	out.resolution = 1.0 / static_cast<double>(1ULL << resBits);
	return true;
}

/* 0x81013f48 */
static bool parseFooterV2(SPI::FileView *view, std::vector<TileSubheader> &outSubheaders)
{
	MappedBitReader countReader(view, (view->size() - 18) * 8, 16);
	if (!countReader.isValid())
		return false;

	uint32_t count = countReader.reader().readUint32(16);
	if (count == 0)
		return false;

	uint32_t tableBytes = count * 4;
	if (view->size() < tableBytes + 18)
		return false;

	MappedBitReader sizeTableReader(view, (view->size() - tableBytes - 18) * 8, count * 32);
	if (!sizeTableReader.isValid())
		return false;

	outSubheaders.resize(count);
	uint32_t bitOffset = 32;
	for (uint32_t i = 0; i < count; ++i) {
		MappedBitReader subReader(view, bitOffset, 200);
		if (!subReader.isValid() || !parseSubheaderV2(subReader.reader(), bitOffset, outSubheaders[i]))
			return false;
		bitOffset += sizeTableReader.reader().readUint32(32) * 8;
	}
	return true;
}

/* 0x8101408a */
static bool verifyMd4Mismatch(const std::string &input, const unsigned char *expected)
{
	MD4_CTX ctx;
	unsigned char digest[16];
	MD4Init(&ctx);
	MD4Update(&ctx, reinterpret_cast<const unsigned char *>(input.data()), input.size());
	MD4Final(digest, &ctx);
	return std::memcmp(expected, digest, 16) != 0;
}

/* 0x810140ea */
static bool verifySignatureV2(SPI::FileView *view, const std::string &magic, const std::string &key)
{
	if (view->size() < 20)
		return false;

	ScopedFileView sigView(view, view->size() - 16, 16);
	if (sigView.data() == NULL)
		return false;

	std::string combined = magic + key;
	return !verifyMd4Mismatch(combined, sigView.data());
}

/* 0x81014176 */
static bool readMagicV2(SPI::FileView *view, std::string &outMagic)
{
	if (view->size() < 4)
		return false;

	ScopedFileView magicView(view, 0, 4);
	if (magicView.data() == NULL)
		return false;

	outMagic.assign(reinterpret_cast<const char *>(magicView.data()), 4);
	return true;
}

/* 0x81047afc / 0x81047b30 */
TileFormatWPS2::~TileFormatWPS2()
{
}

/* 0x810141e2 */
bool TileFormatWPS2::init(SPI::FileView *view, const std::string &key)
{
	_key = key;
	std::string magic;
	if (!readMagicV2(view, magic))
		return false;
	if (!verifySignatureV2(view, magic, key))
		return false;
	return parseFooterV2(view, _apSubheaders);
}

/* 0x81014282 */
static void computeMd4(const std::string &input, unsigned char outDigest[16])
{
	MD4_CTX ctx;
	MD4Init(&ctx);
	MD4Update(&ctx, reinterpret_cast<const unsigned char *>(input.data()), input.size());
	MD4Final(outDigest, &ctx);
}

/* 0x810142cc */
static uint64_t packMac48(uint8_t digest0, uint8_t digest1, uint8_t digest2, uint8_t digest3,
                          uint8_t macByte1, uint8_t macByte0)
{
	uint32_t hi = (static_cast<uint32_t>(digest0) << 24) |
	              (static_cast<uint32_t>(digest1) << 16) |
	              (static_cast<uint32_t>(digest2) << 8) |
	              static_cast<uint32_t>(digest3);
	uint32_t lo = (static_cast<uint32_t>(macByte1) << 8) | static_cast<uint32_t>(macByte0);
	return (static_cast<uint64_t>(hi) << 16) | static_cast<uint64_t>(lo);
}

/* 0x81014302 */
uint64_t TileFormatWPS2::hashMac(const MAC &mac, int32_t baseLat, int32_t baseLon) const
{
	if (_key.empty())
		return mac.toUint64();

	std::string s;
	s.reserve(_key.size() + 24);
	s += mac.toString().substr(0, 8);
	s += SPI::ltoa(baseLat, 10);
	s += SPI::ltoa(baseLon, 10);
	s += _key;

	unsigned char digest[16];
	computeMd4(s, digest);
	const unsigned char *raw = mac.raw();
	return packMac48(digest[0], digest[1], digest[2], digest[3], raw[1], raw[0]);
}

/* 0x81014434 */
bool TileFormatWPS2::findAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc)
{
	for (size_t i = 0; i < _apSubheaders.size(); ++i) {
		const TileSubheader &sub = _apSubheaders[i];
		uint64_t key = hashMac(mac, sub.baseLat, sub.baseLon);
		double lat = 0.0;
		double lon = 0.0;
		std::vector<uint32_t> attrs;
		bool corrupt = false;
		uint8_t keyBits = 48;
		bool found = searchTile(key, view, sub, keyBits, lat, lon, attrs, corrupt);
		if (corrupt)
			return false;
		if (found) {
			uint32_t range = attrs[0] + 18;
			double step = 1.0 / ((SPI::pow(2.0, static_cast<double>(sub.attrBitWidths[1])) - 1.0) * 3.0);
			double weight = step;
			if (step != 0.0)
				weight = (1.0 / 6.0) + static_cast<double>(attrs[1]) * step;
			moveSubheaderToFront(_apSubheaders, i);
			outLoc = APLocation(mac, lat, lon, range, weight);
			return true;
		}
	}
	outLoc = APLocation();
	return true;
}

/* 0x810145a0 */
bool TileFormatWPS2::findStaticAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc)
{
	(void)mac;
	(void)view;
	outLoc = APLocation();
	return true;
}

/* 0x810145ea */
bool TileFormatWPS2::findVenueAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc, int32_t &outVenueId)
{
	(void)mac;
	(void)view;
	outLoc = APLocation();
	outVenueId = 0;
	return true;
}

/* 0x81014640 */
bool TileFormatWPS2::findCell(const CellId &cell, SPI::FileView *view, CellLocation &outLoc)
{
	(void)cell;
	(void)view;
	outLoc = CellLocation();
	return true;
}

} /* namespace WPS */
