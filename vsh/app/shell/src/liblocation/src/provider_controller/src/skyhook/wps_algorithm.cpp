#include "wps_algorithm.h"

#include <algorithm>
#include <functional>

namespace std {
template <>
inline __attribute__((noinline)) const int &max<int>(const int &a, const int &b)
{
	return (a < b) ? b : a;
}
} /* namespace std */

namespace WPS {

namespace {

const double kDegToRad = 0.017453292519943295;
const double kRadToDeg = 57.29577951308232;

struct IsZeroOrInvalidSpeed {
	bool operator()(const Location *loc) const
	{
		return loc->speed == -1.0 || loc->speed == 0.0;
	}
};

struct CompareAPPower {
	bool operator()(const AP &a, const AP &b) const
	{
		return a.rssi < b.rssi;
	}
};

struct CompareAPTimestamp {
	bool operator()(const AP &a, const AP &b) const
	{
		return a.timestamp < b.timestamp;
	}
};

struct CompareAPLocationByMAC {
	bool operator()(const APLocation &a, const APLocation &b) const
	{
		return a.mac < b.mac;
	}
};

struct MatchAPByMAC {
	MAC mac;

	explicit MatchAPByMAC(const MAC &m)
		: mac(m)
	{
	}

	bool operator()(const AP &ap) const
	{
		return ap.mac == mac;
	}
};

/* 0x8105ce38 */
double bearingBetween(const Location &from, const Location &to)
{
	double lat1 = from.latitude * kDegToRad;
	double lat2 = to.latitude * kDegToRad;
	double dLon = to.longitude * kDegToRad - from.longitude * kDegToRad;
	double y = SPI::sin(dLon) * SPI::cos(lat1);
	double x = SPI::cos(lat2) * SPI::sin(lat1)
		- SPI::sin(lat2) * SPI::cos(lat1) * SPI::cos(dLon);
	if (y == 0.0 && x == 0.0)
		return y / x;
	return SPI::atan2(y, x) * kRadToDeg;
}

/* 0x8105d388 */
double speedBetween(const Location &a, const Location &b)
{
	double dt = static_cast<double>(static_cast<int>(a.timestamp - b.timestamp)) / 1000.0;
	if (dt == 0.0)
		return -1.0;
	return distance(a.latitude, a.longitude, b.latitude, b.longitude) / dt;
}

/* 0x8105d2b8 */
double medianRange(std::vector<double>::iterator first,
	std::vector<double>::iterator last)
{
	size_t n = static_cast<size_t>(last._Ptr - first._Ptr);
	std::vector<double>::iterator mid = first + (n - 1) / 2;
	std::nth_element(first, mid, last);
	if ((n & 1) != 0)
		return *mid;
	double lo = *mid;
	double hi = *std::min_element(mid + 1, last);
	return (lo + hi) * 0.5;
}

/* 0x8105d33c */
double medianValue(std::vector<double> &values, size_t start = 0, size_t end = 0)
{
	std::vector<double>::iterator first = values.begin() + start;
	std::vector<double>::iterator last = (end != 0) ? (values.begin() + end) : values.end();
	return medianRange(first, last);
}

/* 0x81027a9c */
double roughDistance(const APLocation &a, const APLocation &b)
{
	return SPI::fabs(a.lat - b.lat) + SPI::fabs(a.lon - b.lon);
}

/* 0x81027ad8 */
void filterByRoughDistance(std::vector<APLocation> &apLocs, double maxRoughDist)
{
	for (size_t i = 0; i < apLocs.size(); ++i) {
		bool hasNeighbor = false;
		for (size_t j = 0; j < apLocs.size(); ++j) {
			if (i != j && roughDistance(apLocs[i], apLocs[j]) < maxRoughDist) {
				hasNeighbor = true;
				break;
			}
		}
		if (!hasNeighbor) {
			apLocs.erase(apLocs.begin() + i);
			--i;
		}
	}
}

/* 0x8102838c */
bool macsDifferByMoreThanOneNibble(const MAC &a, const MAC &b)
{
	uint64_t diff = a.toUint64() ^ b.toUint64();
	unsigned int diffNibbles = 0;
	for (uint64_t mask = 0xFULL; mask != 0; mask <<= 4) {
		if ((diff & mask) != 0)
			++diffNibbles;
		if (diffNibbles > 1)
			return true;
	}
	return false;
}

/* 0x810285bc */
void intersectAPs(std::vector<AP> &aps, std::vector<APLocation> &apLocs)
{
	std::vector<AP> matchedAps;
	std::vector<APLocation> matchedLocs;
	matchedAps.reserve(apLocs.size());
	matchedLocs.reserve(apLocs.size());

	for (std::vector<APLocation>::const_iterator it = apLocs.begin();
		it != apLocs.end(); ++it) {
		std::vector<AP>::const_iterator found = std::find_if(
			aps.begin(), aps.end(), std::bind2nd(APHasMac(), it->mac));
		if (found != aps.end()) {
			matchedAps.push_back(*found);
			matchedLocs.push_back(*it);
		}
	}

	aps.swap(matchedAps);
	apLocs.swap(matchedLocs);
}

} /* namespace */

/* 0x81026de8 */
WPSAlgorithm::WPSAlgorithm(MotionDetector *motion, LocationHistory *history)
	: _logger("WPS.API.WPSAlgorithm")
	, _motion(motion)
	, _history(history)
{
}

/* 0x81026e08 */
bool WPSAlgorithm::collectSamples(size_t minSamples,
	size_t maxSamples,
	unsigned long minAge,
	unsigned long maxAge,
	const unsigned long &now,
	std::vector<const Location *> &samples) const
{
	_history->collectRecentSmoothed(maxAge, maxSamples - samples.size(), now, samples);
	if (samples.size() < minSamples) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("not enough samples (%zu vs %zu)",
				samples.size(), minSamples);
		}
		return false;
	}
	if ((now - samples.back()->timestamp) < minAge) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("the age of samples is too small (%lu vs %lu)",
				now - samples.back()->timestamp, minAge);
		}
		return false;
	}
	return true;
}

