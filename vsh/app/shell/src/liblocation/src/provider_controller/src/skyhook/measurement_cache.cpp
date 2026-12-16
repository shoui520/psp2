#include "measurement_cache.h"

#include <algorithm>
#include <vector>

namespace WPS {

namespace {

typedef LRUCache<ScanData, Location, ExactScanMatcher>::Iterator LocCacheIter;
typedef LRUCache<ScanData, bool, ExactScanMatcher>::Iterator NoLocCacheIter;

struct CandidateEntry {
	LocCacheIter iter;
	size_t index;

	__attribute__((noinline)) CandidateEntry(LocCacheIter it, size_t idx)
		: iter(it)
		, index(idx)
	{
	}
	__attribute__((noinline)) CandidateEntry(const CandidateEntry &o)
		: iter(o.iter)
		, index(o.index)
	{
	}
};

} /* anonymous namespace */
} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::CandidateEntry)

namespace std {
template <>
inline __attribute__((always_inline)) list<WPS::CandidateEntry>::const_iterator
list<WPS::CandidateEntry>::begin() const
{
	return const_iterator(this->_Nextnode(this->_Myhead), this);
}

template <>
inline __attribute__((noinline))
_List_buy<WPS::CandidateEntry, allocator<WPS::CandidateEntry> >::_Nodeptr
_List_buy<WPS::CandidateEntry, allocator<WPS::CandidateEntry> >::_Buynode(
	_Nodeptr next, _Nodeptr prev, const WPS::CandidateEntry &val)
{
	_Nodeptr pnode = this->_Buyheadnode();
	if (next != 0) {
		this->_Nextnode(pnode) = next;
		this->_Prevnode(pnode) = prev;
	}
	if (pnode != 0)
		new (&this->_Myval(pnode)) skyhook_detail::PlacementSlot<WPS::CandidateEntry>(val);
	return pnode;
}

template <>
inline __attribute__((always_inline)) void
list<WPS::CandidateEntry>::_Insert(_Unchecked_const_iterator where, const WPS::CandidateEntry &val)
{
	_Nodeptr pnode = where._Mynode();
	_Nodeptr newnode = this->_Buynode(pnode, this->_Prevnode(pnode), val);
	this->_Incsize(1);
	this->_Prevnode(pnode) = newnode;
	this->_Nextnode(this->_Prevnode(newnode)) = newnode;
}
} /* namespace std */

namespace WPS {
namespace {

/* 0x8105a68c */
struct IsNotLacOnly {
	bool operator()(const Location &loc) const
	{
		return loc.nlac == 0 || loc.ncell != 0 || loc.nap != 0 || loc.nsat != 0;
	}
};

/* 0x8105b1ec */
struct IsLacOnly {
	bool operator()(const Location &loc) const
	{
		return loc.nlac != 0 && loc.ncell == 0 && loc.nap == 0 && loc.nsat == 0;
	}
};

/* 0x81058c7c */
bool cellsHaveCommonId(const std::vector<SPI::CellTower> &a,
	const std::vector<SPI::CellTower> &b)
{
	size_t i = 0;
	size_t j = 0;
	while (i < a.size() && j < b.size()) {
		int cmp = a[i].id.compare(b[j].id);
		if (cmp < 0) {
			++i;
		} else if (b[j].id.compare(a[i].id) < 0) {
			++j;
		} else {
			return true;
		}
	}
	return false;
}

/* 0x81058e3c */
bool cellsHaveCommonLac(const std::vector<SPI::CellTower> &a,
	const std::vector<SPI::CellTower> &b)
{
	size_t i = 0;
	size_t j = 0;
	while (i < a.size() && j < b.size()) {
		if (a[i].id.lac < b[j].id.lac) {
			++i;
		} else if (b[j].id.lac < a[i].id.lac) {
			++j;
		} else {
			return true;
		}
	}
	return false;
}

struct LacLess {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return a.id.lac < b.id.lac;
	}
};

} /* namespace */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((always_inline)) void
_Chunked_merge<WPS::SPI::CellTower *, WPS::SPI::CellTower *, int, WPS::LacLess>(
	WPS::SPI::CellTower *first, WPS::SPI::CellTower *last, WPS::SPI::CellTower *dest,
	int chunk, int count, WPS::LacLess pred)
{
	for (int pairChunk = chunk * 2; pairChunk <= count; count -= pairChunk) {
		WPS::SPI::CellTower *mid1 = first + chunk;
		WPS::SPI::CellTower *mid2 = mid1 + chunk;
		dest = _Merge(first, mid1, mid1, mid2, dest, pred);
		first = mid2;
	}
	if (count <= chunk)
		_Move(first, last, dest);
	else {
		WPS::SPI::CellTower *mid1 = first + chunk;
		_Merge(first, mid1, mid1, last, dest, pred);
	}
}
} /* namespace std */

