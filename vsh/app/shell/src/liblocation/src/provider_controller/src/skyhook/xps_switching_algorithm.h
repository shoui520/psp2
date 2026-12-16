#ifndef SKYHOOK_XPS_SWITCHING_ALGORITHM_H
#define SKYHOOK_XPS_SWITCHING_ALGORITHM_H

#include "cell_positioning.h"
#include "config.h"
#include "location_smoother.h"
#include "motion_detector.h"
#include "positioning_file_collection.h"
#include "tiling.h"
#include "wps_algorithm.h"
#include "wps_spi.h"
#include "xml_protocol.h"

#include <algorithm>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace WPS {

/* 0x81054a08 */
inline bool hasElapsed(unsigned long periodMs, const unsigned long &startTime,
	const unsigned long &now)
{
	long elapsed = static_cast<long>(now - startTime);
	if (elapsed > 0)
		return static_cast<unsigned long>(elapsed) >= (periodMs - 100);
	return false;
}

/* 0x81054a28 */
inline void updateTimestamp(unsigned long &target, const unsigned long &now)
{
	if (target == kInvalidTimestamp) {
		target = now;
	} else if (static_cast<long>(now - target) > 0) {
		target = now;
	}
}

/* 0x81054b04 */
inline std::string formatWifiPeriod(long period)
{
	if (period == 0)
		return std::string("<disabled>");
	if (period == -1)
		return std::string("<user period>");
	return SPI::ltoa(period, 10);
}

/* base for history entries, size 0x08 */
struct TimestampedSample {
	unsigned int count;
	unsigned long timestamp;

	inline TimestampedSample()
		: count(0)
		, timestamp(kInvalidTimestamp)
	{
	}

	inline TimestampedSample(const TimestampedSample &o)
		: count(o.count)
		, timestamp(o.timestamp)
	{
	}

	inline TimestampedSample(unsigned int c, const unsigned long &ts)
		: count(c)
		, timestamp(ts)
	{
	}

	/* 0x81054c30 */
	std::string toString() const
	{
		char buf[128];
		if (timestamp == kInvalidTimestamp) {
			SPI::snprintf(buf, sizeof(buf), "count = %u, time = %s",
				count, "undefined");
		} else {
			std::string ageStr = SPI::ltoa(
				static_cast<long>(SPI::getTickCountMs() - timestamp), 10);
			SPI::snprintf(buf, sizeof(buf), "count = %u, time = %s",
				count, ageStr.c_str());
		}
		return std::string(buf);
	}
};

/* size 0x18 */
struct WpsHistoryEntry : public TimestampedSample {
	unsigned int numScannedAPs;
	unsigned int nap;
	unsigned int hpe;
	unsigned int stationary;

	inline __attribute__((always_inline)) WpsHistoryEntry()
		: TimestampedSample()
		, numScannedAPs(0)
		, nap(0)
		, hpe(0)
		, stationary(0)
	{
	}

	/* 0x81054c14 */
	WpsHistoryEntry(unsigned int scanned, unsigned int apCount,
		unsigned int hpeVal, bool isStat, const unsigned long &ts)
		: TimestampedSample(1, ts)
		, numScannedAPs(scanned)
		, nap(apCount)
		, hpe(hpeVal)
		, stationary(isStat)
	{
	}

	/* 0x81054cc8 */
	std::string toString() const
	{
		char buf[128];
		SPI::snprintf(buf, sizeof(buf),
			"numScannedAPs = %u, nap = %u, hpe = %u, stationary = %u, ",
			numScannedAPs, nap, hpe, stationary);
		return std::string(buf) + TimestampedSample::toString();
	}
};

/* size 0x10 */
struct GpsSpeedEntry : public TimestampedSample {
	double speed;

	GpsSpeedEntry()
		: speed(0.0)
	{
		count = 0;
		timestamp = kInvalidTimestamp;
	}

	/* 0x81055084 */
	GpsSpeedEntry(double spd, const unsigned long &ts)
		: TimestampedSample(1, ts)
		, speed(spd)
	{
	}

	/* 0x81055094 */
	std::string toString() const
	{
		char buf[32];
		SPI::snprintf(buf, sizeof(buf), "speed = %f, ", speed);
		return std::string(buf) + TimestampedSample::toString();
	}
};

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((always_inline)) list<WPS::GpsSpeedEntry>::const_iterator
list<WPS::GpsSpeedEntry>::begin() const
{
	return const_iterator(this->_Nextnode(this->_Myhead), this);
}
} /* namespace std */

namespace WPS {

/* size 0x10 */
class GpsSpeedHistory {
public:
	explicit GpsSpeedHistory(unsigned long maxAge)
		: _maxAge(maxAge)
		, _entries()
	{
	}

	/* 0x81054a4c */
	__attribute__((noinline)) void clear() { _entries.clear(); }

	/* 0x81055074 */
	const GpsSpeedEntry *front() const
	{
		if (!_entries.empty())
			return &_entries.front();
		return NULL;
	}

	/* 0x81055150 */
	void pushFront(const GpsSpeedEntry &entry) { _entries.push_front(entry); }

	/* 0x810551bc */
	size_t expire(const unsigned long &now)
	{
		size_t removed = 0;
		while (!_entries.empty() && (now - _entries.back().timestamp) > _maxAge) {
			_entries.pop_back();
			++removed;
		}
		return removed;
	}

	/* 0x81055544 */
	void countRecent(unsigned long maxAge, const unsigned long &now,
		unsigned int &outCount) const
	{
		for (std::list<GpsSpeedEntry>::const_iterator it = _entries.begin();
			it != _entries.end(); ++it) {
			if ((now - it->timestamp) > maxAge)
				break;
			++outCount;
		}
	}

	/* 0x81055880 */
	void accumulateRecent(unsigned long maxAge, const unsigned long &now,
		GpsSpeedEntry &acc) const
	{
		for (std::list<GpsSpeedEntry>::const_iterator it = _entries.begin();
			it != _entries.end(); ++it) {
			if ((now - it->timestamp) > maxAge)
				break;
			acc.count += it->count;
			acc.speed += it->speed;
		}
	}

private:
	unsigned long _maxAge;
	std::list<GpsSpeedEntry> _entries;
};

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline)) list<WPS::WpsHistoryEntry>::iterator
list<WPS::WpsHistoryEntry>::begin()
{
	return iterator(this->_Nextnode(this->_Myhead), this);
}

template <>
inline __attribute__((noinline)) list<WPS::WpsHistoryEntry>::iterator
list<WPS::WpsHistoryEntry>::end()
{
	return iterator(this->_Myhead, this);
}
} /* namespace std */

namespace WPS {

/* size 0x14 */
class WpsHistory {
public:
	struct Accumulator {
		WpsHistoryEntry *acc;
		explicit Accumulator(WpsHistoryEntry *target) : acc(target) {}
		inline __attribute__((always_inline)) void operator()(const WpsHistoryEntry &entry) const
		{
			acc->count += entry.count;
			acc->numScannedAPs += entry.numScannedAPs;
			acc->nap += entry.nap;
			acc->hpe += entry.hpe;
			acc->stationary += entry.stationary;
		}
	};

	struct AgeOrCountPredicate {
		unsigned long maxAge;
		unsigned int minEntries;
		unsigned long now;
		unsigned int seen;

		inline __attribute__((always_inline)) AgeOrCountPredicate(unsigned long age, unsigned int minCnt,
			const unsigned long &ts)
			: maxAge(age)
			, minEntries(minCnt)
			, now(ts)
			, seen(0)
		{
		}

		bool operator()(const WpsHistoryEntry &entry)
		{
			++seen;
			return (now - entry.timestamp) > maxAge && seen > minEntries;
		}
	};

	WpsHistory(unsigned long maxAge, unsigned int minEntries)
		: _maxAge(maxAge)
		, _minEntries(minEntries)
		, _entries()
	{
	}

