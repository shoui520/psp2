#ifndef SKYHOOK_TILE_FORMAT_H
#define SKYHOOK_TILE_FORMAT_H

#include "tile_search.h"
#include "wps_spi.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdint.h>
#include <string>
#include <vector>

namespace WPS {

/* 0x810472b4 */
inline uint32_t ceilLog2(uint32_t n)
{
	if (n == 0)
		return 0;
	uint32_t v = (n - 1) >> 1;
	uint32_t bits = 1;
	while (v != 0) {
		v >>= 1;
		++bits;
	}
	return bits;
}

/* 0x8103ef04 */
inline bool memEqual(const void *a, const void *b, size_t n)
{
	return std::memcmp(a, b, n) == 0;
}

/* 0x81046d30 / 0x81046d48 */
class ScopedFileView {
public:
	ScopedFileView(SPI::FileView *view, size_t offset, size_t len)
		: _view(view)
		, _data(view->read(offset, len))
	{
	}

	~ScopedFileView()
	{
		if (_data != NULL) {
			_view->release(_data);
			_data = NULL;
		}
	}

	/* 0x81047dac */
	__attribute__((noinline)) unsigned char *data() const { return _data; }

private:
	ScopedFileView(const ScopedFileView &);
	ScopedFileView &operator=(const ScopedFileView &);

	SPI::FileView *_view;
	unsigned char *_data;
};

typedef SPI::CellId CellId;

struct CellLocation {
	CellId id;
	double lat;
	double lon;

	/* 0x81046318 */
	CellLocation() : id(), lat(0.0), lon(0.0) {}

	/* 0x81047ee8 */
	__attribute__((noinline)) CellLocation(const CellId &cellId, double latitude, double longitude)
		: id(cellId)
		, lat(latitude)
		, lon(longitude)
	{
	}

	/* 0x81046350 */
	__attribute__((noinline)) CellLocation(const CellLocation &other)
		: id(other.id)
		, lat(other.lat)
		, lon(other.lon)
	{
	}

	/* 0x81052e84 */
	std::string toString() const
	{
		char buf[128];
		SPI::snprintf(buf, sizeof(buf), "%s,%.15f,%.15f",
			id.toString().c_str(), lat, lon);
		return std::string(buf);
	}

	/* 0x81047a98 */
	CellLocation &operator=(const CellLocation &other)
	{
		if (this != &other) {
			id = other.id;
			lat = other.lat;
			lon = other.lon;
		}
		return *this;
	}
};

struct APLocation {
	MAC mac;
	double lat;
	double lon;
	uint32_t range;
	double weight;

	/* 0x81044580 */
	APLocation() : mac(), lat(0.0), lon(0.0), range(0), weight(0.0) {}

	/* 0x8104e94c */
	APLocation(const APLocation &o)
		: mac(o.mac), lat(o.lat), lon(o.lon), range(o.range), weight(o.weight) {}

	/* 0x810479ec */
	APLocation(const MAC &m, double latitude, double longitude, uint32_t rng, double w)
		: mac(m)
		, lat(latitude)
		, lon(longitude)
	{
		const uint32_t maxRng = 49;
		const uint32_t clampedHi = (rng > maxRng) ? maxRng : rng;
		range = (clampedHi > 18) ? clampedHi : 18;

		const double maxW = 0.5;
		const double minW = 1.0 / 6.0;
		const double clampedW = (w > maxW) ? maxW : w;
		weight = (clampedW > minW) ? clampedW : minW;
	}

	/* 0x81054578 */
	std::string toString() const
	{
		char buf[128];
		SPI::snprintf(buf, sizeof(buf), "%s,%.15f,%.15f,%u,%f",
			mac.toString().c_str(), lat, lon, range, weight);
		return std::string(buf);
	}

	/* 0x81054888 */
	__attribute__((noinline)) bool operator==(const APLocation &other) const
	{
		const double eps = 1e-6;
		if (!(mac == other.mac))
			return false;
		double dlat = lat - other.lat;
		if (!(dlat > -eps && dlat < eps))
			return false;
		double dlon = lon - other.lon;
		if (!(dlon > -eps && dlon < eps))
			return false;
		if (range != other.range)
			return false;
		double dw = weight - other.weight;
		return (dw > -eps && dw < eps);
	}

