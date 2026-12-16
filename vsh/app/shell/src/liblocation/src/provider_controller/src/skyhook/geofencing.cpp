#include "geofencing.h"

#include <algorithm>
#include <functional>

namespace WPS {

namespace {

struct IsNotTriggered {
	bool operator()(const GeofenceEntry &entry) const
	{
		return !entry.triggered;
	}
};

struct IsTriggerableNow {
	const GeoFencing *owner;
	unsigned long now;

	IsTriggerableNow(const GeoFencing *o, unsigned long t)
		: owner(o)
		, now(t)
	{
	}

	bool operator()(const GeofenceEntry &entry) const
	{
		return owner->isTriggerable(entry, now);
	}
};

struct IsNotTriggeredAndTriggerable {
	IsNotTriggered first;
	IsTriggerableNow second;

	IsNotTriggeredAndTriggerable(const IsNotTriggered &f, const IsTriggerableNow &s)
		: first(f)
		, second(s)
	{
	}

	bool operator()(const GeofenceEntry &entry) const
	{
		return first(entry) && second(entry);
	}
};

struct CompareByTravelTimeAndPeriod {
	const GeoFencing *owner;

	explicit CompareByTravelTimeAndPeriod(const GeoFencing *o)
		: owner(o)
	{
	}

	bool operator()(const GeofenceEntry &a, const GeofenceEntry &b) const
	{
		return std::make_pair(a.travelTimeMs, owner->effectivePeriod(a))
			< std::make_pair(b.travelTimeMs, owner->effectivePeriod(b));
	}
};

struct CompareByPeriod {
	const GeoFencing *owner;

	explicit CompareByPeriod(const GeoFencing *o)
		: owner(o)
	{
	}

