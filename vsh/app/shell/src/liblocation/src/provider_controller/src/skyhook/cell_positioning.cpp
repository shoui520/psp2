#include "cell_positioning.h"

#include <algorithm>
#include <functional>

namespace WPS {

namespace {

struct CellDistanceInfo {
	double lat;
	double lon;
	unsigned int dist;
};

} /* anonymous namespace */
} /* namespace WPS */
SKYHOOK_INLINE_ALLOC(WPS::CellDistanceInfo)
namespace WPS {
namespace {

struct CellDistanceLess {
	bool operator()(const CellDistanceInfo &a, const CellDistanceInfo &b) const
	{
		return a.dist < b.dist;
	}
};

struct CellHasId : std::binary_function<SPI::CellTower, CellId, bool> {
	bool operator()(const SPI::CellTower &tower, const CellId &target) const
	{
		return tower.id.compare(target) == 0;
	}
};

} /* namespace */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline))
binder2nd<WPS::CellHasId>::binder2nd(const WPS::CellHasId &fn, const WPS::CellId &val)
	: op(fn)
	, value(val)
{
}

template <>
inline __attribute__((noinline)) WPS::KnownCell &
WPS::KnownCell::operator=(const WPS::KnownCell &right)
{
	first = right.first;
	second = right.second;
	return *this;
}
} /* namespace std */

