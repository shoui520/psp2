#ifndef SKYHOOK_LOCATION_SMOOTHER_H
#define SKYHOOK_LOCATION_SMOOTHER_H

#include "config.h"
#include "motion_detector.h"
#include "xml_protocol.h"

#include <algorithm>
#include <functional>
#include <list>
#include <vector>

namespace WPS {

/* 0x8100ecb4 */
bool isLowSpeedLocation(const Location &loc);

/* 0x81032ed4 */
inline __attribute__((always_inline)) bool isValidLocation(const Location &loc)
{
	return loc.latitude != -1.0 && loc.longitude != -1.0;
}

/* 0x810373d0 */
inline bool isCellOnlyLocation(const Location &loc)
{
	return loc.ncell > 0 && loc.nap == 0 && loc.nsat == 0;
}

/* 0x81053e24 */
inline bool isGpsOnlyLocation(const Location &loc)
{
	return loc.nsat > 0 && loc.nap == 0 && loc.ncell == 0;
}

/* 0x8105c728 */
inline double wrapAngle(double angle, bool toSigned)
{
	if (toSigned)
		return (angle > 180.0) ? (angle - 360.0) : angle;
	return (angle < 0.0) ? (angle + 360.0) : angle;
}

struct NearSeamPred : std::binary_function<double, bool, bool> {
	bool operator()(double a, bool isBearing) const
	{
		if (isBearing)
			return (a < 90.0 || a > 270.0);
		return (a < -90.0 || a > 90.0);
	}
};

/* 0x8105c788 */
inline void normalizeAngles(std::vector<double> &angles, bool isBearing)
{
	size_t count = static_cast<size_t>(
		std::count_if(angles.begin(), angles.end(), std::bind2nd(NearSeamPred(), isBearing)));
	if (count > (angles.size() >> 1)) {
		for (std::vector<double>::iterator it = angles.begin();
			it != angles.end(); ++it) {
			*it = wrapAngle(*it, isBearing);
		}
	}
}

/* size 0x10 */
class LocationQueue {
public:
	/* 0x81053ba0 */
	explicit LocationQueue(unsigned long maxAge)
		: _maxAge(maxAge)
		, _locations()
	{
	}

	/* 0x81053c0c */
	const Location *last(unsigned long maxAge, const unsigned long &now) const
	{
		if (!_locations.empty()) {
			const Location *front = &_locations.front();
			if (front != NULL && (now - front->timestamp) <= maxAge)
				return front;
		}
		return NULL;
	}

	/* 0x81053dc8, 0x81053e3c */
	template <typename Pred>
	const Location *findRecent(unsigned long maxAge, const unsigned long &now, Pred pred) const
	{
		for (std::list<Location>::const_iterator it = _locations.begin();
			it != _locations.end(); ++it) {
			if ((now - it->timestamp) > maxAge)
				break;
			if (pred(*it))
				return &(*it);
		}
		return NULL;
	}

	/* 0x810549b8 */
	const Location *last() const
	{
		if (!_locations.empty())
			return &_locations.front();
		return NULL;
	}

	/* 0x81053c34 */
	static Location copyOrDefault(const Location *loc)
	{
		Location result;
		result = (loc != NULL) ? *loc : Location();
		return result;
	}

	void pushFront(const Location &loc)
	{
		_locations.push_front(loc);
	}

	/* 0x81053e3c, 0x81054784 */
	size_t expire(const unsigned long &now)
	{
		size_t removed = 0;
		while (!_locations.empty() && (now - _locations.back().timestamp) > _maxAge) {
			_locations.pop_back();
			++removed;
		}
		return removed;
	}

	/* 0x810549b8 */
	void clear()
	{
		_locations.clear();
	}

	bool empty() const { return _locations.empty(); }
	size_t size() const { return _locations.size(); }
	const std::list<Location> &locations() const { return _locations; }

private:
	unsigned long _maxAge;
	std::list<Location> _locations;
};

/* size 0x20 */
class LocationHistory {
public:
	explicit LocationHistory(unsigned long maxAge)
		: _rawLocations(maxAge)
		, _smoothedLocations(maxAge)
	{
	}