	/* 0x81054adc */
	void clear() { _entries.clear(); }

	/* 0x81054d98 */
	void pushFront(const WpsHistoryEntry &entry) { _entries.push_front(entry); }

	size_t size() const { return _entries.size(); }

	/* 0x81054e70 */
	void expire(const unsigned long &now)
	{
		AgeOrCountPredicate pred(_maxAge, _minEntries, now);
		std::list<WpsHistoryEntry>::iterator it =
			std::find_if(_entries.begin(), _entries.end(), pred);
		if (it != _entries.end()) {
			++it;
			_entries.erase(it, _entries.end());
		}
	}

	/* 0x810557d4 */
	__attribute__((noinline)) void accumulateRecent(unsigned long maxAge, unsigned int minEntries,
		const unsigned long &now, WpsHistoryEntry &acc) const
	{
		AgeOrCountPredicate pred(maxAge, minEntries, now);
		std::list<WpsHistoryEntry>::const_iterator it =
			std::find_if(_entries.begin(), _entries.end(), pred);
		if (it != _entries.end()) {
			++it;
			std::for_each(_entries.begin(), it, Accumulator(&acc));
		}
	}

	/* 0x81055ba8 */
	WpsHistoryEntry sumAll() const
	{
		WpsHistoryEntry acc;
		std::for_each(_entries.begin(), _entries.end(), Accumulator(&acc));
		return acc;
	}

private:
	unsigned long _maxAge;
	unsigned int _minEntries;
	std::list<WpsHistoryEntry> _entries;
};

/* vtable base for TrackingPowerManager (0x8107ea0c) and BackgroundPowerManager (0x8107ea6c) */
class PowerManager {
public:
	virtual ~PowerManager() {}
	virtual void reset() = 0;
	virtual void align() = 0;
	virtual void onAlignedLocation(const unsigned long &alignTime) = 0;
	virtual unsigned long wifiPeriod(unsigned long timeBetweenSearches) const = 0;
	virtual std::pair<bool, long> gpsPowerAction(long timeUntilNeeded,
		unsigned long timeBetweenSearches, const unsigned long &now) = 0;
	virtual bool shouldEnableAccelerometer(long timeUntilNeeded) const = 0;
	virtual bool allowNetworkRequests(long timeUntilNeeded) const = 0;
	virtual long wifiScanDelay(long timeUntilNeeded) const = 0;
	virtual void onAdequateLocation() = 0;
	virtual void setUserPeriod(unsigned long period) = 0;
	virtual void setWifiConnected(bool connected) = 0;
	virtual void onWifiScanComplete(const std::vector<AP> *aps) = 0;
};

/* size 0xb8, vtable 0x8107ea0c */
class TrackingState : public PowerManager {
public:
	/* 0x810307f0 */
	TrackingState()
		: _logger("WPS.API.TrackingPowerManager")
		, _wifiPeriod(1000)
		, _gpsNeeded(false)
		, _wpsScanCount(0)
		, _isWifiConnected(false)
		, _wifiScanCompleted(false)
		, _numScannedAPs(0)
		, _hasWpsFix(true)
		, _isWpsStationary(false)
		, _isGpsFix(false)
		, _isGpsGood(false)
		, _lastGpsFixTime(SPI::getTickCountMs())
		, _lastUpdateTime(SPI::getTickCountMs())
		, _startupCheckTime(SPI::getTickCountMs())
		, _wifiPeriodChangeTime(SPI::getTickCountMs())
		, _gpsStateChangeTime(SPI::getTickCountMs())
		, _gpsChosenStartTime(SPI::getTickCountMs())
		, _gpsNotGoodStartTime(SPI::getTickCountMs())
		, _lastGpsLocation()
		, _gpsHistory(Config::instance->trackingGpsHistoryThreshold)
		, _wpsHistory(Config::instance->trackingWpsHistoryThreshold,
			Config::instance->trackingWpsHistoryMinEntries)
	{
	}

	/* 0x81037328, 0x81037780 */
	virtual __attribute__((noinline)) ~TrackingState() {}

	/* 0x810376b4 */
	virtual void reset()
	{
		_wifiScanCompleted = false;
		_numScannedAPs = 0;
	}

	/* 0x810376bc */
	virtual void align() {}

	/* 0x810376c0 */
	virtual void onAlignedLocation(const unsigned long &) {}

	/* 0x810376c8 */
	virtual unsigned long wifiPeriod(unsigned long timeBetweenSearches) const
	{
		if (_wifiPeriod == -1)
			return timeBetweenSearches;
		if (_wifiPeriod == 10000 || _wifiPeriod == 5000) {
			unsigned int wp = static_cast<unsigned int>(_wifiPeriod);
			unsigned int tbs = static_cast<unsigned int>(timeBetweenSearches);
			return std::max(wp, tbs);
		}
		if (_wifiPeriod == 1000) {
			unsigned int wp = static_cast<unsigned int>(_wifiPeriod);
			unsigned int tbs = static_cast<unsigned int>(timeBetweenSearches);
			return std::min(wp, tbs);
		}
		return 0;
	}

	/* 0x81037730 */
	virtual std::pair<bool, long> gpsPowerAction(long, unsigned long, const unsigned long &)
	{
		return std::pair<bool, long>(_gpsNeeded, 0x7fffffff);
	}

	/* 0x8103773c */
	virtual bool shouldEnableAccelerometer(long) const
	{
		return _wifiPeriod != 0;
	}

	/* 0x81037748 */
	virtual bool allowNetworkRequests(long) const
	{
		return true;
	}

	/* 0x8103774c */
	virtual long wifiScanDelay(long) const
	{
		return static_cast<long>(0x80000000UL);
	}

	/* 0x810376c4 */
	virtual void onAdequateLocation() {}

	/* 0x81037754 */
	virtual void setUserPeriod(unsigned long) {}

	/* 0x81037758 */
	virtual void setWifiConnected(bool connected)
	{
		_isWifiConnected = connected;
	}

	/* 0x8103775c */
	virtual void onWifiScanComplete(const std::vector<AP> *aps)
	{
		_wifiScanCompleted = true;
		_numScannedAPs = (aps != 0) ? aps->size() : 0;
	}

	/* 0x81055e8c */
	void updateState(const Location &wpsLoc, const Location &gpsLoc,
		bool isStationary, bool gpsChosen, const unsigned long &now)
	{
		_logger.debug("updateState(isWifiConnected = %d, wifiScanCompleted = %d)",
			_isWifiConnected, _wifiScanCompleted);
		if (_lastUpdateTime == kInvalidTimestamp ||
			hasElapsed(static_cast<unsigned long>(Config::instance->trackingResetTime),
				_lastUpdateTime, now)) {
			powerReset(now);
		}
		updateTimestamp(_lastUpdateTime, now);
		if (_wifiScanCompleted)
			recordWpsScan(wpsLoc, _numScannedAPs, isStationary, now);
		Location effectiveGps;
		carryOverGps(gpsLoc, now, effectiveGps);
		updateGpsState(effectiveGps, gpsChosen, now);
		updateWifiPeriod(now);
		if (_wifiPeriod != 0) {
			if (_gpsNeeded) {
				updateBothOn(_isWifiConnected, effectiveGps, now);
			} else {
				updateOnlyWifiOn(!wpsLoc.isNull(), _isWifiConnected, now);
			}
		} else {
			updateOnlyGpsOn(now);
		}
		if (_logger.isDebugEnabled()) {
			_logger.debug("new state: wifi period = %lums, gps needed = %d",
				_wifiPeriod, _gpsNeeded);
		}
		_wifiScanCompleted = false;
		_isWifiConnected = false;
		_numScannedAPs = 0;
	}

protected:
	/* 0x81054a74 */
	__attribute__((noinline)) void resetGpsTracking()
	{
		_gpsHistory.clear();
		_gpsStateChangeTime = kInvalidTimestamp;
		_gpsChosenStartTime = kInvalidTimestamp;
		_lastGpsFixTime = kInvalidTimestamp;
		_lastGpsLocation = Location();
		_gpsNotGoodStartTime = kInvalidTimestamp;
	}