	/* 0x81044158 */
	APLocation &operator=(const APLocation &other)
	{
		if (this != &other) {
			mac = other.mac;
			lat = other.lat;
			lon = other.lon;
			range = other.range;
			weight = other.weight;
		}
		return *this;
	}
};

/* 0x81047994 */
inline void moveSubheaderToFront(std::vector<TileSubheader> &vec, size_t idx)
{
	if (idx != 0) {
		TileSubheader tmp = vec[idx];
		std::copy_backward(vec.begin(), vec.begin() + idx, vec.begin() + idx + 1);
		vec[0] = tmp;
	}
}

class TilePrefixTable {
public:
	/* 0x81047d1c */
	TilePrefixTable(uint8_t entryBits, BitReader &reader, uint32_t baseBitOffset)
		: _entryBits(entryBits)
	{
		uint8_t countBits = static_cast<uint8_t>((((entryBits >> 3) + ((entryBits & 7) != 0 ? 1 : 0)) & 0x1F) * 8);
		_entryCount = reader.readUint32(countBits);
		_bitOffset = baseBitOffset + static_cast<uint32_t>(reader.bitOffset());
		reader.skipBits(_entryCount * _entryBits);
		reader.alignToByte();
	}

	uint32_t entryCount() const { return _entryCount; }

	/* 0x81047db0 */
	int32_t find(uint32_t prefix, SPI::FileView *view) const
	{
		MappedBitReader mapped(view, _bitOffset, _entryCount * _entryBits);
		if (!mapped.isValid())
			return -1;

		uint32_t lo = 0;
		uint32_t hi = _entryCount;
		while (lo < hi) {
			uint32_t mid = lo + ((hi - lo) >> 1);
			mapped.reader().setBitOffset(mid * _entryBits);
			uint32_t cur = mapped.reader().readUint32(_entryBits);
			if (cur > prefix) {
				hi = mid;
			} else if (cur < prefix) {
				lo = mid + 1;
			} else {
				return static_cast<int32_t>(mid);
			}
		}
		return -1;
	}

private:
	uint8_t _entryBits;
	uint32_t _entryCount;
	uint32_t _bitOffset;
};

/* vtable 0x81081d3c */
class TileFormat {
public:
	virtual bool findAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc) = 0;
	virtual bool findStaticAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc) = 0;
	virtual bool findVenueAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc, int32_t &outVenueId) = 0;
	virtual bool findCell(const CellId &cell, SPI::FileView *view, CellLocation &outLoc) = 0;
	virtual ~TileFormat() {}
};

/* vtable 0x81081ee0, size 0x30 */
class TileFormatWPS2 : public TileFormat {
public:
	/* 0x81046d88 */
	TileFormatWPS2() {}
	/* 0x81047afc / 0x81047b30 */
	virtual ~TileFormatWPS2();

	/* 0x810141e2 */
	bool init(SPI::FileView *view, const std::string &key);

	/* 0x81014434 */
	virtual bool findAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc);
	/* 0x810145a0 */
	virtual bool findStaticAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc);
	/* 0x810145ea */
	virtual bool findVenueAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc, int32_t &outVenueId);
	/* 0x81014640 */
	virtual bool findCell(const CellId &cell, SPI::FileView *view, CellLocation &outLoc);

private:
	/* 0x81014302 */
	uint64_t hashMac(const MAC &mac, int32_t baseLat, int32_t baseLon) const;

	std::string _key;
	std::vector<TileSubheader> _apSubheaders;
};

/* vtable 0x81081f28, size 0x88 */
class TileFormatWPS3 : public TileFormat {
public:
	/* 0x81046db4 */
	TileFormatWPS3()
		: _apPrefixTable(NULL)
		, _cellPrefixTable(NULL)
		, _apWeightStep(0.0)
		, _staticApWeightStep(0.0)
		, _venueApWeightStep(0.0)
		, _apKeyBits(0)
		, _cellKeyBits(0)
	{
	}