/* 0x81026eba */
double WPSAlgorithm::calculateBearing(const Location &loc, const unsigned long &now) const
{
	size_t minSamples = static_cast<size_t>(Config::instance->minBearingSamples);
	size_t maxSamples = static_cast<size_t>(Config::instance->maxBearingSamples);
	unsigned long maxAge = static_cast<unsigned long>(Config::instance->maxGapTime)
		+ static_cast<unsigned long>(maxSamples * 1000);

	std::vector<const Location *> samples;
	samples.reserve(maxSamples);
	if (!collectSamples(minSamples, maxSamples,
			static_cast<unsigned long>(minSamples * 1000 - 1000),
			maxAge, now, samples)) {
		return -1.0;
	}

	bool stationary = (!_motion->hasStationaryEstimate() || _motion->isStationary());
	std::vector<const Location *>::iterator checkEnd = samples.begin() + minSamples;
	if (stationary || std::find_if(samples.begin(), checkEnd, IsZeroOrInvalidSpeed()) != checkEnd) {
		return _history->lastRawLocation().bearing;
	}

	std::vector<double> bearings;
	bearings.reserve(samples.size());
	for (size_t i = 0; i < samples.size(); ++i) {
		double b = bearingBetween(loc, *samples[i]);
		if (!SPI::isinf(b) && !SPI::isnan(b))
			bearings.push_back(b);
	}
	if (bearings.empty())
		return -1.0;

	normalizeAngles(bearings, false);
	std::transform(bearings.begin(), bearings.end(), bearings.begin(),
		std::bind2nd(std::multiplies<double>(), kDegToRad));

	double var = computeVariance(bearings);
	size_t window;
	if (var > 2.8)
		window = 2;
	else if (var > 2.5)
		window = 3;
	else if (var > 2.3)
		window = 5;
	else
		window = 21;

	size_t count = std::min(window, bearings.size());
	double med = medianValue(bearings, 0, count);
	return wrapAngle(med * kRadToDeg, false);
}

