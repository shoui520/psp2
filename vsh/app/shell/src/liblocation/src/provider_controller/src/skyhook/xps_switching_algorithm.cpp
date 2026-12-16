#define SKYHOOK_NOINLINE_VECTOR_AP_DTOR 1
#include "xps_switching_algorithm.h"

#include <algorithm>
#include <cfloat>
#include <map>
#include <set>

namespace WPS {

namespace {

struct IsWifiLocation {
	bool operator()(const Location &loc) const
	{
		return loc.nap != 0;
	}
};

struct IsHighSatGpsLocation {
	bool operator()(const Location &loc) const
	{
		return static_cast<unsigned int>(loc.nsat) >
			static_cast<unsigned int>(Config::instance->gpsSatThreshold);
	}
};

struct CompareAPRssi {
	bool operator()(const AP &a, const AP &b) const
	{
		return a.rssi < b.rssi;
	}
};

struct APLocationHasMac : std::binary_function<APLocation, MAC, bool> {
	bool operator()(const APLocation &loc, const MAC &target) const
	{
		return loc.mac == target;
	}
};

struct MatchAPMac {
	MAC target;
	explicit MatchAPMac(const MAC &m) : target(m) {}
	bool operator()(const AP &ap) const
	{
		return ap.mac == target;
	}
};

/* 0x8101e05e */
__attribute__((noinline)) bool isRecentValidLocation(const Location &loc, const unsigned long &now)
{
	return (loc.latitude != 0.0 || loc.longitude != 0.0) &&
		(now - loc.timestamp) <= static_cast<unsigned long>(Config::instance->smoothingThreshold);
}

/* 0x8101e366 */
bool isStrongWpsLocation(const Location &wpsLoc, unsigned int numScannedAPs)
{
	return wpsLoc.hpe < 75.0 && numScannedAPs > 12;
}

/* 0x8101f98a */
bool isHighQualityInjected(const Location &loc, const unsigned long &now)
{
	return (static_cast<unsigned int>(loc.nap) + static_cast<unsigned int>(loc.nsat)) >= 2 &&
		(static_cast<unsigned int>(loc.nap) + static_cast<unsigned int>(loc.nsat) +
			static_cast<unsigned int>(loc.ncell)) >= 3 &&
		isRecentValidLocation(loc, now);
}

/* 0x8101ee68 */
void filterKnownAPs(const std::vector<AP> &aps, const APResults &results,
	std::vector<AP> &outKnown)
{
	std::set<MAC> knownMacs;
	results.collectMacs(knownMacs);
	for (size_t i = 0; i < aps.size(); ++i) {
		if (knownMacs.find(aps[i].mac) != knownMacs.end())
			outKnown.push_back(aps[i]);
	}
}

/* 0x8101ef00 */
std::pair<int32_t, int16_t> findStrongestVenue(const std::vector<AP> &aps,
	const std::map<int32_t, std::vector<APLocation> > &venueAPs)
{
	std::map<MAC, int16_t> rssiByMac;
	for (size_t i = 0; i < aps.size(); ++i)
		rssiByMac[aps[i].mac] = aps[i].rssi;

	int32_t bestVenue = -1;
	int16_t bestRssi = -255;
	for (std::map<int32_t, std::vector<APLocation> >::const_iterator vit = venueAPs.begin();
		vit != venueAPs.end(); ++vit) {
		for (std::vector<APLocation>::const_iterator it = vit->second.begin();
			it != vit->second.end(); ++it) {
			int16_t rssi = rssiByMac[it->mac];
			if (rssi > bestRssi) {
				bestRssi = rssi;
				bestVenue = vit->first;
			}
		}
	}
	return std::make_pair(bestVenue, bestRssi);
}

/* 0x810545f0 */
__attribute__((noinline)) std::string formatAPLocationRange(
	std::vector<APLocation>::const_iterator first,
	std::vector<APLocation>::const_iterator last)
{
	std::string out;
	for (std::vector<APLocation>::const_iterator it = first; it != last; ++it) {
		if (!out.empty())
			out += ", ";
		out += it->toString();
	}
	return out;
}

/* 0x81054684 */
__attribute__((noinline)) std::string formatAPLocations(const std::vector<APLocation> &locs)
{
	return formatAPLocationRange(locs.begin(), locs.end());
}

/* 0x8101f236 */
void filterAPLocationsByScanned(const std::vector<AP> &aps,
	std::vector<APLocation> &apLocs)
{
	if (apLocs.empty())
		return;
	if (aps.empty()) {
		apLocs.clear();
		return;
	}
	std::vector<APLocation> filtered;
	filtered.reserve(apLocs.size());
	for (std::vector<APLocation>::const_iterator it = apLocs.begin();
		it != apLocs.end(); ++it) {
		if (std::find_if(aps.begin(), aps.end(), std::bind2nd(APHasMac(), it->mac)) != aps.end())
			filtered.push_back(*it);
	}
	apLocs = filtered;
}

/* 0x8101f2e8 */
void filterAPResultsByScanned(const std::vector<AP> &aps, APResults &results)
{
	filterAPLocationsByScanned(aps, results.normalAPs);
	for (std::map<int32_t, std::vector<APLocation> >::iterator it = results.venueAPs.begin();
		it != results.venueAPs.end(); ++it) {
		filterAPLocationsByScanned(aps, it->second);
	}
}

/* 0x8101f334 */
void convertGpsFixToLocation(const SPI::GPSFix &fix, Location &loc)
{
	loc.latitude = fix.latitude;
	loc.longitude = fix.longitude;
	if (fix.altitude == DBL_MAX) {
		loc.hasAltitude = 0;
	} else {
		loc.altitude = fix.altitude;
		loc.hasAltitude = 1;
	}
	loc.nsat = static_cast<uint16_t>(fix.numSatellites);
	if (fix.numSatellites == 0 && fix.vdop != 0.0f && fix.hdop == 0.0f)
		loc.ncell = 1;
	if (fix.vdop != 0.0f) {
		loc.hpe = static_cast<double>(fix.vdop);
	} else if (fix.hdop != 0.0f) {
		float scale = static_cast<float>(Config::instance->hdopToHpe);
		loc.hpe = static_cast<double>(fix.hdop * scale);
	} else {
		loc.hpe = Config::instance->untrustworthyGpsHpeFloor;
	}
	if (fix.speed != DBL_MAX)
		loc.speed = fix.speed;
	if (fix.bearing != DBL_MAX)
		loc.bearing = fix.bearing;
	loc.timestamp = fix.tickMs;
}

} /* namespace */

/* 0x8101dfb0 */
XPSSwitchingAlgorithm::XPSSwitchingAlgorithm(PowerPolicy *powerPolicy)
	: _logger("WPS.API.XPSSwitchingAlgorithm")
	, _injectedLocation()
	, _motion()
	, _locationHistory(static_cast<unsigned long>(Config::instance->locationHistoryThreshold))
	, _gpsHistory(static_cast<unsigned long>(Config::instance->gpsHistoryThreshold))
	, _smoother(&_motion, &_locationHistory)
	, _stationarySmoothing()
	, _wpsAlgorithm(&_motion, &_locationHistory)
	, _lastGoodGpsTime(kInvalidTimestamp)
	, _powerPolicy(powerPolicy)
{
	_logger.info("$Rev: 11402 $");
}

/* 0x8101e0a2 */
void XPSSwitchingAlgorithm::injectLocationToHistory(const unsigned long &now,
	const Location &loc)
{
	if (!isRecentValidLocation(_injectedLocation, now))
		return;
	Location recent = _locationHistory.lastRawLocation(now,
		static_cast<unsigned long>(Config::instance->maxElapsedTime));
	if (recent.isValid())
		return;
	if (_logger.isDebugEnabled()) {
		_logger.debug("injecting location to history: %s",
			_injectedLocation.toString(NULL).c_str());
	}
	Location copy(_injectedLocation);
	if (static_cast<long>(copy.timestamp - loc.timestamp) > 0)
		copy.timestamp = loc.timestamp;
	_locationHistory.add(copy, copy, now);
}

/* 0x8101e192 */
int XPSSwitchingAlgorithm::reportXPS(const Location &wpsLoc, const Location &gpsLoc,
	bool trackingMode, const unsigned long &now, Location &out)
{
	_logger.info("reporting block 3");
	Location blended(gpsLoc);
	blended.nap = wpsLoc.nap;
	blended.latitude = (wpsLoc.latitude + gpsLoc.latitude) * 0.5;
	blended.longitude = (wpsLoc.longitude + gpsLoc.longitude) * 0.5;
	blended.hpe = std::min(wpsLoc.hpe, gpsLoc.hpe);
	if (static_cast<long>(wpsLoc.timestamp - blended.timestamp) > 0)
		blended.timestamp = wpsLoc.timestamp;

	if (trackingMode)
		injectLocationToHistory(now, blended);

	Location recent = _locationHistory.lastRawLocation(now,
		static_cast<unsigned long>(Config::instance->smoothingThreshold));
	bool jumped = false;
	if (recent.isValid()) {
		Location last = _locationHistory.lastLocation();
		double dist = distance(blended.latitude, blended.longitude,
			last.latitude, last.longitude);
		jumped = (dist >= Config::instance->smoothingJumpThreshold);
	}
	if (jumped) {
		_logger.debug("clearing location history since XPS location jumped");
		_locationHistory.clear();
	}

	out = blended;
	_smoother.smoothPosition(blended, out, now);
	if (_logger.isDebugEnabled()) {
		_logger.debug("smoothed XPS location: %s", out.toString(NULL).c_str());
	}
	if (trackingMode)
		_locationHistory.add(blended, out, now);
	return 0;
}

/* 0x8101e392 */
int XPSSwitchingAlgorithm::reportWPS(const Location &wpsLoc, const Location &gpsLoc,
	unsigned int numScannedAPs, bool trackingMode,
	const unsigned long &now, Location &out)
{
	_logger.info("reporting block 2");
	if (trackingMode)
		injectLocationToHistory(now, wpsLoc);

	Location recent = _locationHistory.lastRawLocation(now,
		static_cast<unsigned long>(Config::instance->smoothingThreshold));
	if (recent.isValid()) {
		Location last = _locationHistory.lastLocation();
		double dist = distance(wpsLoc.latitude, wpsLoc.longitude,
			last.latitude, last.longitude);
		if (dist >= Config::instance->smoothingJumpThreshold ||
			(dist >= Config::instance->wpsJumpThreshold &&
				isStrongWpsLocation(wpsLoc, numScannedAPs))) {
			_logger.debug("clearing location history since WPS location jumped");
			_locationHistory.clear();
		}
	}

	out = wpsLoc;
	_smoother.smoothPosition(wpsLoc, out, now);
	if (gpsLoc.hasAltitude == 1) {
		out.hasAltitude = 1;
		out.altitude = gpsLoc.altitude;
	}
	if (gpsLoc.bearing != -1.0) {
		out.bearing = gpsLoc.bearing;
	} else if (wpsLoc.bearing != -1.0) {
		_smoother.smoothBearing(wpsLoc, out, now);
	}
	if (gpsLoc.speed != -1.0) {
		out.speed = gpsLoc.speed;
	} else {
		_smoother.smoothSpeed(wpsLoc, out);
	}
	if (gpsLoc.hasAltitude == 1 || gpsLoc.bearing != -1.0 || gpsLoc.speed != -1.0)
		out.nsat = gpsLoc.nsat;

	if (_logger.isDebugEnabled()) {
		_logger.debug("smoothed WPS location: %s", out.toString(NULL).c_str());
	}
	if (trackingMode)
		_locationHistory.add(wpsLoc, out, now);
	return 0;
}

/* 0x8101e5c0 */
void XPSSwitchingAlgorithm::adjustUntrustworthyGpsHpe(Location &gpsLoc) const
{
	if (_powerPolicy->trackingPeriod <=
			static_cast<unsigned long>(Config::instance->maxTrackingPeriod) &&
		_powerPolicy->trackingState->wifiPeriod(1000) != 0) {
		double floorHpe = Config::instance->untrustworthyGpsHpeFloor;
		if (gpsLoc.hpe < floorHpe) {
			_logger.debug("adjusting HPE of GPS since it is not trustworthy");
			gpsLoc.hpe = floorHpe;
		}
	}
}

/* 0x8101e628 */
int XPSSwitchingAlgorithm::reportSmoothedGPS(const Location &gpsLoc, bool trackingMode,
	const unsigned long &now, Location &out)
{
	_logger.info("reporting block 4");
	if (trackingMode)
		injectLocationToHistory(now, gpsLoc);

	Location recent = _locationHistory.lastRawLocation(now,
		static_cast<unsigned long>(Config::instance->smoothingThreshold));
	if (recent.isValid()) {
		Location last = _locationHistory.lastLocation();
		double dist = distance(gpsLoc.latitude, gpsLoc.longitude,
			last.latitude, last.longitude);
		bool jumped = (dist >= Config::instance->smoothingJumpThreshold);
		if (!jumped && dist >= Config::instance->gpsJumpThreshold) {
			Location prev = _locationHistory.lastLocation();
			if (!isGpsOnlyLocation(prev))
				jumped = true;
		}
		if (jumped) {
			_logger.debug("clearing location history since GPS location jumped");
			_locationHistory.clear();
		}
	}

	out = gpsLoc;
	adjustUntrustworthyGpsHpe(out);
	if (_locationHistory.rawQueue().findRecent(
			static_cast<unsigned long>(Config::instance->smoothingThreshold),
			now, IsWifiLocation()) != NULL) {
		_smoother.smoothPosition(gpsLoc, out, now);
		if (_logger.isDebugEnabled()) {
			_logger.debug("smoothed GPS location: %s", out.toString(NULL).c_str());
		}
	} else {
		if (_logger.isDebugEnabled()) {
			_logger.debug("pure GPS location: %s", out.toString(NULL).c_str());
		}
		if (_logger.isDebugEnabled()) {
			Location prev = _locationHistory.lastLocation();
			if (prev.isValid() && prev.extrapolated)
				_logger.debug("stopping smoothing of gps");
		}
	}
	if (trackingMode)
		_locationHistory.add(gpsLoc, out, now);
	return 0;
}

/* 0x8101e86e */
void XPSSwitchingAlgorithm::clearHistoryIfExtrapolated()
{
	Location last = _locationHistory.lastLocation();
	if ((last.latitude != 0.0 || last.longitude != 0.0) && last.extrapolated) {
		_logger.debug("clearing location history");
		_locationHistory.clear();
	}
}

/* 0x8101e8f8 */
int XPSSwitchingAlgorithm::reportRawGPS(const Location &gpsLoc, bool trackingMode,
	const unsigned long &now, Location &out)
{
	_logger.info("reporting block 1");
	out = gpsLoc;
	adjustUntrustworthyGpsHpe(out);
	if (_logger.isDebugEnabled()) {
		_logger.debug("pure GPS location: %s", out.toString(NULL).c_str());
	}
	clearHistoryIfExtrapolated();
	if (trackingMode)
		_locationHistory.add(gpsLoc, out, now);
	return 0;
}

/* 0x8101e9a8 */
int XPSSwitchingAlgorithm::reportLocation(Decision decision, unsigned int numScannedAPs,
	int wpsReturnCode, const Location &wpsLoc, const Location &gpsLoc,
	bool trackingMode, const unsigned long &now, Location &out)
{
	switch (decision) {
	case DECISION_RAW_GPS:
		_logger.info("decided to use raw GPS");
		return reportRawGPS(gpsLoc, trackingMode, now, out);
	case DECISION_SMOOTHED_GPS:
		_logger.info("decided to use smoothed GPS");
		return reportSmoothedGPS(gpsLoc, trackingMode, now, out);
	case DECISION_WPS:
		_logger.info("decided to use WPS");
		return reportWPS(wpsLoc, gpsLoc, numScannedAPs, trackingMode, now, out);
	case DECISION_XPS:
		_logger.info("decided to use XPS");
		return reportXPS(wpsLoc, gpsLoc, trackingMode, now, out);
	case DECISION_NONE:
		return wpsReturnCode;
	default:
		return 99;
	}
}

/* 0x8101ea5c */
bool XPSSwitchingAlgorithm::isGpsFarFromWps(const unsigned long &now,
	const Location &wpsLoc, const Location &gpsLoc) const
{
	bool goodGps = (gpsLoc.latitude != 0.0 || gpsLoc.longitude != 0.0) && gpsLoc.nsat >= 4;
	if (!goodGps && (now - _lastGoodGpsTime) >= 20000)
		return false;
	return distance(wpsLoc.latitude, wpsLoc.longitude,
		gpsLoc.latitude, gpsLoc.longitude) >= Config::instance->gpsJumpThreshold;
}

/* 0x8101eace */
Location XPSSwitchingAlgorithm::lastWifiLocation(unsigned long maxAge,
	const unsigned long &now) const
{
	const Location *found = _locationHistory.smoothedQueue().findRecent(
		maxAge, now, IsWifiLocation());
	if (found != NULL)
		return Location(*found);
	return Location();
}

/* 0x8101eb48 */
XPSSwitchingAlgorithm::Decision XPSSwitchingAlgorithm::decideLocation(
	unsigned int numScannedAPs, const Location &wpsLoc, const Location &gpsLoc,
	const unsigned long &now) const
{
	Location lastRaw = _locationHistory.lastRawLocation();
	if (!gpsLoc.isValid() ||
		(lastRaw.isValid() && static_cast<long>(lastRaw.timestamp - gpsLoc.timestamp) > 0)) {
		return wpsLoc.isValid() ? DECISION_WPS : DECISION_NONE;
	}
	if (isCellOnlyLocation(gpsLoc)) {
		return wpsLoc.isValid() ? DECISION_WPS : DECISION_RAW_GPS;
	}
	if (static_cast<unsigned int>(gpsLoc.nsat) >
		static_cast<unsigned int>(Config::instance->gpsSatThreshold)) {
		return DECISION_RAW_GPS;
	}
	if (_gpsHistory.findRecent(
			static_cast<unsigned long>(Config::instance->gpsHistoryThreshold),
			now, IsHighSatGpsLocation()) != NULL) {
		return DECISION_SMOOTHED_GPS;
	}
	if (!wpsLoc.isValid())
		return DECISION_SMOOTHED_GPS;
	if (Config::instance->wpsOverZeroSatGps && gpsLoc.nsat == 0)
		return DECISION_WPS;
	if (wpsLoc.nap == 0) {
		Location lastWifi = lastWifiLocation(
			static_cast<unsigned long>(Config::instance->wpsRelevanceThreshold), now);
		if (!lastWifi.isValid())
			return DECISION_SMOOTHED_GPS;
		if (gpsLoc.speed != -1.0 && !isLowSpeedLocation(gpsLoc))
			return DECISION_SMOOTHED_GPS;
		if (!_motion.hasStationaryEstimate() || !_motion.isStationary())
			return DECISION_SMOOTHED_GPS;
	}
	if (isGpsFarFromWps(now, wpsLoc, gpsLoc))
		return DECISION_SMOOTHED_GPS;
	if (wpsLoc.hpe > 250.0)
		return DECISION_SMOOTHED_GPS;
	if (isStrongWpsLocation(wpsLoc, numScannedAPs))
		return DECISION_WPS;
	if (gpsLoc.nsat <= 3)
		return DECISION_WPS;
	float hdopScale = static_cast<float>(Config::instance->hdopToHpe);
	if ((gpsLoc.hpe / static_cast<double>(hdopScale)) < 2.0)
		return DECISION_SMOOTHED_GPS;
	if (numScannedAPs > 8 && wpsLoc.hpe < 150.0)
		return DECISION_WPS;
	if (static_cast<unsigned int>(gpsLoc.nsat) ==
		static_cast<unsigned int>(Config::instance->gpsSatThreshold)) {
		return DECISION_SMOOTHED_GPS;
	}
	if (gpsLoc.speed != -1.0 && isLowSpeedLocation(gpsLoc))
		return DECISION_WPS;
	return DECISION_XPS;
}

/* 0x8101ede2 */
void XPSSwitchingAlgorithm::addGpsToHistory(const Location &gpsLoc)
{
	if (_logger.isDebugEnabled()) {
		_logger.debug("adding GPS location to history: %s",
			gpsLoc.toString(NULL).c_str());
	}
	_gpsHistory.pushFront(gpsLoc);
	if (gpsLoc.nsat >= 4)
		_lastGoodGpsTime = gpsLoc.timestamp;
}

/* 0x8101efe8 */
const std::vector<APLocation> &XPSSwitchingAlgorithm::selectVenueOrNormalAPs(
	const std::vector<AP> &aps, APResults &results) const
{
	if (aps.empty() || results.venueAPs.empty())
		return results.normalAPs;

	std::vector<AP> knownAps;
	filterKnownAPs(aps, results, knownAps);
	std::vector<AP>::const_iterator maxIt =
		std::max_element(knownAps.begin(), knownAps.end(), CompareAPRssi());
	if (maxIt->rssi >= -75) {
		std::pair<int32_t, int16_t> strongest =
			findStrongestVenue(aps, results.venueAPs);
		if (strongest.second >= -75) {
			if (_logger.isDebugEnabled()) {
				_logger.debug("venue %u has ap with max power >= -75 dBm",
					static_cast<unsigned int>(strongest.first));
			}
			const std::map<int32_t, std::vector<APLocation> > &constVenues = results.venueAPs;
			return constVenues.find(strongest.first)->second;
		}
		return results.normalAPs;
	}

	for (std::map<int32_t, std::vector<APLocation> >::const_iterator it = results.venueAPs.begin();
		it != results.venueAPs.end(); ++it) {
		if (it->second.size() > (knownAps.size() >> 1)) {
			if (_logger.isDebugEnabled()) {
				_logger.debug("the majority of known APs (%s) belong to venue %u",
					formatAPLocations(it->second).c_str(),
					static_cast<unsigned int>(it->first));
			}
			return it->second;
		}
	}
	return results.normalAPs;
}

/* 0x8101f150 */
void XPSSwitchingAlgorithm::mergeUserAPs(APResults &results) const
{
	for (std::vector<APLocation>::const_iterator it = results.staticAPs.begin();
		it != results.staticAPs.end(); ++it) {
		std::vector<APLocation>::iterator found = std::find_if(
			results.normalAPs.begin(), results.normalAPs.end(),
			std::bind2nd(APLocationHasMac(), it->mac));
		if (found != results.normalAPs.end()) {
			if (_logger.isDebugEnabled()) {
				_logger.debug("choosing user AP: %s", it->mac.toString().c_str());
			}
			*found = *it;
		} else {
			if (_logger.isDebugEnabled()) {
				_logger.debug("adding user AP: %s", it->mac.toString().c_str());
			}
			results.addNormalAP(*it);
		}
	}
	results.staticAPs.clear();
}

/* 0x8101f41a */
int XPSSwitchingAlgorithm::determineLocation(const std::vector<AP> &aps,
	const APResults &apResults,
	const std::vector<SPI::CellTower> &cells,
	const std::vector<CellLocation> &cellLocations,
	const SPI::GPSData &gpsData,
	const std::vector<SPI::AccelerationSample> &accelSamples,
	bool trackingMode,
	const unsigned long &now,
	Location &out)
{
	(void)cells;
	(void)cellLocations;

	_locationHistory.expire(now);
	if (trackingMode)
		_logger.debug("in tracking mode (filtering cached scans and smoothing)");
	else
		_logger.debug("in one shot mode (accumulating scans)");

	std::vector<AP> filteredAps;
	_motion.update(aps, accelSamples, now, filteredAps);
	if (_logger.isDebugEnabled()) {
		_logger.debug("%zu aps scanned, %zu aps remained after filtering",
			aps.size(), filteredAps.size());
	}

	const std::vector<AP> &activeAps = trackingMode ? filteredAps : aps;
	APResults workingResults(apResults);
	mergeUserAPs(workingResults);
	if (trackingMode)
		filterAPResultsByScanned(activeAps, workingResults);

	const std::vector<APLocation> &selectedAps =
		selectVenueOrNormalAPs(activeAps, workingResults);
	if (_logger.isDebugEnabled()) {
		bool venueOff = (selectedAps == workingResults.normalAPs);
		_logger.debug("venue mode %s", venueOff ? "OFF" : "ON");
	}

	Location wpsLoc;
	int wpsRet = _wpsAlgorithm.calculateLocation(_injectedLocation, activeAps,
		selectedAps, now, !trackingMode, wpsLoc);
	if (!wpsLoc.isValid()) {
		wpsLoc = lastWifiLocation(
			static_cast<unsigned long>(Config::instance->maxElapsedTime), now);
		if (wpsLoc.isValid()) {
			if (_logger.isDebugEnabled()) {
				_logger.debug("using location from history: %s",
					wpsLoc.toString(NULL).c_str());
			}
			double extrapolatedHpe = wpsLoc.hpe +
				static_cast<double>(now - wpsLoc.timestamp) * 0.004;
			double cappedHpe = std::min(extrapolatedHpe, Config::instance->maxHPE);
			wpsLoc.nap = 0;
			wpsLoc.nsat = 0;
			wpsLoc.ncell = 0;
			wpsLoc.timestamp = now;
			wpsLoc.hpe = static_cast<double>(static_cast<int>(cappedHpe + 0.5));
			if (_logger.isDebugEnabled()) {
				_logger.debug("extrapolated WPS location: %s",
					wpsLoc.toString(NULL).c_str());
			}
		}
	}

	Location gpsLoc;
	if (gpsData.fix.get() != NULL && static_cast<int8_t>(gpsData.fix->quality) > 0)
		convertGpsFixToLocation(*gpsData.fix, gpsLoc);

	if (gpsLoc.isValid()) {
		Location lastGps = LocationQueue::copyOrDefault(_gpsHistory.last());
		if (lastGps.isValid() && lastGps.timestamp == gpsLoc.timestamp) {
			_logger.debug("GPS location is not new");
		} else {
			addGpsToHistory(gpsLoc);
		}
		if ((now - gpsLoc.timestamp) <=
			static_cast<unsigned long>(Config::instance->gpsReuseThreshold)) {
			if (_logger.isDebugEnabled()) {
				_logger.debug("using GPS location: %s",
					gpsLoc.toString(NULL).c_str());
			}
		} else {
			_logger.debug("not using GPS location because it is too old");
			gpsLoc.reset();
		}
	}

	_gpsHistory.expire(now);
	Location rawGpsLoc(gpsLoc);
	if (!gpsLoc.isValid()) {
		gpsLoc = LocationQueue::copyOrDefault(_gpsHistory.last(
			static_cast<unsigned long>(Config::instance->gpsCarryOverThreshold), now));
		if (gpsLoc.isValid()) {
			if (gpsLoc.nsat > 0)
				_logger.debug("using latest valid GPS from history");
			else
				gpsLoc.reset();
		}
	}

	Decision decision = decideLocation(
		static_cast<unsigned int>(activeAps.size()), wpsLoc, gpsLoc, now);
	bool stationary = _motion.hasStationaryEstimate() && _motion.isStationary();
	bool gpsChosen = (decision == DECISION_RAW_GPS || decision == DECISION_SMOOTHED_GPS);
	_powerPolicy->trackingState->updateState(wpsLoc, rawGpsLoc, stationary, gpsChosen, now);

	Location preSmoothOut;
	int ret = reportLocation(decision, static_cast<unsigned int>(activeAps.size()),
		wpsRet, wpsLoc, gpsLoc, trackingMode, now, preSmoothOut);

	std::auto_ptr<bool> isStationary;
	if (gpsLoc.speed != -1.0) {
		isStationary.reset(new bool(isLowSpeedLocation(gpsLoc)));
	} else if (_motion.hasStationaryEstimate()) {
		isStationary.reset(new bool(_motion.isStationary()));
	}

	out = _stationarySmoothing.smooth(isStationary, preSmoothOut, now);
	return ret;
}

/* 0x8101f9ae */
void XPSSwitchingAlgorithm::injectLocation(const Location &loc)
{
	if (!loc.isValid()) {
		_logger.debug("keeping previous injected location because new one is null");
		return;
	}
	if (loc.nap == 0) {
		_logger.debug("keeping previous injected location because new one is cell-only");
		return;
	}
	if (!_injectedLocation.isValid()) {
		_logger.debug("saving new injected location because no previous one");
		_injectedLocation = loc;
		return;
	}
	unsigned long now = SPI::getTickCountMs();
	LocationQuality newKey;
	newKey.hasAP = isHighQualityInjected(loc, now);
	newKey.timestamp = loc.timestamp;
	LocationQuality oldKey;
	oldKey.hasAP = isHighQualityInjected(_injectedLocation, now);
	oldKey.timestamp = _injectedLocation.timestamp;
	if (isBetterLocation(newKey, oldKey)) {
		_logger.debug("saving new injected location because it is better");
		_injectedLocation = loc;
	} else {
		_logger.debug("keeping previous injected location because it is better");
	}
}

/* 0x8101fa90 */
void XPSSwitchingAlgorithm::reset()
{
	_locationHistory.clear();
	_stationarySmoothing.reset();
	_injectedLocation = Location();
}

} /* namespace WPS */