	/* 0x81047f0c / 0x81047f64 */
	virtual ~TileFormatWPS3() {}

	/* 0x81014e3c */
	bool init(SPI::FileView *view, const std::string &key);

	/* 0x810150dc */
	virtual bool findAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc);
	/* 0x81015126 */
	virtual bool findStaticAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc);
	/* 0x81015170 */
	virtual bool findVenueAP(const MAC &mac, SPI::FileView *view, APLocation &outLoc, int32_t &outVenueId);
	/* 0x8101520c */
	virtual bool findCell(const CellId &cell, SPI::FileView *view, CellLocation &outLoc);

private:
	/* 0x81014994 */
	bool parseFooter(SPI::FileView *view);
	/* 0x81014fd2 */
	bool findAPInSection(const MAC &mac,
	                     SPI::FileView *view,
	                     std::vector<TileSubheader> &subheaders,
	                     double weightStep,
	                     APLocation &outLoc,
	                     std::vector<uint64_t> &outExtra);

	std::string _key;
	std::vector<TileSubheader> _apSubheaders;
	std::vector<TileSubheader> _staticApSubheaders;
	std::vector<TileSubheader> _venueApSubheaders;
	std::vector<TileSubheader> _cellSubheaders;
	std::auto_ptr<TilePrefixTable> _apPrefixTable;
	std::auto_ptr<TilePrefixTable> _cellPrefixTable;
	double _apWeightStep;
	double _staticApWeightStep;
	double _venueApWeightStep;
	uint8_t _apKeyBits;
	uint8_t _cellKeyBits;
};

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::APLocation)
SKYHOOK_INLINE_CONSTRUCT(WPS::APLocation)
SKYHOOK_ALWAYS_INLINE_ALLOC(WPS::CellLocation)
SKYHOOK_INLINE_ALLOC(WPS::TileSubheader)

namespace std {
template <>
inline __attribute__((noinline)) WPS::TileSubheader *
_Move<WPS::TileSubheader *, WPS::TileSubheader *>(
	WPS::TileSubheader *first, WPS::TileSubheader *last, WPS::TileSubheader *dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((noinline)) WPS::APLocation *
_Move<WPS::APLocation *, WPS::APLocation *>(
	WPS::APLocation *first, WPS::APLocation *last, WPS::APLocation *dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((noinline)) WPS::APLocation *
_Move_backward<WPS::APLocation *, WPS::APLocation *>(
	WPS::APLocation *first, WPS::APLocation *last, WPS::APLocation *dest)
{
	while (first != last)
		*--dest = *--last;
	return dest;
}
template <>
inline __attribute__((noinline))
_Vector_iterator<_Vector_val<_Simple_types<WPS::APLocation>, allocator<WPS::APLocation> > > &
_Vector_iterator<_Vector_val<_Simple_types<WPS::APLocation>, allocator<WPS::APLocation> > >::operator++()
{
	++this->_Ptr;
	return *this;
}
template <>
inline __attribute__((noinline)) void
vector<WPS::APLocation>::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<pair<WPS::SPI::CellTower, WPS::CellLocation> >::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<WPS::APLocation>::clear() _NOEXCEPT
{
	this->_Mylast = this->_Myfirst;
}

template <>
inline __attribute__((noinline)) void
vector<pair<WPS::SPI::CellTower, WPS::CellLocation> >::clear() _NOEXCEPT
{
	this->_Mylast = this->_Myfirst;
}

template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<WPS::APLocation> >(
	WPS::APLocation *, WPS::APLocation *,
	allocator<WPS::APLocation> &)
{
}

template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<pair<WPS::SPI::CellTower, WPS::CellLocation> > >(
	pair<WPS::SPI::CellTower, WPS::CellLocation> *,
	pair<WPS::SPI::CellTower, WPS::CellLocation> *,
	allocator<pair<WPS::SPI::CellTower, WPS::CellLocation> > &)
{
}
} /* namespace std */

#endif /* SKYHOOK_TILE_FORMAT_H */