/* 0x81027114 */
double WPSAlgorithm::calculateSpeed(const Location &loc, const unsigned long &now) const
{
	size_t minSamples = static_cast<size_t>(Config::instance->minVelocitySamples);
	size_t maxSamples = static_cast<size_t>(Config::instance->maxVelocitySamples);
	unsigned long maxAge = static_cast<unsigned long>(Config::instance->maxGapTime)
		+ static_cast<unsigned long>(maxSamples * 1000);

	std::vector<const Location *> samples;
	samples.reserve(maxSamples);

	Location current(loc);
	current.timestamp = now;
	samples.push_back(&current);

	if (!collectSamples(minSamples, maxSamples,
			static_cast<unsigned long>(minSamples * 1000 - 1000),
			maxAge, now, samples)) {
		return -1.0;
	}

	std::vector<double> speeds;
	speeds.reserve(samples.size() - 1);
	for (size_t i = 0; i < samples.size() - 1; ++i) {
		double s = speedBetween(*samples[i], *samples[i + 1]);
		if (s != -1.0)
			speeds.push_back(std::min(s, Config::instance->maxVelocity));
	}
	if (speeds.empty())
		return -1.0;

	double med = medianValue(speeds);
	double totalSpeed = speedBetween(*samples.front(), *samples.back());
	double avg = (totalSpeed + med) * 0.5 / Config::instance->velocityNormalizationFactor;
	return std::min(avg, Config::instance->maxVelocity);
}

/* 0x810272c6 */
double WPSAlgorithm::calculateHpe(const std::vector<AP> &aps,
	const std::vector<APLocation> &apLocs) const
{
	int maxRssi = std::max_element(aps.begin(), aps.end(), CompareAPPower())->rssi;
	size_t n = apLocs.size();

	std::vector<double> lats;
	std::vector<double> lons;
	std::vector<double> weights;
	lats.reserve(n);
	lons.reserve(n);
	weights.reserve(n);

	for (std::vector<APLocation>::const_iterator it = apLocs.begin();
		it != apLocs.end(); ++it) {
		lats.push_back(it->lat);
		lons.push_back(it->lon);
		weights.push_back(it->weight);
	}

	double minWeight = *std::min_element(weights.begin(), weights.end());
	double latVar = computeVariance(lats);
	double lonVar = computeVariance(lons);
	double totalVar = latVar + lonVar;

	double term1 = (SPI::pow(11.0, (minWeight - 0.16667) / 0.3334) - 4.7) * 0.5 / 3.15;
	double term2 = (SPI::sqrt(1.0 / static_cast<double>(n)) - 0.45) * 0.3 / 0.18;
	double term3 = (totalVar * 10000000.0 - 2.7) * 0.25 / 5.0;
	double term4 = static_cast<double>(-maxRssi - 75) * 0.2 / 7.0;

	double hpe = (term1 + term2 + term3 + term4) * 47.0 / 1.25 + 118.0;
	hpe = clampDouble(hpe, Config::instance->minHPE, Config::instance->maxHPE);
	return static_cast<double>(static_cast<int>(hpe + 0.5));
}

/* 0x8102757a */
double WPSAlgorithm::calculateWeight(const AP &ap, const APLocation &apLoc, bool oneShot) const
{
	if (oneShot)
		return SPI::pow(10.0, static_cast<double>(ap.rssi) / 40.0) / apLoc.weight;
	if (static_cast<double>(apLoc.range) > 18.0 && apLoc.weight <= 0.4)
		return 6.0;
	if (static_cast<double>(apLoc.range) == 18.0 && apLoc.weight == 0.5)
		return 0.4;
	return 1.0;
}