	/* 0x81054b38 */
	void turnWifiOn(long period, const unsigned long &now)
	{
		if (_logger.isInfoEnabled()) {
			_logger.info("turning wifi on with period %s",
				formatWifiPeriod(period).c_str());
		}
		_wifiPeriod = period;
		updateTimestamp(_wifiPeriodChangeTime, now);
		_wpsScanCount = 0;
		_wpsHistory.clear();
		_isWpsStationary = false;
		_hasWpsFix = false;
	}

	/* 0x81054bc0 */
	void powerReset(const unsigned long &now)
	{
		_logger.debug("power reset called");
		updateTimestamp(_startupCheckTime, now);
		_gpsNeeded = true;
		_logger.info("turning gps off");
		_gpsNeeded = false;
		resetGpsTracking();
		_wpsHistory.clear();
		_wifiPeriod = 0;
		turnWifiOn(1000, now);
	}

	/* 0x81054edc */
	void recordWpsScan(const Location &wpsLoc, unsigned int numScannedAPs,
		bool isStationary, const unsigned long &now)
	{
		++_wpsScanCount;
		unsigned int nap = 0;
		if (!wpsLoc.isNull())
			nap = static_cast<unsigned int>(wpsLoc.nap);
		bool hasFix = (nap != 0);
		_hasWpsFix = hasFix;
		double hpe = hasFix ? wpsLoc.hpe : Config::instance->maxHPE;
		bool statFix = hasFix && isStationary;
		_isWpsStationary = statFix;
		WpsHistoryEntry entry(numScannedAPs, nap, static_cast<unsigned int>(hpe),
			statFix, now);
		if (_logger.isDebugEnabled()) {
			_logger.debug("adding to wps history: %s", entry.toString().c_str());
		}
		_wpsHistory.pushFront(entry);
		_wpsHistory.expire(now);
	}

	/* 0x81054fd0 */
	void carryOverGps(const Location &gpsLoc, const unsigned long &now,
		Location &outGps)
	{
		if (!gpsLoc.isNull())
			_lastGpsLocation = gpsLoc;
		if ((now - _lastGpsLocation.timestamp) >=
			static_cast<unsigned long>(Config::instance->trackingGpsCarryOverThreshold)) {
			outGps = Location();
		} else {
			outGps = _lastGpsLocation;
		}
	}

	/* 0x81055218 */
	bool isWifiActiveNotLongPeriod() const
	{
		return _wifiPeriod != 0 && _wifiPeriod != 10000;
	}

	/* 0x8105522c */
	void updateGpsState(const Location &gpsLoc, bool gpsChosen,
		const unsigned long &now)
	{
		bool isFix = !gpsLoc.isNull();
		unsigned int nsat = isFix ? static_cast<unsigned int>(gpsLoc.nsat) : 0;
		bool hasSats = (nsat != 0);
		bool isGood = (nsat > static_cast<unsigned int>(Config::instance->gpsSatThreshold));
		const GpsSpeedEntry *latest = _gpsHistory.front();
		if (hasSats && (latest == NULL || latest->timestamp != gpsLoc.timestamp)) {
			double speed = (gpsLoc.speed != -1.0)
				? gpsLoc.speed : Config::instance->maxVelocity;
			GpsSpeedEntry entry(speed, gpsLoc.timestamp);
			if (_logger.isDebugEnabled()) {
				_logger.debug("adding to gps history: %s", entry.toString().c_str());
			}
			_gpsHistory.pushFront(entry);
		}
		_gpsHistory.expire(now);
		if (_gpsStateChangeTime == kInvalidTimestamp ||
			_isGpsFix != isFix || _isGpsGood != isGood) {
			_logger.debug(
				"gps state changed from isFix = %d, isGood = %d to isFix = %d, isGood = %d",
				_isGpsFix, _isGpsGood, isFix, isGood);
			_isGpsFix = isFix;
			_isGpsGood = isGood;
			if (isFix) {
				_logger.debug("saving time of current fix");
				updateTimestamp(_gpsStateChangeTime, gpsLoc.timestamp);
			} else if (_lastGpsFixTime == kInvalidTimestamp) {
				_logger.debug("saving current time for no-fix since there is no previous fix");
				updateTimestamp(_gpsStateChangeTime, now);
			} else {
				_logger.debug("using time just past the last fix for no fix");
				long delta = static_cast<long>(now - _lastGpsFixTime) - 1;
				long zero = 0;
				_gpsStateChangeTime = now - static_cast<unsigned long>(std::max(delta, zero));
			}
			if (isGood) {
				_gpsNotGoodStartTime = kInvalidTimestamp;
			} else if (_gpsNotGoodStartTime == kInvalidTimestamp) {
				updateTimestamp(_gpsNotGoodStartTime, now);
			}
		}
		if (gpsChosen && isWifiActiveNotLongPeriod()) {
			if (_gpsChosenStartTime == kInvalidTimestamp)
				updateTimestamp(_gpsChosenStartTime, now);
		} else {
			_gpsChosenStartTime = kInvalidTimestamp;
		}
		_lastGpsFixTime = gpsLoc.isNull() ? kInvalidTimestamp : gpsLoc.timestamp;
	}

	/* 0x81055484 */
	void changeWifiPeriod(long period, const unsigned long &now)
	{
		if (_logger.isInfoEnabled()) {
			_logger.info("changing wifi period from %s to %s",
				formatWifiPeriod(_wifiPeriod).c_str(),
				formatWifiPeriod(period).c_str());
		}
		_wifiPeriod = period;
		updateTimestamp(_wifiPeriodChangeTime, now);
		_wpsScanCount = 0;
	}

	/* 0x8105551c */
	bool isGpsChosenFor(unsigned long periodMs, const unsigned long &now) const
	{
		if (_gpsChosenStartTime != kInvalidTimestamp) {
			long elapsed = static_cast<long>(now - _gpsChosenStartTime);
			if (elapsed > 0)
				return static_cast<unsigned long>(elapsed) >= (periodMs - 100);
		}
		return false;
	}

	/* 0x81055570 */
	bool hasFewGpsFixes(unsigned long periodMs, unsigned int minFixes,
		const unsigned long &now) const
	{
		unsigned int count = 0;
		_gpsHistory.countRecent(periodMs - 100, now, count);
		return count < minFixes;
	}

	/* 0x810555b0 */
	void updateWifiPeriod(const unsigned long &now)
	{
		if (_wifiPeriod == -1)
			return;
		if (_wifiPeriod == 10000) {
			if (_hasWpsFix) {
				if (hasFewGpsFixes(20000, 4, now)) {
					_logger.debug("changing from long period to fast scan because wps fix was obtained with bad gps");
					changeWifiPeriod(1000, now);
				} else {
					_logger.debug("changing from long period to user period because wps fix was obtained and gps isn't bad");
					changeWifiPeriod(-1, now);
				}
			}
		} else if (_wifiPeriod == 5000) {
			if (_gpsNeeded) {
				if (!isGpsChosenFor(60000, now)) {
					_logger.debug("changing to user period from medium period because gps is no longer consistently chosen over wps");
					changeWifiPeriod(-1, now);
				}
			} else if (!_isWpsStationary) {
				_logger.debug("changing to user period from medium period because got non-stationary");
				changeWifiPeriod(-1, now);
			}
		} else if (_wifiPeriod == 1000) {
			if (hasElapsed(5000, _wifiPeriodChangeTime, now) || _wpsScanCount >= 4) {
				_logger.debug("changing to user period after fast scan is complete");
				changeWifiPeriod(-1, now);
			}
		}
	}