	bool operator()(const GeofenceEntry &a, const GeofenceEntry &b) const
	{
		return owner->effectivePeriod(a) < owner->effectivePeriod(b);
	}
};

/* 0x8103e8e4 */
__attribute__((noinline)) IsNotTriggeredAndTriggerable composeNotTriggeredAndTriggerable(
	const IsNotTriggered &f, const IsTriggerableNow &s)
{
	return IsNotTriggeredAndTriggerable(f, s);
}

/* 0x8103e8fc */
template <typename InputIt, typename OutList, typename Pred>
__attribute__((noinline)) OutList &copyIfImpl(InputIt first, InputIt last, OutList &dst, Pred pred)
{
	for (; first != last; ++first) {
		if (pred(*first))
			dst.push_back(*first);
	}
	return dst;
}

/* 0x8103e974 */
template <typename InputIt, typename OutList, typename Pred>
__attribute__((noinline)) void copyIf(InputIt first, InputIt last, OutList &dst, Pred pred)
{
	for (; first != last; ++first) {
		if (pred(*first))
			dst.push_back(*first);
	}
}

template <>
__attribute__((noinline)) void copyIf<GeoFencing::GeofenceList::const_iterator,
	GeoFencing::GeofenceList, IsNotTriggeredAndTriggerable>(
	GeoFencing::GeofenceList::const_iterator first,
	GeoFencing::GeofenceList::const_iterator last,
	GeoFencing::GeofenceList &dst,
	IsNotTriggeredAndTriggerable pred)
{
	copyIfImpl(first, last, dst, pred);
}

} /* namespace */

/* 0x8100fcb6 */
bool GeoFencing::isTriggerable(const GeofenceEntry &entry, const unsigned long &now) const
{
	long remaining = entry.travelTimeMs - static_cast<long>(now - _lastLocation.timestamp);
	return remaining <= 0;
}

/* 0x8100fcc8 */
GeofenceEntry::GeofenceEntry()
	: handle(0)
	, callback(0)
	, callbackArg(0)
	, triggered(false)
{
}

/* 0x8100fcd8 */
unsigned int GeofenceEntry::effectiveRadius() const
{
	unsigned int floorVal = static_cast<unsigned int>(Config::instance->geofenceRadiusFloor);
	return (fence.radius < floorVal) ? floorVal : fence.radius;
}

/* 0x8100fcee */
bool GeofenceEntry::hasEnoughOverlap(double overlap, int fenceRadius, int hpe)
{
	int fenceDiam = 2 * fenceRadius;
	int hpeDiam = 2 * hpe;
	int minDiam = (fenceDiam > hpeDiam) ? hpeDiam : fenceDiam;
	double effectiveOverlap = (static_cast<double>(minDiam) < overlap)
		? static_cast<double>(minDiam)
		: overlap;
	unsigned int threshold = static_cast<unsigned int>(Config::instance->geofenceOverlapThreshold)
		* static_cast<unsigned int>(hpeDiam) * static_cast<unsigned int>(hpeDiam);
	return static_cast<double>(minDiam) * effectiveOverlap * 100.0 >= static_cast<double>(threshold);
}

/* 0x8100fd58 */
void GeofenceEntry::update(const Location &loc)
{
	double dist = distance(fence.latitude, fence.longitude, loc.latitude, loc.longitude);
	double signedDist = dist - static_cast<double>(effectiveRadius());
	double overlap = static_cast<double>(effectiveRadius()) + loc.hpe - dist;
	bool isLeave = (fence.type == GEOFENCE_LEAVE);

	if (overlap > 0.0) {
		if ((loc.isHighConfidence() && signedDist <= 0.0) ||
		    (!loc.isHighConfidence() &&
		     hasEnoughOverlap(overlap, static_cast<int>(effectiveRadius()), static_cast<int>(loc.hpe)))) {
			triggered = !isLeave;
		}
	} else {
		triggered = isLeave;
	}

	if (isLeave)
		signedDist = -signedDist;

	long travelMs = static_cast<long>((signedDist - loc.hpe) / Config::instance->geofencingMaxAvgSpeed);
	long maxTravel = Config::instance->geofenceMaxTravelTime;
	travelTimeMs = std::min(travelMs, maxTravel);
}

/* 0x8100fe7e */
int GeofenceEntry::invokeCallback(const Location &loc) const
{
	WPS_Location *cLoc = createC_Location(loc);
	int ret = callback(callbackArg, &fence, cLoc, 0);
	freeC_Location(cLoc);
	return ret;
}

/* 0x8100fea4 */
__attribute__((noinline)) unsigned long GeofenceEntry::effectivePeriod() const
{
	if (fence.period == 0)
		return 0;
	unsigned long floorVal = static_cast<unsigned long>(Config::instance->geofencePeriodFloor);
	return (fence.period < floorVal) ? floorVal : fence.period;
}

/* 0x8100fec0 */
std::string GeofenceEntry::toString() const
{
	char buf[128];
	unsigned int rad = fence.radius;
	unsigned int floorVal = static_cast<unsigned int>(Config::instance->geofenceRadiusFloor);
	if (rad < floorVal)
		rad = floorVal;
	const char *typeStr = (fence.type == GEOFENCE_ENTER) ? "[ENTER]" : "[LEAVE]";
	SPI::snprintf(buf, sizeof(buf), "%f, %f %um %s %lums [%llu]",
		fence.latitude, fence.longitude, rad, typeStr,
		effectivePeriod(), static_cast<unsigned long long>(handle));
	return std::string(buf);
}

/* 0x8100ff5a */
GeoFencing::GeoFencing()
	: _logger("WPS.API.GeoFencing")
	, _geofences()
	, _lastLocation()
	, _userPeriod(0)
{
}

/* 0x8100ff90 */
void GeoFencing::cancelGeofence(GeofenceList::iterator it)
{
	if (_logger.isDebugEnabled())
		_logger.debug("cancelling geofence: %s", it->toString().c_str());
	_geofences.erase(it);
}

/* 0x81010002 */
void GeoFencing::checkGeofence(GeofenceList::iterator it, const Location &loc)
{
	bool wasTriggered = it->triggered;
	it->update(loc);

	if (it->triggered) {
		if (wasTriggered) {
			if (_logger.isDebugEnabled())
				_logger.debug("geofence %s already triggered", it->toString().c_str());
		} else {
			if (_logger.isInfoEnabled())
				_logger.info("triggering geofence %s", it->toString().c_str());
			if (it->invokeCallback(loc) == 0) {
				if (_logger.isDebugEnabled()) {
					_logger.debug("user callback returned WPS_STOP for geofence %s",
						it->toString().c_str());
				}
				cancelGeofence(it);
			}
		}
	} else if (_logger.isDebugEnabled()) {
		if (wasTriggered)
			_logger.debug("geofence %s became not triggered", it->toString().c_str());
		else
			_logger.debug("geofence %s is still not triggered", it->toString().c_str());
	}
}

/* 0x81010170 */
void GeoFencing::setUserPeriod(unsigned long period)
{
	if (_userPeriod != period) {
		_logger.debug("user period was updated");
		_userPeriod = period;
	}
}

/* 0x8101018e */
void GeoFencing::onLocationUpdated(const Location &loc)
{
	if (!loc.isValid()) {
		_logger.debug("no location available for geofencing");
		return;
	}
	if (loc.isExtrapolated()) {
		_logger.debug("discarding extrapolated location");
		return;
	}
	_logger.debug("location was updated");
	_lastLocation = loc;
	for (GeofenceList::iterator it = _geofences.begin(); it != _geofences.end(); ) {
		GeofenceList::iterator cur = it++;
		checkGeofence(cur, loc);
	}
}

/* 0x8101022a */
__attribute__((noinline)) unsigned long GeoFencing::effectivePeriod(const GeofenceEntry &entry) const
{
	unsigned long period = entry.effectivePeriod();
	return (period == 0) ? _userPeriod : period;
}

/* 0x8101024c */
GeofenceEntry GeoFencing::findClosestNonTriggered() const
{
	GeofenceList nonTriggered;
	copyIf(_geofences.begin(), _geofences.end(), nonTriggered, IsNotTriggered());
	if (nonTriggered.empty())
		return GeofenceEntry();
	GeofenceList::iterator closest = std::min_element(
		nonTriggered.begin(), nonTriggered.end(), CompareByTravelTimeAndPeriod(this));
	return *closest;
}

/* 0x8101038e */
unsigned long GeoFencing::getNextPeriod(const unsigned long &now) const
{
	if (!_lastLocation.isValid() && !_geofences.empty()) {
		_logger.debug("no last known location when geofences exist");
		GeofenceList::const_iterator smallest = std::min_element(
			_geofences.begin(), _geofences.end(), CompareByPeriod(this));
		return effectivePeriod(*smallest);
	}

	GeofenceEntry closest = findClosestNonTriggered();
	if (closest.handle == 0) {
		_logger.debug("no non-triggered geofences exist");
		return static_cast<unsigned long>(-1);
	}

	if (!isTriggerable(closest, now)) {
		_logger.debug("closest geofence is not triggerable, so using its period");
		return effectivePeriod(closest);
	}

	_logger.debug("using smallest period of triggerable geofences");
	GeofenceList triggerable;
	IsNotTriggeredAndTriggerable pred =
		composeNotTriggeredAndTriggerable(IsNotTriggered(), IsTriggerableNow(this, now));
	copyIf(_geofences.begin(), _geofences.end(), triggerable, pred);
	GeofenceList::iterator smallest = std::min_element(
		triggerable.begin(), triggerable.end(), CompareByPeriod(this));
	return effectivePeriod(*smallest);
}

/* 0x810104ae */
long GeoFencing::timeUntilTriggerable(const unsigned long &now) const
{
	if (!_lastLocation.isValid() && !_geofences.empty())
		return 0;

	GeofenceEntry closest = findClosestNonTriggered();
	if (closest.handle == 0)
		return 0x7fffffff;

	return closest.travelTimeMs - static_cast<long>(now - _lastLocation.timestamp);
}

} /* namespace WPS */