/* 0x8102761e */
void WPSAlgorithm::calculatePosition(const std::vector<AP> &aps,
	const std::vector<APLocation> &apLocs,
	const unsigned long &now,
	bool oneShot,
	Location &out) const
{
	size_t n = apLocs.size();
	std::vector<double> lats;
	std::vector<double> lons;
	std::vector<double> weights;
	lats.reserve(n);
	lons.reserve(n);
	weights.reserve(n);

	for (size_t i = 0; i < n; ++i) {
		lats.push_back(apLocs[i].lat);
		lons.push_back(apLocs[i].lon);
		weights.push_back(calculateWeight(aps[i], apLocs[i], oneShot));
	}

	out.latitude = weightedAverage(lats, weights);
	out.longitude = weightedAverage(lons, weights);
	out.nap = static_cast<uint16_t>(n);
	out.timestamp = getNewestAP(aps).timestamp;

	Location prev = _history->lastRawLocation(now,
		static_cast<unsigned long>(Config::instance->maxElapsedTime));
	if (prev.isValid() && static_cast<int>(prev.timestamp - out.timestamp) > 0)
		out.timestamp = prev.timestamp;
}

/* 0x8102779c */
void WPSAlgorithm::filterByAdaptiveDistance(const Location &center,
	double initialRadius,
	const unsigned long &now,
	std::vector<APLocation> &apLocs) const
{
	_logger.debug("filtering %zu aps with initial radius of %fm",
		apLocs.size(), initialRadius);

	std::vector<double> distances;
	distances.reserve(apLocs.size());
	for (std::vector<APLocation>::const_iterator it = apLocs.begin();
		it != apLocs.end(); ++it) {
		distances.push_back(distance(center.latitude, center.longitude, it->lat, it->lon));
	}

	double minDist = -1.0;
	double travelAllowance = static_cast<double>(now - center.timestamp) / 1000.0
		* Config::instance->apFilterDistancePerSecond;
	double radius = initialRadius;

	std::vector<APLocation> filtered;
	filtered.reserve(distances.size());

	int iter = 0;
	do {
		double maxDist = travelAllowance + radius;
		for (size_t i = 0; i < distances.size(); ++i) {
			if (distances[i] >= minDist && distances[i] < maxDist)
				filtered.push_back(apLocs[i]);
		}
		if (filtered.size() >= static_cast<size_t>(Config::instance->minNAP))
			break;
		if (filtered.size() == distances.size())
			break;
		++iter;
		radius *= 2.0;
		minDist = maxDist;
	} while (iter < 3);

	if (_logger.isDebugEnabled() && filtered.size() < apLocs.size()) {
		_logger.debug("filtered %zu of %zu aps by adaptive distance using %s as center",
			apLocs.size() - filtered.size(), apLocs.size(),
			center.toString().c_str());
	}

	apLocs.swap(filtered);
}

/* 0x810279e4 */
Location WPSAlgorithm::selectCenter(const Location &histLoc,
	const Location &injectedLoc,
	unsigned long maxAge,
	const unsigned long &now) const
{
	if (histLoc.isValid() && (now - histLoc.timestamp) <= maxAge) {
		_logger.debug("using local history as center");
		return histLoc;
	}
	if (injectedLoc.isValid() && (now - injectedLoc.timestamp) <= maxAge) {
		_logger.debug("using injected location as center");
		return injectedLoc;
	}
	return Location();
}