	/* 0x810556b0 */
	bool isGpsGoodFor(unsigned long periodMs, const Location &gpsLoc) const
	{
		if (_isGpsGood) {
			long elapsed = static_cast<long>(gpsLoc.timestamp - _gpsStateChangeTime);
			if (elapsed > 0)
				return static_cast<unsigned long>(elapsed) >= (periodMs - 100);
		}
		return false;
	}

	/* 0x810556d4 */
	void turnWifiOff(const unsigned long &now)
	{
		if (_logger.isInfoEnabled()) {
			_logger.info("turning wifi off (period was %s)",
				formatWifiPeriod(_wifiPeriod).c_str());
		}
		_wifiPeriod = 0;
		updateTimestamp(_wifiPeriodChangeTime, now);
		_wpsScanCount = 0;
		_wpsHistory.clear();
		_isWpsStationary = false;
		_hasWpsFix = false;
	}

	/* 0x81055848 */
	WpsHistoryEntry sumWpsHistory(unsigned long periodMs, unsigned int minEntries,
		const unsigned long &now) const
	{
		WpsHistoryEntry acc;
		_wpsHistory.accumulateRecent(periodMs - 100, minEntries, now, acc);
		return acc;
	}

	/* 0x810558bc */
	bool isLowSpeedGps(unsigned long periodMs, unsigned int minSamples,
		const unsigned long &now) const
	{
		GpsSpeedEntry acc;
		_gpsHistory.accumulateRecent(periodMs, now, acc);
		if (acc.count >= minSamples)
			return (acc.speed / static_cast<double>(acc.count)) <= (20.0 / 9.0);
		return false;
	}

	/* 0x8105594c */
	bool isNoGpsFixFor(unsigned long periodMs, const unsigned long &now) const
	{
		if (!_isGpsFix) {
			long elapsed = static_cast<long>(now - _gpsStateChangeTime);
			if (elapsed > 0)
				return static_cast<unsigned long>(elapsed) >= (periodMs - 100);
		}
		return false;
	}

	/* 0x81055970 */
	bool hasGoodWpsHistory(unsigned long periodMs, unsigned int minEntries,
		const unsigned long &now) const
	{
		WpsHistoryEntry acc = sumWpsHistory(periodMs, minEntries, now);
		if (acc.count != 0 && (acc.hpe / acc.count) < 150)
			return ((acc.nap + acc.count - 1) / acc.count) > 3;
		return false;
	}

	/* 0x810559cc */
	void turnGpsOff()
	{
		_logger.info("turning gps off");
		_gpsNeeded = false;
		resetGpsTracking();
		_wpsHistory.clear();
	}

	/* 0x810559f4 */
	void updateBothOn(bool isWifiConnected, const Location &gpsLoc,
		const unsigned long &now)
	{
		_logger.debug("updateBothOn");
		if (isGpsGoodFor(5000, gpsLoc)) {
			_logger.debug("turning wifi off because of good gps");
			turnWifiOff(now);
			return;
		}
		if (_wifiPeriod != 10000) {
			WpsHistoryEntry sum = sumWpsHistory(10000, 4, now);
			if (sum.count != 0 && sum.nap == 0 && isLowSpeedGps(5000, 2, now)) {
				_logger.debug("lowering wifi scan rate because of low speed gps and no wps");
				changeWifiPeriod(10000, now);
				return;
			}
		}
		if (_wifiPeriod != 10000) {
			WpsHistoryEntry sum = sumWpsHistory(20000, 4, now);
			if (sum.count != 0 && sum.nap == 0) {
				_logger.debug("lowering wifi scan rate because of no wps for a long time");
				changeWifiPeriod(10000, now);
				return;
			}
		}
		if (isNoGpsFixFor(20000, now)) {
			WpsHistoryEntry sum = sumWpsHistory(20000, 4, now);
			if (sum.count != 0 && sum.stationary == sum.count &&
				hasGoodWpsHistory(20000, 4, now)) {
				_logger.debug("turning gps off and using medium wifi scan rate because of no gps fix and wps stationary");
				turnGpsOff();
				changeWifiPeriod(5000, now);
				return;
			}
			if (isWifiConnected && hasGoodWpsHistory(20000, 1, now)) {
				_logger.debug("turning gps off because no gps fix and associated");
				turnGpsOff();
				return;
			}
		}
		if (_wifiPeriod == -1 && isGpsChosenFor(60000, now)) {
			_logger.debug("switching to medium wifi scan rate because of gps consistently chosen for a long time");
			changeWifiPeriod(5000, now);
		}
	}

	/* 0x81055bf8 */
	void turnGpsOn()
	{
		_logger.info("turning gps on");
		_gpsNeeded = true;
		resetGpsTracking();
		_wpsHistory.clear();
	}

	/* 0x81055c20 */
	bool isWpsNonStationary(unsigned long periodMs, unsigned int minEntries,
		const unsigned long &now) const
	{
		WpsHistoryEntry sum = sumWpsHistory(periodMs, minEntries, now);
		if (sum.count != 0)
			return (2 * sum.stationary) < sum.count;
		return false;
	}

	/* 0x81055c68 */
	void updateOnlyWifiOn(bool hasWpsFix, bool isWifiConnected,
		const unsigned long &now)
	{
		_logger.debug("updateOnlyWifiOn");
		if (_startupCheckTime != kInvalidTimestamp) {
			unsigned int numScans = static_cast<unsigned int>(_wpsHistory.size());
			WpsHistoryEntry sum = _wpsHistory.sumAll();
			if (numScans >= 3 || hasElapsed(5001, _startupCheckTime, now)) {
				_logger.debug("performing one time start-up checks");
				_startupCheckTime = kInvalidTimestamp;
				if (numScans == 0) {
					_logger.debug("turning gps on from one time start-up checks");
					turnGpsOn();
				} else {
					unsigned int avgHpe = sum.hpe / numScans;
					unsigned int avgAps = (sum.numScannedAPs + numScans - 1) / numScans;
					_logger.debug("num scans = %u, average APs = %u, average HPE = %u",
						numScans, avgAps, avgHpe);
					if ((avgAps <= 18 || avgHpe >= 75) &&
						(!isWifiConnected || avgAps <= 8 || avgHpe >= 100)) {
						_logger.debug("turning gps on from one time start-up checks");
						turnGpsOn();
					}
				}
			} else if (numScans != 0 && ((sum.numScannedAPs + numScans - 1) / numScans) <= 1) {
				_startupCheckTime = kInvalidTimestamp;
				_logger.debug("turning gps on because of poor wifi scan at start-up");
				turnGpsOn();
			}
		} else {
			if (!hasWpsFix) {
				_logger.debug("turning gps on from no wps fix");
				turnGpsOn();
			} else if (isWpsNonStationary(10000, 4, now)) {
				_logger.debug("turning gps on from non-stationary wps");
				turnGpsOn();
			}
		}
	}

	/* 0x81055dcc */
	__attribute__((noinline)) bool isGpsNotGoodFor(
		unsigned long periodMs, const unsigned long &now) const
	{
		if (_gpsNotGoodStartTime != kInvalidTimestamp) {
			long elapsed = static_cast<long>(now - _gpsNotGoodStartTime);
			if (elapsed > 0)
				return static_cast<unsigned long>(elapsed) >= (periodMs - 100);
		}
		return false;
	}

	/* 0x81055df4 */
	void updateOnlyGpsOn(const unsigned long &now)
	{
		_logger.debug("updateOnlyGpsOn");
		unsigned int count = 0;
		_gpsHistory.countRecent(2900, now, count);
		if (count == 0) {
			_logger.debug("turning wifi on from gps with no satellites");
			turnWifiOn(1000, now);
		} else if (isGpsNotGoodFor(10000, now)) {
			_logger.debug("turning wifi on from poor gps");
			turnWifiOn(10000, now);
		}
	}

