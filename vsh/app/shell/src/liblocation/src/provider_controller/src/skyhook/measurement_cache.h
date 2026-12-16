#ifndef SKYHOOK_MEASUREMENT_CACHE_H
#define SKYHOOK_MEASUREMENT_CACHE_H

#include "config.h"
#include "positioning_file_collection.h"
#include "xml_protocol.h"

#include <list>
#include <utility>

namespace WPS {

struct ExactScanMatcher {
	/* 0x81058eb8 */
	__attribute__((noinline)) bool operator()(const ScanData &a, const ScanData &b) const
	{
		return apSetEquals(a.aps, b.aps) && cellSetEquals(a.cells, b.cells);
	}
};

template <>
inline __attribute__((noinline)) LRUCache<ScanData, Location, ExactScanMatcher>::~LRUCache()
{
}

template <>
inline __attribute__((noinline)) Location &
LRUCache<ScanData, Location, ExactScanMatcher>::insertFront(const ScanData &key, const Location &value)
{
	const Entry entry = std::make_pair(key, value);
	pushFront(Entry(entry));
	return _entries.front().second;
}

template <>
inline __attribute__((noinline)) bool &
LRUCache<ScanData, bool, ExactScanMatcher>::insertFront(const ScanData &key, const bool &value)
{
	pushFront(Entry(std::make_pair(key, value)));
	return _entries.front().second;
}

/* size 0x34 */
class MeasurementCache {
public:
	/* 0x8104ccec */
	explicit MeasurementCache(size_t maxSize)
		: _logger("WPS.API.MeasurementCache")
		, _mutex(SPI::Mutex::newInstance())
		, _locations("WPS.API.MeasurementCache", maxSize)
		, _noLocations("WPS.API.MeasurementCache", maxSize)
	{
	}

	/* 0x81030fb4 */
	__attribute__((noinline)) ~MeasurementCache()
	{
		delete _mutex;
	}

	/* 0x810254b8 */
	void add(const ScanData &scan, int code, const Location &location);
	/* 0x81025622 */
	int exactLookup(const ScanData &scan, Location &outLocation);
	/* 0x81025a0c */
	int search(const ScanData &scan, ScanData &outMatchedScan, Location &outLocation,
		float matchThreshold, float fuzzyFallbackThreshold);
	/* 0x81025dc2 */
	int search(const ScanData &scan, ScanData &outMatchedScan, Location &outLocation);
	/* 0x81025e3c */
	bool shouldSendRemoteRequest(const ScanData &scan);

private:
	/* 0x810255b8 */
	void updateCachedLocation(const ScanData &scan, const Location &location);
	/* 0x81025738 */
	bool lacLookup(const ScanData &scan, ScanData *outMatchedScan, Location &outLocation);
	/* 0x81025794 */
	bool partialCellLookup(const ScanData &scan, ScanData *outMatchedScan, Location &outLocation);
	/* 0x8102582c */
	bool exactCellLookup(const ScanData &scan, ScanData *outMatchedScan, Location &outLocation);
	/* 0x810258b4 */
	bool partialApLookup(const ScanData &scan, ScanData *outMatchedScan, Location &outLocation,
		float threshold);
	/* 0x81025960 */
	bool partialLookup(const ScanData &scan, ScanData *outMatchedScan, Location &outLocation,
		float threshold);
	/* 0x81025dea */
	bool isNoLocationSubset(const ScanData &scan);

	Logger _logger;
	SPI::Mutex *_mutex;
	LRUCache<ScanData, Location, ExactScanMatcher> _locations;
	LRUCache<ScanData, bool, ExactScanMatcher> _noLocations;
};

} /* namespace WPS */

#endif /* SKYHOOK_MEASUREMENT_CACHE_H */