	LocationHistory()
		: _rawLocations(0)
		, _smoothedLocations(0)
	{
	}

	/* 0x81053d1c */
	void add(const Location &raw, const Location &smoothed, const unsigned long &now)
	{
		Location stamped(smoothed);
		stamped.timestamp = now;
		_rawLocations.pushFront(raw);
		_smoothedLocations.pushFront(stamped);
	}

	/* 0x81053e24 */
	void expire(const unsigned long &now)
	{
		_rawLocations.expire(now);
		_smoothedLocations.expire(now);
	}

	void clear()
	{
		_rawLocations.clear();
		_smoothedLocations.clear();
	}

	/* 0x81053dac */
	Location lastLocation() const
	{
		return LocationQueue::copyOrDefault(_smoothedLocations.last());
	}

	Location lastLocation(unsigned long maxAge, const unsigned long &now) const
	{
		return LocationQueue::copyOrDefault(_smoothedLocations.last(maxAge, now));
	}

	/* 0x81053ea8 */
	Location lastRawLocation() const
	{
		return LocationQueue::copyOrDefault(_rawLocations.last());
	}

	/* 0x8105d470 */
	Location lastRawLocation(const unsigned long &now, unsigned long maxAge) const
	{
		return LocationQueue::copyOrDefault(_rawLocations.last(maxAge, now));
	}

	struct CollectNonLacOnly {
		std::vector<const Location *> *out;

		explicit CollectNonLacOnly(std::vector<const Location *> &vec)
			: out(&vec)
		{
		}

		/* 0x8105cc7c */
		__attribute__((noinline)) void operator()(const Location &loc) const
		{
			if (loc.nlac == 0 || loc.nap != 0 || loc.ncell != 0)
				out->push_back(&loc);
		}
	};

	/* 0x8105ccb8 */
	void collectRecentSmoothed(unsigned long maxAge, size_t maxCount,
		const unsigned long &now, std::vector<const Location *> &out) const
	{
		CollectNonLacOnly collector(out);
		size_t count = 0;
		const std::list<Location> &locs = _smoothedLocations.locations();
		for (std::list<Location>::const_iterator it = locs.begin();
			it != locs.end(); ++it) {
			if ((now - it->timestamp) > maxAge)
				break;
			if (count >= maxCount)
				break;
			collector(*it);
			++count;
		}
	}

	/* 0x8105c4b8, 0x8105c62c */
	template <typename Visitor>
	void forEachRecentRaw(unsigned long windowMs, const unsigned long &now, Visitor visitor) const
	{
		const std::list<Location> &locs = _rawLocations.locations();
		for (std::list<Location>::const_iterator it = locs.begin();
			it != locs.end(); ++it) {
			if ((now - it->timestamp) > windowMs)
				break;
			visitor(*it);
		}
	}

	const LocationQueue &rawQueue() const { return _rawLocations; }
	const LocationQueue &smoothedQueue() const { return _smoothedLocations; }
	const std::list<Location> &rawLocations() const { return _rawLocations.locations(); }
	const std::list<Location> &smoothedLocations() const { return _smoothedLocations.locations(); }

private:
	LocationQueue _rawLocations;
	LocationQueue _smoothedLocations;
};

/* size 0x10 */
class LocationSmoother {
public:
	/* 0x81053bbc */
	LocationSmoother(MotionDetector *motion, LocationHistory *history)
		: _logger("WPS.API.SmoothingFilter")
		, _motion(motion)
		, _history(history)
	{
	}

	/* 0x810261a8 */
	void smoothPosition(const Location &in, Location &out, const unsigned long &now);
	/* 0x81026344 */
	void smoothBearing(const Location &in, Location &out, const unsigned long &now);
	/* 0x81026444 */
	void smoothSpeed(const Location &in, Location &out);

private:
	Logger _logger;
	MotionDetector *_motion;
	LocationHistory *_history;
};

} /* namespace WPS */

#endif /* SKYHOOK_LOCATION_SMOOTHER_H */