	Logger _logger;
	long _wifiPeriod;
	bool _gpsNeeded;
	unsigned int _wpsScanCount;
	bool _isWifiConnected;
	bool _wifiScanCompleted;
	unsigned int _numScannedAPs;
	bool _hasWpsFix;
	bool _isWpsStationary;
	bool _isGpsFix;
	bool _isGpsGood;
	unsigned long _lastGpsFixTime;
	unsigned long _lastUpdateTime;
	unsigned long _startupCheckTime;
	unsigned long _wifiPeriodChangeTime;
	unsigned long _gpsStateChangeTime;
	unsigned long _gpsChosenStartTime;
	unsigned long _gpsNotGoodStartTime;
	Location _lastGpsLocation;
	GpsSpeedHistory _gpsHistory;
	WpsHistory _wpsHistory;
};

/* size 0x1c, vtable 0x8107ea6c */
class BackgroundPowerManager : public PowerManager {
public:
	/* 0x81030894 */
	BackgroundPowerManager()
		: _logger("WPS.API.BackgroundPowerManager")
		, _gpsSearchStartTime(SPI::getTickCountMs())
		, _gpsAlignTime(kInvalidTimestamp)
		, _gpsTimeoutTime(kInvalidTimestamp)
	{
		onAdequateLocation();
		_userPeriod = 21000;
	}

	/* 0x81037368, 0x81037990 */
	virtual ~BackgroundPowerManager() {}

	/* 0x81037398 */
	virtual void reset()
	{
		onAdequateLocation();
	}

	/* 0x81037794 */
	virtual void align()
	{
		_gpsAlignTime = kInvalidTimestamp;
	}

	/* 0x810377a4 */
	virtual void onAlignedLocation(const unsigned long &alignTime)
	{
		_gpsAlignTime = alignTime + Config::instance->backgroundGpsStartDelay;
	}

	/* 0x810377bc */
	virtual unsigned long wifiPeriod(unsigned long timeBetweenSearches) const
	{
		return timeBetweenSearches;
	}

	/* 0x81037850 */
	virtual std::pair<bool, long> gpsPowerAction(long timeUntilNeeded,
		unsigned long timeBetweenSearches, const unsigned long &now)
	{
		if (_gpsAlignTime == kInvalidTimestamp) {
			_gpsAlignTime = now - (timeBetweenSearches - Config::instance->backgroundGpsStartDelay);
		}
		if (_gpsSearchStartTime == kInvalidTimestamp) {
			if (timeUntilGpsStart(timeUntilNeeded, timeBetweenSearches, now) <= 0) {
				_logger.debug("starting GPS search");
				_gpsSearchStartTime = now;
			}
		} else if (timeUntilGpsTimeout(now) > 0) {
			if (timeUntilNeeded + Config::instance->backgroundGpsStartDelay > 0) {
				_logger.debug("cancelling GPS search without changing alignment since it is no longer needed now");
				onAdequateLocation();
			}
		} else {
			_logger.debug("cancelling GPS search since it timed out");
			onAdequateLocation();
			_gpsTimeoutTime = now;
		}
		bool enable = (_gpsSearchStartTime != kInvalidTimestamp);
		long nextTime = enable
			? timeUntilGpsTimeout(now)
			: timeUntilGpsStart(timeUntilNeeded, timeBetweenSearches, now);
		return std::pair<bool, long>(enable, nextTime);
	}

	/* 0x81037950 */
	virtual bool shouldEnableAccelerometer(long) const
	{
		return false;
	}

	/* 0x81037954 */
	virtual bool allowNetworkRequests(long timeUntilNeeded) const
	{
		unsigned long pad = _userPeriod / 5;
		if (pad > static_cast<unsigned long>(Config::instance->networkAllowedPadding))
			pad = static_cast<unsigned long>(Config::instance->networkAllowedPadding);
		return timeUntilNeeded <= static_cast<long>(pad);
	}

	/* 0x81037984 */
	virtual long wifiScanDelay(long timeUntilNeeded) const
	{
		return timeUntilNeeded;
	}

	/* 0x810377c0 */
	virtual void onAdequateLocation()
	{
		if (_gpsSearchStartTime != kInvalidTimestamp) {
			_logger.debug("stopping GPS search");
			_gpsSearchStartTime = kInvalidTimestamp;
		}
	}

	/* 0x81037394 */
	virtual void setUserPeriod(unsigned long period)
	{
		_userPeriod = period;
	}

	/* 0x81037988 */
	virtual void setWifiConnected(bool) {}

	/* 0x8103798c */
	virtual void onWifiScanComplete(const std::vector<AP> *) {}

private:
	/* 0x810377f0 */
	long timeUntilGpsStart(long timeUntilNeeded, unsigned long timeBetweenSearches,
		const unsigned long &now) const
	{
		long a = timeUntilNeeded + Config::instance->backgroundGpsStartDelay;
		long b = static_cast<long>(timeBetweenSearches - (now - _gpsAlignTime));
		long res = (a < b) ? b : a;
		if (_gpsTimeoutTime != kInvalidTimestamp) {
			long c = static_cast<long>(Config::instance->backgroundGpsOffTime - (now - _gpsTimeoutTime));
			if (c > res)
				return c;
		}
		return res;
	}

	/* 0x81037838 */
	long timeUntilGpsTimeout(const unsigned long &now) const
	{
		return static_cast<long>(Config::instance->backgroundGpsTimeout - (now - _gpsSearchStartTime));
	}

	Logger _logger;
	unsigned long _gpsSearchStartTime;
	unsigned long _gpsAlignTime;
	unsigned long _gpsTimeoutTime;
	unsigned long _userPeriod;
};

/* PowerManagerWrapper referenced by XPSSwitchingAlgorithm and LocationDeterminationLocal */
struct PowerPolicy {
	Logger logger;
	TrackingState *trackingState;
	BackgroundPowerManager *periodicState;
	unsigned long lastPeriodicTime;
	unsigned long lastLocationTime;
	unsigned long scanSequenceStartTime;
	unsigned long activeScanStartTime;
	unsigned long lastWifiAlignmentTime;
	unsigned long lastActiveScanTime;
	unsigned long lastBackgroundScanTime;
	bool onExternalPower;
	bool onWifi;
	bool active;
	unsigned long trackingPeriod;
	unsigned long externalTimeBetweenSearches;
	unsigned long locationInterval;

	/* 0x810309f8 */
	PowerPolicy()
		: logger("WPS.API.PowerManagerWrapper")
		, trackingState(new TrackingState())
		, periodicState(new BackgroundPowerManager())
		, lastPeriodicTime(kInvalidTimestamp)
		, lastLocationTime(kInvalidTimestamp)
		, scanSequenceStartTime(kInvalidTimestamp)
		, activeScanStartTime(kInvalidTimestamp)
		, lastWifiAlignmentTime(kInvalidTimestamp)
		, lastActiveScanTime(kInvalidTimestamp)
		, lastBackgroundScanTime(kInvalidTimestamp)
		, onExternalPower(false)
		, onWifi(false)
		, active(false)
		, trackingPeriod(0)
		, externalTimeBetweenSearches(0x7fffffff)
		, locationInterval(0x7fffffff)
	{
		reset(true);
		setUserPeriod(0x7fffffff);
		setExternalTimeBetweenSearches(0x7fffffff);
		align();
	}

	/* 0x81030c90 */
	~PowerPolicy()
	{
		delete periodicState;
		delete trackingState;
	}

	/* 0x810308dc */
	void reset(bool clearActiveScan)
	{
		logger.debug("resetting power managers");
		if (clearActiveScan)
			activeScanStartTime = kInvalidTimestamp;
		trackingState->reset();
		periodicState->reset();
	}