namespace WPS {
namespace {

/* 0x81052a50 */
unsigned int clampUint(unsigned int val, unsigned int lo, unsigned int hi)
{
	return std::max(lo, std::min(val, hi));
}

} /* namespace */

/* 0x8101d7d8 */
unsigned int CellPositioning::calculateHpe(const KnownCell &strongest,
	const std::vector<KnownCell> &allKnown,
	const std::vector<KnownCell> &cluster)
{
	unsigned int defaultHpe = static_cast<unsigned int>(Config::instance->defaultCellHPE);
	if (allKnown.size() == 1) {
		_logger.debug("one known cell only, using default %u", defaultHpe);
		return defaultHpe;
	}

	unsigned int maxDist = 0;
	unsigned int farCount = 0;
	unsigned int minDist = 0xFFFFFFFFu;
	bool allColocated = true;

	for (std::vector<KnownCell>::const_iterator it = cluster.begin();
		it != cluster.end(); ++it) {
		unsigned int d = static_cast<unsigned int>(
			distance(strongest.second.lat, strongest.second.lon,
				it->second.lat, it->second.lon));
		if (d > maxDist)
			maxDist = d;
		if (static_cast<double>(d) > Config::instance->cellColocationThreshold) {
			allColocated = false;
			if (static_cast<double>(d) > Config::instance->cellDistanceThreshold)
				++farCount;
		}
	}

	std::vector<CellDistanceInfo> ciList;
	ciList.reserve(allKnown.size());
	for (std::vector<KnownCell>::const_iterator it = allKnown.begin();
		it != allKnown.end(); ++it) {
		unsigned int d = static_cast<unsigned int>(
			distance(strongest.second.lat, strongest.second.lon,
				it->second.lat, it->second.lon));
		if (static_cast<double>(d) > Config::instance->cellColocationThreshold) {
			if (d < minDist)
				minDist = d;
			CellDistanceInfo info;
			info.lat = it->second.lat;
			info.lon = it->second.lon;
			info.dist = d;
			ciList.push_back(info);
		}
	}

	unsigned int cellRadiusMin = minDist / 2;
	if (ciList.empty()) {
		_logger.debug("ciList empty, using default %u", defaultHpe);
		return defaultHpe;
	}

	std::sort(ciList.begin(), ciList.end(), CellDistanceLess());

	size_t idx = 0;
	for (; idx < ciList.size() - 1 && idx < 2; ++idx) {
		double refLat = ciList[idx].lat;
		double refLon = ciList[idx].lon;
		size_t j = idx + 1;
		while (j < ciList.size() && ciList.size() > 3) {
			double d = distance(refLat, refLon, ciList[j].lat, ciList[j].lon);
			if (d < Config::instance->cellColocationThreshold)
				ciList.erase(ciList.begin() + j);
			else
				++j;
		}
	}

	unsigned int cellRadiusMax = ciList[idx].dist / 2;
	_logger.debug("maxDist = %u, cellRadiusMin = %u, cellRadiusMax = %u",
		maxDist, cellRadiusMin, cellRadiusMax);

	double hpe;
	if (allColocated) {
		_logger.debug("all cluster cells colocated");
		hpe = static_cast<double>(cellRadiusMin) * 0.75 + static_cast<double>(cellRadiusMax) * 1.5;
	} else {
		double factor = 0.2;
		if (farCount != 0) {
			_logger.debug("%u far cells", farCount);
			factor = 0.4;
		}
		hpe = static_cast<double>(maxDist) * factor + static_cast<double>(cellRadiusMax) * 1.5;
	}

	_logger.debug("cell HPE = %f", hpe);
	return clampUint(static_cast<unsigned int>(hpe),
		static_cast<unsigned int>(Config::instance->minCellHPE),
		static_cast<unsigned int>(Config::instance->maxCellHPE));
}

/* 0x8101db64 */
void CellPositioning::getLatestTimestamp(unsigned long &outTimestamp,
	const std::vector<KnownCell> &cells)
{
	std::vector<KnownCell>::const_iterator best = cells.begin();
	if (best != cells.end()) {
		for (std::vector<KnownCell>::const_iterator it = best + 1;
			it != cells.end(); ++it) {
			if (static_cast<long>(it->first.timestamp - best->first.timestamp) > 0)
				best = it;
		}
	}
	outTimestamp = best->first.timestamp;
}

/* 0x8101dbb0 */
Location CellPositioning::calculateCentroid(const std::vector<KnownCell> &cluster)
{
	double sumLat = 0.0;
	double sumLon = 0.0;
	for (std::vector<KnownCell>::const_iterator it = cluster.begin();
		it != cluster.end(); ++it) {
		sumLat += it->second.lat;
		sumLon += it->second.lon;
	}
	Location loc;
	size_t count = cluster.size();
	loc.ncell = static_cast<uint16_t>(count);
	loc.latitude = sumLat / static_cast<double>(count);
	loc.longitude = sumLon / static_cast<double>(count);
	return loc;
}

/* 0x8101dc24 */
void CellPositioning::filterCluster(const KnownCell &strongest,
	const std::vector<KnownCell> &allKnown,
	std::vector<KnownCell> &outCluster)
{
	if (allKnown.size() == 1) {
		_logger.debug("only one known cell, skipping clustering");
		outCluster = allKnown;
		return;
	}

	double threshold = -65.0;
	double strongestRssi = static_cast<double>(strongest.first.rssi);
	if (strongestRssi < -65.0)
		threshold = strongestRssi - 15.0;

	for (size_t i = 0; i < allKnown.size(); ++i) {
		if (static_cast<double>(allKnown[i].first.rssi) >= threshold) {
			outCluster.push_back(allKnown[i]);
		} else {
			double d = distance(strongest.second.lat, strongest.second.lon,
				allKnown[i].second.lat, allKnown[i].second.lon);
			if (d <= Config::instance->cellDistanceThreshold) {
				outCluster.push_back(allKnown[i]);
			} else if (_logger.isDebugEnabled()) {
				_logger.debug("filtering cell %s: %ddBm, %fm",
					allKnown[i].second.toString().c_str(),
					static_cast<int>(allKnown[i].first.rssi), d);
			}
		}
	}
}

/* 0x8101dd94 */
KnownCell CellPositioning::findStrongest(const std::vector<KnownCell> &cells)
{
	std::vector<KnownCell>::const_iterator best = cells.begin();
	if (best != cells.end()) {
		for (std::vector<KnownCell>::const_iterator it = best + 1;
			it != cells.end(); ++it) {
			if (best->first.rssi < it->first.rssi)
				best = it;
		}
	}
	return *best;
}

/* 0x8101ddf2 */
void CellPositioning::matchScannedCells(const std::vector<SPI::CellTower> &scanned,
	const std::vector<CellLocation> &known,
	std::vector<KnownCell> &outMatched)
{
	outMatched.reserve(known.size());
	for (std::vector<CellLocation>::const_iterator it = known.begin();
		it != known.end(); ++it) {
		std::vector<SPI::CellTower>::const_iterator found =
			std::find_if(scanned.begin(), scanned.end(), std::bind2nd(CellHasId(), it->id));
		if (found != scanned.end())
			outMatched.push_back(KnownCell(*found, *it));
	}
}

/* 0x8101dea4 */
int CellPositioning::determineLocation(const std::vector<AP> &scannedAPs,
	const APResults &locatedAPs,
	const std::vector<SPI::CellTower> &scannedCells,
	const std::vector<CellLocation> &locatedCells,
	const SPI::GPSData &gpsData,
	const std::vector<SPI::AccelerationSample> &accelSamples,
	bool trackingMode,
	const unsigned long &nowMs,
	Location &outLocation)
{
	(void)scannedAPs;
	(void)locatedAPs;
	(void)gpsData;
	(void)accelSamples;
	(void)trackingMode;
	(void)nowMs;

	if (scannedCells.empty())
		return 3;
	if (locatedCells.empty())
		return 6;

	std::vector<KnownCell> matched;
	matchScannedCells(scannedCells, locatedCells, matched);
	KnownCell strongest = findStrongest(matched);
	std::vector<KnownCell> cluster;
	filterCluster(strongest, matched, cluster);
	outLocation = calculateCentroid(cluster);
	getLatestTimestamp(outLocation.timestamp, cluster);
	outLocation.hpe = static_cast<double>(calculateHpe(strongest, matched, cluster));
	if (_logger.isDebugEnabled())
		_logger.debug("cell location: %s", outLocation.toString(0).c_str());
	return 0;
}

} /* namespace WPS */
