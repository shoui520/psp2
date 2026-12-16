#include "gps_fix_filter.h"

#include <algorithm>

namespace std {
template <>
inline __attribute__((noinline))
vector<unsigned int, allocator<bool> >::vector(
	size_type count, const unsigned int &val, const allocator<bool> &al)
	: _Mybase(al)
{
	if (this->_Buy(count))
		this->_Mylast = this->_Ufill(this->_Myfirst, count, &val);
}
} /* namespace std */

namespace WPS {

namespace {

/* 0x810499d0 */
bool withinEpsilon(double a, double b, double eps)
{
	double diff = a - b;
	return (-eps < diff) && (diff < eps);
}

struct GPSFixApproxEqual {
	/* 0x810499f8 */
	bool operator()(const SPI::GPSFix &a, const SPI::GPSFix &b) const
	{
		if ((a.altitude != DBL_MAX) != (b.altitude != DBL_MAX))
			return false;
		if (a.altitude != DBL_MAX && !withinEpsilon(a.altitude, b.altitude, 1e-6))
			return false;
		if ((a.height != DBL_MAX) != (b.height != DBL_MAX))
			return false;
		if (a.height != DBL_MAX && !withinEpsilon(a.height, b.height, 1e-6))
			return false;
		return withinEpsilon(a.latitude, b.latitude, 1e-6) &&
			withinEpsilon(a.longitude, b.longitude, 1e-6) &&
			(int)a.vdop == (int)b.vdop &&
			a.numSatellites == b.numSatellites;
	}
};

/* 0x81049b98 */
template <typename Pred>
bool vectorsEqual(const std::vector<SPI::GPSFix> &a,
	const std::vector<SPI::GPSFix> &b, Pred pred)
{
	if (a.size() != b.size())
		return false;
	for (std::vector<SPI::GPSFix>::const_iterator itA = a.begin(), itB = b.begin();
		itA != a.end(); ++itA, ++itB) {
		if (!pred(*itA, *itB))
			return false;
	}
	return true;
}

/* 0x81049710, 0x810497bc */
template <typename T>
void markFixesForItems(const std::vector<T> &items,
	const std::vector<SPI::GPSFix> &fixes, std::vector<bool> &keep)
{
	for (typename std::vector<T>::const_iterator it = items.begin(); it != items.end(); ++it) {
		long bestDiff = 30000;
		int bestIdx = -1;
		for (size_t i = 0; i < fixes.size(); ++i) {
			long diff = (long)(it->timestamp - fixes[i].tickMs);
			if (diff < bestDiff && diff >= 0) {
				bestDiff = diff;
				bestIdx = (int)i;
			}
		}
		if (bestIdx >= 0)
			keep[(size_t)bestIdx] = true;
	}
}

struct APTimestampLess {
	bool operator()(const AP &a, const AP &b) const
	{
		return (long)(b.timestamp - a.timestamp) > 0;
	}
};

struct CellTimestampLess {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return (long)(b.timestamp - a.timestamp) > 0;
	}
};

/* 0x810498b8 */
SPI::CellTower newestCell(const std::vector<SPI::CellTower> &cells)
{
	return *std::max_element(cells.begin(), cells.end(), CellTimestampLess());
}

/* 0x8104991c */
const unsigned long &newerTick(const unsigned long &a, const unsigned long &b)
{
	if ((long)(a - b) < 0)
		return b;
	return a;
}

} /* anonymous namespace */

/* 0x81016980 */
void GPSFixFilter::addFix(const SPI::GPSFix &fix)
{
	if (fix.numSatellites < 3) {
		if (_logger.isDebugEnabled())
			_logger.debug("ignoring made-up fix from %lu", (unsigned long)(fix.timestampMs / 1000));
		return;
	}
	if (_fixes.empty() || _fixes.back().timestampMs < fix.timestampMs) {
		_fixes.push_back(fix);
		if (_logger.isDebugEnabled())
			_logger.debug("added new fix from %lu", (unsigned long)(fix.timestampMs / 1000));
	} else {
		if (_logger.isDebugEnabled())
			_logger.debug("ignoring old fix from %lu", (unsigned long)(fix.timestampMs / 1000));
	}
}

/* 0x81016a46 */
void GPSFixFilter::markClosestAfter(std::vector<bool> &keep, const unsigned long &refTick) const
{
	int bestIdx = -1;
	for (int i = (int)_fixes.size() - 1; i >= 0; --i) {
		long diff = (long)(_fixes[(size_t)i].tickMs - refTick);
		if (diff <= 0)
			break;
		if ((unsigned long)diff < 30000)
			bestIdx = i;
	}
	if (bestIdx >= 0)
		keep[(size_t)bestIdx] = true;
}

/* 0x81016adc */
void GPSFixFilter::filter(const ScanData &scan)
{
	if (scan.gpsData.fix.get() != NULL && scan.gpsData.fix->quality != 0)
		addFix(*scan.gpsData.fix);

	if (_fixes.empty()) {
		_logger.debug("no fixes to filter");
		return;
	}

	std::vector<bool> keep(_fixes.size(), false);
	if (scan.hasApOrCell()) {
		markFixesForItems(scan.aps, _fixes, keep);
		markFixesForItems(scan.cells, _fixes, keep);
		unsigned long fallbackTick = SPI::getTickCountMs();
		fallbackTick = _fixes.back().tickMs - 30000;
		const unsigned long *apTick = &fallbackTick;
		AP latestAp(MAC(), 0, 0);
		if (!scan.aps.empty()) {
			latestAp = getNewestAP(scan.aps);
			apTick = &latestAp.timestamp;
		}
		const unsigned long *cellTick = &fallbackTick;
		SPI::CellTower latestCell(SPI::CellId(), 0, 0, 0);
		if (!scan.cells.empty()) {
			latestCell = newestCell(scan.cells);
			cellTick = &latestCell.timestamp;
		}
		markClosestAfter(keep, newerTick(*apTick, *cellTick));
	}

	std::vector<bool>::iterator keepIt = keep.begin();
	for (std::vector<SPI::GPSFix>::iterator fixIt = _fixes.begin(); fixIt != _fixes.end(); ++keepIt) {
		if (*keepIt) {
			++fixIt;
		} else {
			if (_logger.isDebugEnabled())
				_logger.debug("filtering out fix from %lu", (unsigned long)(fixIt->timestampMs / 1000));
			fixIt = _fixes.erase(fixIt);
		}
	}
}

/* 0x81016c5c */
bool GPSFixFilter::equals(const GPSFixFilter &other) const
{
	return vectorsEqual(_fixes, other._fixes, GPSFixApproxEqual());
}

} /* namespace WPS */