namespace WPS {
namespace {

struct LacEqual {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return a.id.lac == b.id.lac;
	}
};

struct InvalidLac {
	bool operator()(const SPI::CellTower &cell) const
	{
		return (cell.id.type != 1 && cell.id.type != 2) || cell.id.lac == -1;
	}
};

} /* anonymous namespace */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline)) vector<WPS::SPI::CellTower>::iterator
remove_if<vector<WPS::SPI::CellTower>::iterator, WPS::InvalidLac>(
	vector<WPS::SPI::CellTower>::iterator first,
	vector<WPS::SPI::CellTower>::iterator last,
	WPS::InvalidLac pred)
{
	first = find_if(first, last, pred);
	if (first == last)
		return first;
	vector<WPS::SPI::CellTower>::iterator next = first;
	for (++next; next != last; ++next) {
		if (!pred(*next)) {
			*first = *next;
			++first;
		}
	}
	return first;
}
} /* namespace std */

namespace WPS {
namespace {

/* 0x81059910 */
__attribute__((noinline)) void removeInvalidLacCells(
	std::vector<SPI::CellTower> &cells, InvalidLac pred)
{
	cells.erase(std::remove_if(cells.begin(), cells.end(), pred), cells.end());
}

/* 0x8105a2b0 */
__attribute__((noinline)) void sortAndUniqueByLac(std::vector<SPI::CellTower> &cells)
{
	std::stable_sort(cells.begin(), cells.end(), LacLess());
	cells.erase(std::unique(cells.begin(), cells.end(), LacEqual()), cells.end());
}

/* 0x8105a328 */
bool scansShareLac(const ScanData &a, const ScanData &b)
{
	std::vector<SPI::CellTower> cellsA(a.cells);
	std::vector<SPI::CellTower> cellsB(b.cells);
	removeInvalidLacCells(cellsA, InvalidLac());
	removeInvalidLacCells(cellsB, InvalidLac());
	sortAndUniqueByLac(cellsA);
	sortAndUniqueByLac(cellsB);
	return cellsHaveCommonLac(cellsA, cellsB);
}

/* 0x81058b2c */
struct CompareByCellThenAp {
	bool operator()(const CandidateEntry &a, const CandidateEntry &b) const
	{
		if (a.iter->second.ncell != b.iter->second.ncell)
			return a.iter->second.ncell < b.iter->second.ncell;
		if (a.iter->second.nap != b.iter->second.nap)
			return a.iter->second.nap < b.iter->second.nap;
		return a.index > b.index;
	}
};

/* 0x81058bd4 */
struct CompareByApThenCell {
	bool operator()(const CandidateEntry &a, const CandidateEntry &b) const
	{
		if (a.iter->second.nap != b.iter->second.nap)
			return a.iter->second.nap < b.iter->second.nap;
		if (a.iter->second.ncell != b.iter->second.ncell)
			return a.iter->second.ncell < b.iter->second.ncell;
		return a.index > b.index;
	}
};

/* 0x81058cec */
struct CompareByCellPreferNoAp {
	bool operator()(const CandidateEntry &a, const CandidateEntry &b) const
	{
		if (a.iter->second.ncell != b.iter->second.ncell)
			return a.iter->second.ncell < b.iter->second.ncell;
		if (a.iter->second.nap != b.iter->second.nap)
			return a.iter->second.nap > b.iter->second.nap;
		return a.index > b.index;
	}
};

/* 0x81058d94 */
struct CompareByLacPreferNoAp {
	bool operator()(const CandidateEntry &a, const CandidateEntry &b) const
	{
		if (a.iter->second.nlac != b.iter->second.nlac)
			return a.iter->second.nlac < b.iter->second.nlac;
		if (a.iter->second.nap != b.iter->second.nap)
			return a.iter->second.nap > b.iter->second.nap;
		return a.index > b.index;
	}
};

/* 0x8105a494 */
LocCacheIter selectBestLacMatch(const std::list<CandidateEntry> &candidates)
{
	std::list<CandidateEntry>::const_iterator best =
		std::max_element(candidates.begin(), candidates.end(), CompareByLacPreferNoAp());
	if (best->iter->second.nap != 0 || best->iter->second.ncell != 0)
		return candidates.front().iter;
	return best->iter;
}

/* 0x8105a7cc */
LocCacheIter selectBestCellMatch(const std::list<CandidateEntry> &candidates)
{
	std::list<CandidateEntry>::const_iterator best =
		std::max_element(candidates.begin(), candidates.end(), CompareByCellPreferNoAp());
	if (best->iter->second.nap != 0) {
		best = std::max_element(candidates.begin(), candidates.end(), CompareByApThenCell());
		return best->iter;
	}
	return best->iter;
}

/* 0x8105ac54 */
LocCacheIter selectBestApMatch(const std::list<CandidateEntry> &candidates)
{
	std::list<CandidateEntry>::const_iterator best =
		std::max_element(candidates.begin(), candidates.end(), CompareByApThenCell());
	if (best->iter->second.nap >= 3 || best->iter->second.ncell != 0)
		return best->iter;
	best = std::max_element(candidates.begin(), candidates.end(), CompareByCellThenAp());
	return best->iter;
}

/* 0x8105a4f0 */
struct LacFinder {
	LocCacheIter operator()(LocCacheIter first, LocCacheIter last, const ScanData &key) const
	{
		std::list<CandidateEntry> matches;
		size_t idx = 0;
		for (LocCacheIter it = first; it != last; ++it, ++idx) {
			std::pair<ScanData, ScanData> scans = std::make_pair(key, it->first);
			if (scansShareLac(scans.first, scans.second))
				matches.push_back(CandidateEntry(it, idx));
		}
		if (matches.empty())
			return last;
		return selectBestLacMatch(matches);
	}
};

/* 0x8105a82c */
struct PartialCellFinder {
	LocCacheIter operator()(LocCacheIter first, LocCacheIter last, const ScanData &key) const
	{
		std::list<CandidateEntry> matches;
		size_t idx = 0;
		for (LocCacheIter it = first; it != last; ++it, ++idx) {
			std::pair<ScanData, ScanData> scans = std::make_pair(key, it->first);
			if (cellsHaveCommonId(scans.first.cells, scans.second.cells))
				matches.push_back(CandidateEntry(it, idx));
		}
		if (matches.empty())
			return last;
		return selectBestCellMatch(matches);
	}
};

/* 0x8105a9cc */
struct ExactCellsPred {
	__attribute__((noinline)) bool operator()(const std::pair<ScanData, ScanData> &scans) const
	{
		return cellSetEquals(scans.first.cells, scans.second.cells);
	}
};

/* 0x8105aa00 */
struct ExactCellFinder {
	LocCacheIter operator()(LocCacheIter first, LocCacheIter last, const ScanData &key) const
	{
		std::list<CandidateEntry> matches;
		size_t idx = 0;
		ExactCellsPred pred;
		for (LocCacheIter it = first; it != last; ++it, ++idx) {
			std::pair<ScanData, ScanData> scans = std::make_pair(key, it->first);
			if (pred(scans))
				matches.push_back(CandidateEntry(it, idx));
		}
		if (matches.empty())
			return last;
		return selectBestCellMatch(matches);
	}
};

/* 0x8105ab94 */
bool apOverlapExceeds(float threshold, const ScanData &a, const ScanData &b)
{
	float ratio = apSetJaccardSimilarity(a.aps, b.aps);
	return static_cast<double>(ratio) > static_cast<double>(threshold) - 0.001;
}

/* 0x8105acbc */
struct PartialApFinder {
	float threshold;