	/* 0x81030924 */
	void setUserPeriod(unsigned long period)
	{
		if (trackingPeriod != period) {
			if (logger.isDebugEnabled())
				logger.debug("user period was updated from %lu to %lu", trackingPeriod, period);
			unsigned long maxTrack = static_cast<unsigned long>(Config::instance->maxTrackingPeriod);
			bool wasTracking = (trackingPeriod <= maxTrack);
			trackingPeriod = period;
			if (wasTracking != (period <= maxTrack))
				reset(false);
			trackingState->setUserPeriod(period);
			periodicState->setUserPeriod(period);
		}
	}

	/* 0x81030998 */
	void setExternalTimeBetweenSearches(unsigned long period)
	{
		if (logger.isDebugEnabled())
			logger.debug("external time between searches was updated from %lu to %lu",
				externalTimeBetweenSearches, period);
		externalTimeBetweenSearches = period;
	}

	void setExternalTimeUntilLocationNeeded(long val, const unsigned long &now)
	{
		if (logger.isDebugEnabled())
			logger.debug("external time until location needed was updated from %ld to %ld",
				static_cast<long>(locationInterval), val);
		locationInterval = static_cast<unsigned long>(val);
		lastLocationTime = now;
	}

	/* 0x810309c4 */
	void align()
	{
		logger.debug("aligning power managers");
		lastPeriodicTime = kInvalidTimestamp;
		lastWifiAlignmentTime = kInvalidTimestamp;
		scanSequenceStartTime = kInvalidTimestamp;
		trackingState->align();
		periodicState->align();
	}

	/* 0x81037a18 */
	void setPowerStatus(SPI::PowerStatus::State state)
	{
		if (logger.isDebugEnabled()) {
			const char *name = "";
			switch (state) {
			case SPI::PowerStatus::POWER_EXTERNAL: name = "EXTERNAL"; break;
			case SPI::PowerStatus::POWER_BATTERY: name = "BATTERY"; break;
			case SPI::PowerStatus::POWER_UNKNOWN: name = "UNKNOWN"; break;
			}
			logger.debug("power source was updated to %s", name);
		}
		onExternalPower = (state == SPI::PowerStatus::POWER_EXTERNAL);
	}

	/* 0x81037a70 */
	void setWifiConnected(bool connected)
	{
		if (connected != onWifi) {
			if (logger.isDebugEnabled())
				logger.debug("Wi-Fi connection state was updated from %d to %d",
					onWifi ? 1 : 0, connected ? 1 : 0);
			onWifi = connected;
			trackingState->setWifiConnected(connected);
			periodicState->setWifiConnected(connected);
		}
	}

	/* 0x81033040 */
	PowerManager *activeState() const
	{
		if (trackingPeriod > static_cast<unsigned long>(Config::instance->maxTrackingPeriod))
			return periodicState;
		return trackingState;
	}

	/* 0x81032f34 */
	long timeUntilPeriodicLocation(const unsigned long &now) const
	{
		if (onExternalPower || lastPeriodicTime == kInvalidTimestamp)
			return -1073741824;
		return static_cast<long>(trackingPeriod - (now - lastPeriodicTime));
	}

	/* 0x81032f5c */
	long externalTimeUntilLocationNeeded(const unsigned long &now) const
	{
		if (lastLocationTime == kInvalidTimestamp)
			return 0x7fffffff;
		return static_cast<long>(locationInterval - (now - lastLocationTime));
	}

	/* 0x81033cec */
	long timeUntilLocationNeeded(const unsigned long &now) const
	{
		long periodic = timeUntilPeriodicLocation(now);
		long needed = externalTimeUntilLocationNeeded(now);
		long minVal = (periodic > needed) ? needed : periodic;
		if (logger.isDebugEnabled())
			logger.debug("time until location needed is %ld", minVal);
		return minVal;
	}

	/* 0x81032fa0 */
	unsigned long timeBetweenSearches(const unsigned long &now) const
	{
		long internalNeeded = timeUntilPeriodicLocation(now);
		long externalNeeded = externalTimeUntilLocationNeeded(now);
		long zero = 0;
		std::pair<long, unsigned long> a(std::max(internalNeeded, zero), trackingPeriod);
		std::pair<long, unsigned long> b(externalNeeded < 0 ? 0 : externalNeeded, externalTimeBetweenSearches);
		unsigned long res = (b < a) ? b.second : a.second;
		if (logger.isDebugEnabled()) {
			logger.debug("internal time until location needed is %ld", internalNeeded);
			logger.debug("external time until location needed is %ld", externalNeeded);
			logger.debug("time between searches is %lu", res);
		}
		return res;
	}

	/* 0x8103305c */
	unsigned long wifiPeriod(const unsigned long &now) const
	{
		unsigned long tbs = timeBetweenSearches(now);
		unsigned long period = activeState()->wifiPeriod(tbs);
		if (onExternalPower) {
			unsigned long extPeriod = (trackingPeriod > static_cast<unsigned long>(Config::instance->maxTrackingPeriod))
				? static_cast<unsigned long>(Config::instance->extPowerBackgroundWifiPeriod)
				: static_cast<unsigned long>(Config::instance->extPowerTrackingWifiPeriod);
			if (extPeriod > tbs)
				extPeriod = tbs;
			if (period == 0 || extPeriod < period)
				return extPeriod;
		}
		return period;
	}

	/* 0x810330b0 */
	void stopScanSequence(const unsigned long &now)
	{
		logger.debug("stopping scan sequence");
		if (scanSequenceStartTime == kInvalidTimestamp) {
			logger.debug("no scan sequence in progress");
			return;
		}
		lastWifiAlignmentTime = scanSequenceStartTime;
		scanSequenceStartTime = kInvalidTimestamp;
		unsigned long elapsed = now - lastWifiAlignmentTime;
		if (elapsed > wifiPeriod(now)) {
			if (logger.isDebugEnabled())
				logger.debug("scan sequence took longer than a period, so realigning to current time: %lu",
					now - lastWifiAlignmentTime);
			lastWifiAlignmentTime = kInvalidTimestamp;
		}
	}

	/* 0x81033130 */
	void onLocation(const Location &loc, const unsigned long &now)
	{
		if (!loc.isValid() || !loc.isHighConfidence()) {
			logger.debug("ignoring inadequate location");
			return;
		}
		if (loc.nap > 0
			&& lastBackgroundScanTime != kInvalidTimestamp
			&& static_cast<long>(loc.timestamp - lastBackgroundScanTime) <= 0
			&& (lastActiveScanTime == kInvalidTimestamp
				|| static_cast<long>(lastBackgroundScanTime - lastActiveScanTime) < 0)) {
			logger.debug("received adequate background WPS location, so aligning to it");
			stopScanSequence(now);
			lastPeriodicTime = loc.timestamp;
			lastWifiAlignmentTime = loc.timestamp;
		} else if (loc.nap > 0) {
			logger.debug("received adequate active WPS location, so keeping same alignment");
			lastPeriodicTime = lastWifiAlignmentTime;
		} else {
			if (trackingPeriod > static_cast<unsigned long>(Config::instance->maxTrackingPeriod))
				stopScanSequence(now);
			if (lastWifiAlignmentTime == kInvalidTimestamp) {
				logger.debug("received adequate active GPS location and aligning to it since no saved alignment");
				lastPeriodicTime = loc.timestamp;
				lastWifiAlignmentTime = loc.timestamp;
			} else {
				logger.debug("received adequate active GPS location and keeping same alignment");
				lastPeriodicTime = lastWifiAlignmentTime;
			}
		}
		trackingState->onAdequateLocation();
		periodicState->onAdequateLocation();
		trackingState->onAlignedLocation(lastWifiAlignmentTime);
		periodicState->onAlignedLocation(lastWifiAlignmentTime);
	}