/* 0x81027bec */
Location WPSAlgorithm::cluster(const Location &injectedLoc,
	const unsigned long &now,
	bool oneShot,
	std::vector<APLocation> &apLocs) const
{
	double initialRadius = oneShot
		? Config::instance->oneShotAPFilterRadius
		: Config::instance->trackingAPFilterRadius;

	Location histLoc;
	Location lastRaw = _history->lastRawLocation();
	if (lastRaw.isHighConfidence()) {
		histLoc = _history->lastLocation();
		histLoc.timestamp = lastRaw.timestamp;
	}

	Location inj = injectedLoc.isHighConfidence() ? injectedLoc : Location();
	Location center = selectCenter(histLoc, inj,
		static_cast<unsigned long>(Config::instance->maxElapsedTime), now);

	if (center.isValid() && oneShot) {
		if (_logger.isDebugEnabled()) {
			_logger.debug("trying location from history as the center in one-shot mode: %s",
				center.toString().c_str());
		}
		std::vector<APLocation> candidate(apLocs);
		double radius = std::max(center.hpe * 0.5, initialRadius);
		filterByAdaptiveDistance(center, radius, now, candidate);

		int removed = static_cast<int>(apLocs.size()) - static_cast<int>(candidate.size());
		int threshold = std::min(static_cast<int>(apLocs.size()) / 2 + 1, 3);
		if (removed < threshold) {
			_logger.debug("using location from history as the center");
			apLocs = candidate;
			return center;
		}
		_logger.debug("the majority of aps were filtered out, proceeding to clustering");
		center.reset();
	}

	if (!center.isValid()) {
		size_t count = apLocs.size();
		if (count >= 3) {
			filterByRoughDistance(apLocs, 0.05);
			size_t remaining = apLocs.size();
			if (_logger.isDebugEnabled() && count > remaining) {
				_logger.debug("filtered %zu of %zu aps by rough distance",
					count - remaining, count);
			}
			if (remaining <= 1) {
				_logger.debug("no cluster found (3 aps or more all far apart)");
				return center;
			}

			std::vector<APLocation> highRange;
			highRange.reserve(apLocs.size());
			for (std::vector<APLocation>::const_iterator it = apLocs.begin();
				it != apLocs.end(); ++it) {
				if (it->range > 18)
					highRange.push_back(*it);
			}
			if (highRange.size() < 3)
				highRange = apLocs;

			if (_logger.isDebugEnabled())
				_logger.debug("considering %zu aps for median", highRange.size());

			std::vector<double> lats;
			std::vector<double> lons;
			lats.reserve(highRange.size());
			lons.reserve(highRange.size());
			for (std::vector<APLocation>::const_iterator it = highRange.begin();
				it != highRange.end(); ++it) {
				lats.push_back(it->lat);
				lons.push_back(it->lon);
			}

			center.latitude = medianValue(lats);
			center.longitude = medianValue(lons);
			center.timestamp = now;
			_logger.debug("using median in a cluster");
		} else if (count == 2) {
			if (distance(apLocs[0].lat, apLocs[0].lon,
					apLocs[1].lat, apLocs[1].lon) < initialRadius * 4.0) {
				_logger.debug("found a 2-ap cluster");
				return center;
			}
			center = selectCenter(histLoc, inj,
				static_cast<unsigned long>(Config::instance->maxElapsedTime * 2), now);
			if (!center.isValid()) {
				_logger.debug("no cluster found (2 aps far apart, no history)");
				apLocs.clear();
				return center;
			}
			_logger.debug("using history in a 2-ap cluster");
		} else {
			center = selectCenter(histLoc, inj,
				static_cast<unsigned long>(Config::instance->maxElapsedTime * 2), now);
			if (!center.isValid()) {
				_logger.debug("found a single ap cluster");
				return center;
			}
			_logger.debug("using history in a 1-ap cluster");
		}
	}

	filterByAdaptiveDistance(center, initialRadius, now, apLocs);
	if (apLocs.empty())
		_logger.debug("no cluster found");
	return center;
}