	explicit PartialApFinder(float t) : threshold(t) {}

	LocCacheIter operator()(LocCacheIter first, LocCacheIter last, const ScanData &key) const
	{
		std::list<CandidateEntry> matches;
		size_t idx = 0;
		for (LocCacheIter it = first; it != last; ++it, ++idx) {
			std::pair<ScanData, ScanData> scans = std::make_pair(key, it->first);
			if (apOverlapExceeds(threshold, scans.first, scans.second))
				matches.push_back(CandidateEntry(it, idx));
		}
		if (matches.empty())
			return last;
		return selectBestApMatch(matches);
	}
};

/* 0x8105ae50 */
__attribute__((noinline)) bool matchesApAndCell(float threshold,
	const std::pair<ScanData, ScanData> &scans)
{
	bool apOk = apOverlapExceeds(threshold, scans.first, scans.second);
	bool cellOk = cellsHaveCommonId(scans.first.cells, scans.second.cells);
	return apOk && cellOk;
}

/* 0x8105aea4 */
struct PartialApAndCellFinder {
	float threshold;

	explicit PartialApAndCellFinder(float t) : threshold(t) {}

	LocCacheIter operator()(LocCacheIter first, LocCacheIter last, const ScanData &key) const
	{
		std::list<CandidateEntry> matches;
		size_t idx = 0;
		for (LocCacheIter it = first; it != last; ++it, ++idx) {
			std::pair<ScanData, ScanData> scans = std::make_pair(key, it->first);
			if (matchesApAndCell(threshold, scans)) {
				matches.push_back(CandidateEntry(it, idx));
			}
		}
		if (matches.empty())
			return last;
		return selectBestApMatch(matches);
	}
};

/* 0x8105b0cc / 0x8105b2c8 */
template <typename Iter>
struct SubsetFinder {
	Iter operator()(Iter first, Iter last, const ScanData &key) const
	{
		for (Iter it = first; it != last; ++it) {
			if (apSetSubset(key.aps, it->first.aps)
				&& cellSetSubset(key.cells, it->first.cells)) {
				return it;
			}
		}
		return last;
	}
};

/* 0x8105b038 */
void inflateFuzzyFallbackHpe(Location &loc, const ScanData &scan)
{
	if (loc.nap > 0) {
		AP newest = getNewestAP(scan.aps);
		double inflated = loc.hpe + static_cast<double>(newest.timestamp - loc.timestamp) * 0.004;
		if (inflated > Config::instance->maxHPE)
			inflated = Config::instance->maxHPE;
		loc.hpe = static_cast<double>(static_cast<int>(inflated + 0.5));
	}
}

} /* namespace */

/* 0x810254b8 */
void MeasurementCache::add(const ScanData &scan, int code, const Location &location)
{
	SPI::MutexLock lock(_mutex);
	if (_logger.isDebugEnabled()) {
		_logger.debug("trying to add location to cache with scanned %zu-AP/%zu-cell",
			scan.aps.size(), scan.cells.size());
	}
	if (!scan.hasApOrCell()) {
		_logger.debug("not adding location to cache because the set of APs is empty");
		return;
	}
	if (code == 0) {
		_logger.debug("adding location to cache from remote async successful response");
		_locations.put(scan, location);
	} else if (code == 6) {
		_logger.debug("adding no-location to cache from remote async error response");
		_noLocations.put(scan, true);
	} else {
		_logger.debug("not adding location to cache because of error: %d", code);
	}
}

/* 0x810255b8 */
void MeasurementCache::updateCachedLocation(const ScanData &scan, const Location &location)
{
	Location updated(location);
	updateLocationTimestamp(updated, scan);
	Location *existing = _locations.findExact(scan, 0);
	if (existing != 0)
		*existing = updated;
	else
		_locations.insertFront(scan, updated);
}

/* 0x81025622 */
int MeasurementCache::exactLookup(const ScanData &scan, Location &outLocation)
{
	SPI::MutexLock lock(_mutex);
	_logger.debug("trying exact lookup...");
	if (!scan.hasApOrCell()) {
		_logger.debug("skipping lookup because no beacons scanned");
		return 3;
	}
	Location *found = _locations.findExact(scan, 0);
	if (found != 0) {
		_logger.debug("exact match found");
		outLocation = *found;
		Location copy;
		copy = outLocation;
		updateCachedLocation(scan, copy);
		updateLocationTimestamp(outLocation, scan);
		return 0;
	}
	if (_noLocations.findExact(scan, 0) != 0) {
		_logger.debug("no-location found");
		outLocation = Location();
		return 6;
	}
	return 99;
}

/* 0x81025738 */
bool MeasurementCache::lacLookup(const ScanData &scan, ScanData *outMatchedScan, Location &outLocation)
{
	Location *found = _locations.find(LacFinder(), scan, outMatchedScan);
	if (found != 0) {
		_logger.debug("lac match found");
		outLocation = *found;
		return true;
	}
	return false;
}

/* 0x81025794 */
bool MeasurementCache::partialCellLookup(const ScanData &scan, ScanData *outMatchedScan,
	Location &outLocation)
{
	LRUCache<ScanData, Location, ExactScanMatcher> filtered("", 60);
	_locations.filter(IsNotLacOnly(), filtered);
	Location *found = filtered.find(PartialCellFinder(), scan, outMatchedScan);
	if (found != 0) {
		_logger.debug("partial cell match found");
		outLocation = *found;
		return true;
	}
	return false;
}

/* 0x8102582c */
bool MeasurementCache::exactCellLookup(const ScanData &scan, ScanData *outMatchedScan,
	Location &outLocation)
{
	LRUCache<ScanData, Location, ExactScanMatcher> filtered("", 60);
	_locations.filter(IsNotLacOnly(), filtered);
	Location *found = filtered.find(ExactCellFinder(), scan, outMatchedScan);
	if (found != 0) {
		outLocation = *found;
		return true;
	}
	return false;
}

/* 0x810258b4 */
bool MeasurementCache::partialApLookup(const ScanData &scan, ScanData *outMatchedScan,
	Location &outLocation, float threshold)
{
	LRUCache<ScanData, Location, ExactScanMatcher> filtered("", 60);
	_locations.filter(IsNotLacOnly(), filtered);
	Location *found = filtered.find(PartialApFinder(threshold), scan, outMatchedScan);
	if (found != 0) {
		_logger.debug("partial AP match found");
		outLocation = *found;
		return true;
	}
	return false;
}

/* 0x81025960 */
bool MeasurementCache::partialLookup(const ScanData &scan, ScanData *outMatchedScan,
	Location &outLocation, float threshold)
{
	LRUCache<ScanData, Location, ExactScanMatcher> filtered("", 60);
	_locations.filter(IsNotLacOnly(), filtered);
	Location *found = filtered.find(PartialApAndCellFinder(threshold), scan, outMatchedScan);
	if (found != 0) {
		_logger.debug("partial match found");
		outLocation = *found;
		return true;
	}
	return false;
}

/* 0x81025a0c */
int MeasurementCache::search(const ScanData &scan, ScanData &outMatchedScan, Location &outLocation,
	float matchThreshold, float fuzzyFallbackThreshold)
{
	_logger.debug("searching...");
	int rc = exactLookup(scan, outLocation);
	if (rc != 99) {
		_logger.debug("using result from exact lookup");
		outMatchedScan = scan;
		return rc;
	}

	SPI::MutexLock lock(_mutex);
	size_t numAps = scan.aps.size();
	size_t numCells = scan.cells.size();

	if ((numAps != 0 && numCells != 0
			&& (_logger.debug("trying exact AP/partial cell lookup"),
				partialLookup(scan, &outMatchedScan, outLocation, 1.0f)))
		|| (numAps > 3 && numCells != 0
			&& (_logger.debug("trying partial lookup"),
				partialLookup(scan, &outMatchedScan, outLocation, matchThreshold)))
		|| (numAps != 0
			&& (_logger.debug("trying exact AP-only lookup"),
				partialApLookup(scan, &outMatchedScan, outLocation, 1.0f)))
		|| (numAps > 3
			&& (_logger.debug("trying partial AP-only lookup"),
				partialApLookup(scan, &outMatchedScan, outLocation, matchThreshold)))) {
		updateLocationTimestamp(outLocation, scan);
		return 0;
	}

	if (fuzzyFallbackThreshold > 0.0f) {
		_logger.debug("fuzzy ap fallback configured, looking for match");
		if (numAps != 0
			&& ((numCells != 0 && partialLookup(scan, &outMatchedScan, outLocation, fuzzyFallbackThreshold))
				|| partialApLookup(scan, &outMatchedScan, outLocation, fuzzyFallbackThreshold))) {
			inflateFuzzyFallbackHpe(outLocation, scan);
			updateLocationTimestamp(outLocation, scan);
			return 0;
		}
	}

	if (numCells != 0) {
		ScanData cellScan;
		Location cellLoc;
		_logger.debug("trying exact cell-only lookup");
		if (exactCellLookup(scan, &cellScan, cellLoc) && cellLoc.nap == 0) {
			outMatchedScan = cellScan;
			outLocation = cellLoc;
			updateLocationTimestamp(outLocation, scan);
			return 0;
		}

		_logger.debug("trying partial cell-only lookup");
		if (partialCellLookup(scan, &outMatchedScan, outLocation)) {
			if (outLocation.nap != 0) {
				_logger.debug("partial cell match on ap and cell location");
				outLocation.nap = 0;
				double minHpe = static_cast<double>(static_cast<unsigned int>(Config::instance->defaultCellHPE)) * 2.0;
				outLocation.hpe = std::max(minHpe, outLocation.hpe);
			} else {
				_logger.debug("partial cell match on a cell location");
				outLocation.hpe *= 2.0;
			}
			updateLocationTimestamp(outLocation, scan);
			return 0;
		}

		_logger.debug("trying lac look-up");
		if (lacLookup(scan, &outMatchedScan, outLocation)) {
			outLocation.nap = 0;
			outLocation.ncell = 0;
			double minLacHpe = static_cast<double>(static_cast<unsigned int>(Config::instance->defaultLacHPE));
			outLocation.hpe = std::max(minLacHpe, outLocation.hpe);
			updateLocationTimestamp(outLocation, scan);
			return 0;
		}
	}

	_logger.debug("search failed");
	return 99;
}

/* 0x81025dc2 */
int MeasurementCache::search(const ScanData &scan, ScanData &outMatchedScan, Location &outLocation)
{
	return search(scan, outMatchedScan, outLocation, 0.8f,
		static_cast<float>(Config::instance->fuzzyAPMatchFallbackProbability));
}

/* 0x81025dea */
bool MeasurementCache::isNoLocationSubset(const ScanData &scan)
{
	SPI::MutexLock lock(_mutex);
	return _noLocations.find(SubsetFinder<NoLocCacheIter>(), scan, 0) != 0;
}

/* 0x81025e3c */
bool MeasurementCache::shouldSendRemoteRequest(const ScanData &scan)
{
	if (isNoLocationSubset(scan))
		return false;
	LRUCache<ScanData, Location, ExactScanMatcher> lacOnly("", 60);
	_locations.filter(IsLacOnly(), lacOnly);
	return lacOnly.find(SubsetFinder<LocCacheIter>(), scan, 0) == 0;
}

} /* namespace WPS */