	/* 0x81033d48 */
	long timeToNextWifiScan(const unsigned long &now) const
	{
		unsigned long period = wifiPeriod(now);
		if (logger.isDebugEnabled())
			logger.debug("current Wi-Fi period: %ld", static_cast<long>(period));
		if (period == 0) {
			logger.debug("Wi-Fi is disabled, so using maximum time to next Wi-Fi scan");
			return 0x7fffffff;
		}
		long delay = activeState()->wifiScanDelay(timeUntilLocationNeeded(now));
		long fromAlign = 0;
		if (lastWifiAlignmentTime != kInvalidTimestamp)
			fromAlign = static_cast<long>(period - (now - lastWifiAlignmentTime));
		long next = std::max(delay, fromAlign);
		if (next < 0)
			next %= static_cast<long>(period);
		logger.debug("time to next Wi-Fi scan: %ld", next);
		return next;
	}

	/* 0x81033e0c */
	std::pair<int, long> wifiPowerAction(const unsigned long &now)
	{
		if (onExternalPower) {
			logger.debug("enable Wi-Fi because on external power");
			return std::pair<int, long>(1, 0x7fffffff);
		}
		long nextScan = timeToNextWifiScan(now);
		long changeTime = Config::instance->wifiStateChangeTime;
		long timeToEnable = nextScan - changeTime;
		if (timeToEnable <= 0) {
			logger.debug("enable Wi-Fi because next scan is soon");
			return std::pair<int, long>(1, 0x7fffffff);
		}
		if (nextScan <= 3 * changeTime) {
			logger.debug("leave Wi-Fi state the same (time to enable: %ld)", timeToEnable);
			return std::pair<int, long>(-1, timeToEnable);
		}
		logger.debug("disable Wi-Fi because next scan is far away (time to enable: %ld)", timeToEnable);
		scanSequenceStartTime = kInvalidTimestamp;
		activeScanStartTime = kInvalidTimestamp;
		return std::pair<int, long>(0, timeToEnable);
	}

	/* 0x81034044 */
	std::pair<int, long> gpsPowerAction(const unsigned long &now)
	{
		if (onExternalPower) {
			logger.debug("enable GPS because on external power");
			return std::pair<int, long>(1, 0x7fffffff);
		}
		std::pair<bool, long> action = activeState()->gpsPowerAction(
			timeUntilLocationNeeded(now), timeBetweenSearches(now), now);
		if (action.first) {
			logger.debug("enable GPS (time to disable: %ld)", action.second);
			return std::pair<int, long>(1, action.second);
		}
		logger.debug("disable GPS (time to enable: %ld)", action.second);
		return std::pair<int, long>(0, action.second);
	}

	/* 0x810341e8 */
	bool shouldEnableAccelerometer(const unsigned long &now) const
	{
		if (activeState()->shouldEnableAccelerometer(timeUntilLocationNeeded(now))) {
			logger.debug("enable accelerometer");
			return true;
		}
		logger.debug("disable accelerometer");
		return false;
	}

	/* 0x81035c70 */
	void onWifiScanComplete(const std::vector<AP> *aps, const unsigned long &now)
	{
		trackingState->onWifiScanComplete(aps);
		periodicState->onWifiScanComplete(aps);
		unsigned long prevActiveStart = activeScanStartTime;
		activeScanStartTime = kInvalidTimestamp;
		if (aps != 0) {
			unsigned long scanTime = aps->empty() ? now : getNewestAP(*aps).timestamp;
			if (scanSequenceStartTime == kInvalidTimestamp) {
				logger.debug("successful background scan completed");
				lastBackgroundScanTime = scanTime;
			} else {
				logger.debug("successful active scan completed");
				lastActiveScanTime = scanTime;
			}
			stopScanSequence(now);
		} else if (prevActiveStart == kInvalidTimestamp) {
			logger.debug("failed background scan completed");
		} else {
			logger.debug("failed active scan completed");
			if (scanSequenceStartTime == kInvalidTimestamp) {
				logger.debug("no scan sequence in progress since a realignment occurred");
			} else {
				unsigned long retryDelay = std::max(0UL,
					std::min(1000UL, timeBetweenSearches(now)) - (now - prevActiveStart));
				unsigned long nextNeeded = static_cast<unsigned long>(
					std::max(0L, timeToNextWifiScan(now)));
				unsigned long period = wifiPeriod(now);
				if (nextNeeded <= retryDelay && period != 0) {
					if ((now - scanSequenceStartTime) <= static_cast<unsigned long>(Config::instance->maxFailedScanTime)) {
						if (logger.isDebugEnabled())
							logger.debug("scheduling next scan to occur in %lu ms", retryDelay);
						lastWifiAlignmentTime = now - (period - retryDelay);
					} else {
						logger.warn("wifi scans failed for too much time");
						stopScanSequence(now);
					}
				} else {
					logger.debug("cancelling scan sequence without changing alignment since scan is no longer needed right away");
					scanSequenceStartTime = kInvalidTimestamp;
				}
			}
		}
	}

	/* 0x81035f88 */
	bool shouldStartWifiScan(const unsigned long &now)
	{
		if (activeScanStartTime != kInvalidTimestamp) {
			if (logger.isDebugEnabled())
				logger.debug("a Wi-Fi scan is in progress: %lu", now - activeScanStartTime);
			return false;
		}
		long next = timeToNextWifiScan(now);
		if (next > 0) {
			logger.debug("Wi-Fi scan is not needed yet");
			return false;
		}
		logger.debug("a Wi-Fi scan is needed");
		activeScanStartTime = now;
		if (scanSequenceStartTime == kInvalidTimestamp) {
			long elapsed = -next;
			logger.debug("starting new Wi-Fi scan sequence with initial elapsed of %ld", elapsed);
			scanSequenceStartTime = now - static_cast<unsigned long>(elapsed);
		}
		return true;
	}

	/* 0x810379a8 */
	bool allowNetworkRequests(const unsigned long &now) const
	{
		if (onExternalPower && onWifi) {
			logger.debug("allow network requests because on external power and connected over Wi-Fi");
			return true;
		}
		PowerManager *state = activeState();
		long untilNeeded = timeUntilLocationNeeded(now);
		bool allowed = state->allowNetworkRequests(untilNeeded);
		if (logger.isDebugEnabled())
			logger.debug("%s network requests", allowed ? "allow" : "disallow");
		return allowed;
	}
};

/* size 0x60 */
class StationarySmoothing {
public:
	/* 0x81053bdc */
	StationarySmoothing()
		: _logger("WPS.API.StationarySmoothing")
		, _cachedLocation()
		, _lastValidTime(kInvalidTimestamp)
		, _startupTime(kInvalidTimestamp)
	{
	}

	/* 0x81053a0c */
	__attribute__((noinline)) ~StationarySmoothing() {}

	void reset()
	{
		_cachedLocation = Location();
		_lastValidTime = kInvalidTimestamp;
		_startupTime = kInvalidTimestamp;
	}