/* 0x8102817c */
void WPSAlgorithm::collapseVirtualAPs(std::vector<long> &groups,
	std::vector<APLocation> &apLocs) const
{
	for (int i = static_cast<int>(groups.size()) - 1; i >= 0; --i) {
		int groupIdx = groups[i];
		if (groupIdx != -1 && groupIdx != i) {
			const APLocation &leader = apLocs[groupIdx];
			unsigned int totalRange = leader.range;
			double minWeight = leader.weight;
			double sumLat = leader.lat * static_cast<double>(totalRange);
			double sumLon = leader.lon * static_cast<double>(totalRange);

			for (int j = i; j > groupIdx; --j) {
				if (groups[j] == groupIdx) {
					groups[j] = -1;
					const APLocation &member = apLocs[j];
					unsigned int memberRange = member.range;
					totalRange += memberRange;
					minWeight = std::min(minWeight, member.weight);
					sumLat += member.lat * static_cast<double>(memberRange);
					sumLon += member.lon * static_cast<double>(memberRange);
					if (_logger.isDebugEnabled()) {
						_logger.debug("collapsing virtual AP %s into group %s",
							member.mac.toString().c_str(),
							leader.mac.toString().c_str());
					}
				}
			}

			if (totalRange != 0) {
				sumLat /= static_cast<double>(totalRange);
				sumLon /= static_cast<double>(totalRange);
			}
			apLocs[groupIdx] = APLocation(leader.mac, sumLat, sumLon, totalRange, minWeight);
		}
	}

	size_t idx = 0;
	for (std::vector<APLocation>::iterator it = apLocs.begin(); it != apLocs.end(); ++idx) {
		if (groups[idx] == -1)
			it = apLocs.erase(it);
		else
			++it;
	}
}

/* 0x810283e8 */
void WPSAlgorithm::groupVirtualAPs(std::vector<APLocation> &apLocs) const
{
	std::vector<long> groups(apLocs.size());
	std::fill(groups.begin(), groups.end(), -1);
	std::sort(apLocs.begin(), apLocs.end(), CompareAPLocationByMAC());

	for (size_t i = 0; i < apLocs.size(); ++i) {
		if (groups[i] < 0)
			groups[i] = static_cast<int>(i);
		for (size_t j = i + 1; j < apLocs.size(); ++j) {
			if (!macsDifferByMoreThanOneNibble(apLocs[i].mac, apLocs[j].mac)) {
				if (distance(apLocs[i].lat, apLocs[i].lon,
						apLocs[j].lat, apLocs[j].lon)
						< Config::instance->maxVirtualAPDistance) {
					if (groups[i] != groups[j]) {
						if (groups[j] < 0) {
							groups[j] = groups[i];
						} else {
							int merged = std::min(static_cast<int>(groups[i]), static_cast<int>(groups[j]));
							int old = std::max<int>(static_cast<int>(groups[i]), static_cast<int>(groups[j]));
							std::replace(groups.begin(), groups.end(), old, merged);
						}
					}
				}
			}
		}
	}

	collapseVirtualAPs(groups, apLocs);
}

/* 0x81028690 */
int WPSAlgorithm::calculateLocation(const Location &injectedLoc,
	const std::vector<AP> &aps,
	const std::vector<APLocation> &apLocs,
	const unsigned long &now,
	bool oneShot,
	Location &out) const
{
	if (aps.empty()) {
		_logger.debug("no scanned aps to calculate location");
		return 3;
	}

	std::vector<APLocation> workingLocs(apLocs);
	groupVirtualAPs(workingLocs);
	if (workingLocs.empty()) {
		_logger.debug("no located aps to calculate location");
		return 6;
	}

	Location center = cluster(injectedLoc, now, oneShot, workingLocs);
	if (workingLocs.empty()) {
		_logger.debug("all aps removed during clustering");
		return 6;
	}

	std::vector<AP> workingAps(aps);
	intersectAPs(workingAps, workingLocs);

	calculatePosition(workingAps, workingLocs, now, oneShot, out);
	out.hpe = calculateHpe(workingAps, workingLocs);
	out.speed = calculateSpeed(out, now);
	out.bearing = calculateBearing(out, now);
	if (center.isValid())
		out.ncell = center.ncell;

	if (_logger.isDebugEnabled())
		_logger.debug("raw WPS location: %s", out.toString().c_str());

	return 0;
}

} /* namespace WPS */