	/* 0x810560b0 */
	Location smooth(std::auto_ptr<bool> isStationary, const Location &loc,
		const unsigned long &now)
	{
		if (_cachedLocation.isValid())
			_lastValidTime = _cachedLocation.timestamp;
		if (!loc.isValid()) {
			_logger.debug("got no location");
			_cachedLocation.reset();
			return loc;
		}
		if (isStationary.get() != NULL) {
			if (_startupTime != kInvalidTimestamp) {
				_logger.debug("got known stationary value");
				leaveStartupMode();
			}
		} else {
			_logger.debug("stationary value is unknown");
			if (!inStartupMode(now)) {
				_logger.debug("not in startup mode");
				_cachedLocation.reset();
				return loc;
			}
			_logger.debug("considering unknown as stationary in startup mode");
			isStationary.reset(new bool(true));
			if (_cachedLocation.isValid() && (now - _cachedLocation.timestamp) >= 20000) {
				_logger.debug("discarding last location since it is too old");
				_cachedLocation.reset();
			}
		}
		if (!(*isStationary)) {
			_logger.debug("not stationary");
			_cachedLocation.reset();
			return loc;
		}
		if (!_cachedLocation.isValid()) {
			_logger.debug("got first stationary location");
			_cachedLocation = loc;
			return _cachedLocation;
		}
		if (isGpsOnlyLocation(loc) && isGpsOnlyLocation(_cachedLocation)) {
			_logger.debug("both new and cached are GPS locations");
			_cachedLocation = loc;
			return _cachedLocation;
		}
		double cachedHpe = _cachedLocation.hpe;
		double newHpe = loc.hpe;
		double dist = distance(_cachedLocation.latitude, _cachedLocation.longitude,
			loc.latitude, loc.longitude);
		if (dist <= cachedHpe + newHpe) {
			_logger.debug("new location overlaps the cached one");
			uint16_t maxNcell = std::max(loc.ncell, _cachedLocation.ncell);
			Location result;
			if (cachedHpe > newHpe) {
				_cachedLocation = loc;
				result = _cachedLocation;
				_logger.info("reporting new location because smaller HPE");
			} else if (dist + cachedHpe > newHpe && (now - _cachedLocation.timestamp) >= 15000) {
				_cachedLocation = loc;
				result = _cachedLocation;
				_logger.info("reporting new location because last location is too old");
			} else {
				if (loc.speed != -1.0)
					_cachedLocation.speed = loc.speed;
				result = _cachedLocation;
				result.timestamp = loc.timestamp;
				_logger.info("reporting cached location as new");
			}
			_cachedLocation.ncell = maxNcell;
			result.ncell = maxNcell;
			return result;
		}
		_logger.debug("new location doesn't overlap the cached one");
		unsigned long age = now - _cachedLocation.timestamp;
		if (age >= 15000) {
			_logger.info("reporting new location (%lu ms old)", age);
			_cachedLocation = loc;
			return _cachedLocation;
		}
		if (loc.nsat > 0) {
			_logger.info("reporting new location (with %u sats)",
				static_cast<unsigned int>(loc.nsat));
			_cachedLocation = loc;
			return _cachedLocation;
		}
		if (_cachedLocation.nsat > 0) {
			_logger.info("reporting previous location (with %u sats)",
				static_cast<unsigned int>(_cachedLocation.nsat));
			return _cachedLocation;
		}
		if (loc.ncell > 0) {
			_logger.info("reporting new location (with %u cells)",
				static_cast<unsigned int>(loc.ncell));
			_cachedLocation = loc;
			return _cachedLocation;
		}
		if (_cachedLocation.ncell > 0) {
			_logger.info("reporting previous location (with %u cells)",
				static_cast<unsigned int>(_cachedLocation.ncell));
			return _cachedLocation;
		}
		if (loc.nap >= 3 || (_cachedLocation.nap < 3 && loc.nap > _cachedLocation.nap)) {
			_logger.info("reporting new location (with %u aps)",
				static_cast<unsigned int>(loc.nap));
			_cachedLocation = loc;
			return _cachedLocation;
		}
		_logger.info("reporting previous location (with %u aps)",
			static_cast<unsigned int>(_cachedLocation.nap));
		return _cachedLocation;
	}

private:
	/* 0x81055fdc */
	void leaveStartupMode()
	{
		_logger.debug("leaving startup mode");
		_startupTime = kInvalidTimestamp;
	}

	/* 0x81055ffc */
	void enterStartupMode(const unsigned long &now)
	{
		_logger.debug("entering startup mode");
		_startupTime = now;
	}

	/* 0x81056018 */
	bool inStartupMode(const unsigned long &now)
	{
		if (_startupTime != kInvalidTimestamp && (now - _startupTime) >= 20000) {
			_logger.debug("startup mode expired");
			leaveStartupMode();
		}
		if (_startupTime == kInvalidTimestamp) {
			if (_lastValidTime == kInvalidTimestamp || (now - _lastValidTime) >= 20000) {
				_logger.debug("last location was too long ago (or never)");
				enterStartupMode(now);
			}
		}
		return _startupTime != kInvalidTimestamp;
	}

	Logger _logger;
	Location _cachedLocation;
	unsigned long _lastValidTime;
	unsigned long _startupTime;
};

/* vtable 0x810832d0, size 0x170 */
class XPSSwitchingAlgorithm : public LocationAlgorithm {
public:
	enum Decision {
		DECISION_RAW_GPS = 0,
		DECISION_SMOOTHED_GPS = 1,
		DECISION_WPS = 2,
		DECISION_XPS = 3,
		DECISION_NONE = 4
	};

	/* 0x8101dfb0 */
	explicit XPSSwitchingAlgorithm(PowerPolicy *powerPolicy);

	/* 0x810565b4 / 0x8105660c */
	virtual ~XPSSwitchingAlgorithm() {}

	/* 0x8101f41a */
	virtual int determineLocation(const std::vector<AP> &aps,
		const APResults &apResults,
		const std::vector<SPI::CellTower> &cells,
		const std::vector<CellLocation> &cellLocations,
		const SPI::GPSData &gpsData,
		const std::vector<SPI::AccelerationSample> &accelSamples,
		bool trackingMode,
		const unsigned long &now,
		Location &out);

	/* 0x8101f9ae */
	virtual void injectLocation(const Location &loc);

	/* 0x8101fa90 */
	virtual void reset();

private:
	/* 0x8101e0a2 */
	void injectLocationToHistory(const unsigned long &now, const Location &loc);

	/* 0x8101e192 */
	int reportXPS(const Location &wpsLoc, const Location &gpsLoc,
		bool trackingMode, const unsigned long &now, Location &out);

	/* 0x8101e392 */
	int reportWPS(const Location &wpsLoc, const Location &gpsLoc,
		unsigned int numScannedAPs, bool trackingMode,
		const unsigned long &now, Location &out);

	/* 0x8101e5c0 */
	void adjustUntrustworthyGpsHpe(Location &gpsLoc) const;

	/* 0x8101e628 */
	int reportSmoothedGPS(const Location &gpsLoc, bool trackingMode,
		const unsigned long &now, Location &out);

	/* 0x8101e86e */
	void clearHistoryIfExtrapolated();

	/* 0x8101e8f8 */
	int reportRawGPS(const Location &gpsLoc, bool trackingMode,
		const unsigned long &now, Location &out);

	/* 0x8101e9a8 */
	int reportLocation(Decision decision, unsigned int numScannedAPs,
		int wpsReturnCode, const Location &wpsLoc, const Location &gpsLoc,
		bool trackingMode, const unsigned long &now, Location &out);

	/* 0x8101ea5c */
	bool isGpsFarFromWps(const unsigned long &now,
		const Location &wpsLoc, const Location &gpsLoc) const;

	/* 0x8101eace */
	Location lastWifiLocation(unsigned long maxAge, const unsigned long &now) const;

	/* 0x8101eb48 */
	Decision decideLocation(unsigned int numScannedAPs,
		const Location &wpsLoc, const Location &gpsLoc,
		const unsigned long &now) const;

	/* 0x8101ede2 */
	void addGpsToHistory(const Location &gpsLoc);

	/* 0x8101efe8 */
	const std::vector<APLocation> &selectVenueOrNormalAPs(
		const std::vector<AP> &aps, APResults &results) const;

	/* 0x8101f150 */
	void mergeUserAPs(APResults &results) const;

	Logger _logger;
	Location _injectedLocation;
	MotionDetector _motion;
	LocationHistory _locationHistory;
	LocationQueue _gpsHistory;
	LocationSmoother _smoother;
	StationarySmoothing _stationarySmoothing;
	WPSAlgorithm _wpsAlgorithm;
	unsigned long _lastGoodGpsTime;
	PowerPolicy *_powerPolicy;
};

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::WpsHistoryEntry)
SKYHOOK_INLINE_ALLOC(WPS::GpsSpeedEntry)

#endif /* SKYHOOK_XPS_SWITCHING_ALGORITHM_H */
