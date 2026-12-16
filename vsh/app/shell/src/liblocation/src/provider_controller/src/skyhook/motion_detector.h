#ifndef SKYHOOK_MOTION_DETECTOR_H
#define SKYHOOK_MOTION_DETECTOR_H

#include "config.h"
#include "xml_protocol.h"

#include <list>
#include <map>
#include <stdint.h>
#include <vector>

namespace WPS {
class APPowerHistory;
}

namespace std {
template <>
inline __attribute__((noinline))
_Tree<_Tmap_traits<WPS::MAC, WPS::APPowerHistory *, less<WPS::MAC>,
	allocator<pair<const WPS::MAC, WPS::APPowerHistory *> >, false> >::_Nodeptr
_Tree<_Tmap_traits<WPS::MAC, WPS::APPowerHistory *, less<WPS::MAC>,
	allocator<pair<const WPS::MAC, WPS::APPowerHistory *> >, false> >::_Lbound(
	const WPS::MAC &keyval)
{
	_Nodeptr pnode = this->_Root();
	_Nodeptr wherenode = this->_Myhead;
	while (!this->_Isnil(pnode)) {
		if (this->comp(this->_Key(pnode), keyval)) {
			pnode = this->_Right(pnode);
		} else {
			wherenode = pnode;
			pnode = this->_Left(pnode);
		}
	}
	return wherenode;
}

template <>
inline __attribute__((noinline))
_Tree<_Tmap_traits<WPS::MAC, WPS::APPowerHistory *, less<WPS::MAC>,
	allocator<pair<const WPS::MAC, WPS::APPowerHistory *> >, false> >::iterator
_Tree<_Tmap_traits<WPS::MAC, WPS::APPowerHistory *, less<WPS::MAC>,
	allocator<pair<const WPS::MAC, WPS::APPowerHistory *> >, false> >::lower_bound(
	const WPS::MAC &keyval)
{
	_Nodeptr pnode = this->_Root();
	_Nodeptr wherenode = this->_Myhead;
	while (!this->_Isnil(pnode)) {
		if (this->comp(this->_Key(pnode), keyval)) {
			pnode = this->_Right(pnode);
		} else {
			wherenode = pnode;
			pnode = this->_Left(pnode);
		}
	}
	return iterator(wherenode, this);
}

template <>
inline __attribute__((noinline))
_Tree<_Tmap_traits<WPS::MAC, WPS::APPowerHistory *, less<WPS::MAC>,
	allocator<pair<const WPS::MAC, WPS::APPowerHistory *> >, false> >::iterator
_Tree<_Tmap_traits<WPS::MAC, WPS::APPowerHistory *, less<WPS::MAC>,
	allocator<pair<const WPS::MAC, WPS::APPowerHistory *> >, false> >::find(
	const WPS::MAC &keyval)
{
	_Nodeptr wherenode = this->_Lbound(keyval);
	if (this->_Isnil(wherenode) || this->comp(keyval, this->_Key(wherenode)))
		return this->end();
	return iterator(wherenode, this);
}
} /* namespace std */

namespace WPS {

/* 0x8105b57c, 0x8105b7c0 */
template <typename T>
double computeVariance(const std::vector<T> &values)
{
	if (values.empty())
		return 0.0;
	double mean = 0.0;
	double sumSqDiff = 0.0;
	int count = 0;
	for (typename std::vector<T>::const_iterator it = values.begin();
		it != values.end(); ++it) {
		++count;
		double x = static_cast<double>(*it);
		double delta = x - mean;
		mean += delta / static_cast<double>(count);
		sumSqDiff += delta * (x - mean);
	}
	return sumSqDiff / static_cast<double>(count);
}

/* 0x8105c518 */
inline double weightedAverage(const std::vector<double> &values,
	const std::vector<double> &weights)
{
	size_t n = values.size();
	double num = 0.0;
	for (size_t i = 0; i < n; ++i)
		num += values[i] * weights[i];
	double den = 0.0;
	for (std::vector<double>::const_iterator it = weights.begin();
		it != weights.end(); ++it) {
		den += *it;
	}
	return num / den;
}

/* size 0x10 */
class APPowerHistory {
public:
	/* 0x8105ba20 */
	explicit APPowerHistory(unsigned long windowMs)
		: _windowMs(windowMs)
		, _samples()
	{
	}

	/* 0x8105b98c */
	const AP &front() const { return _samples.front(); }
	/* 0x8105b9e0 */
	void pushFront(const AP &ap) { _samples.push_front(ap); }
	bool empty() const { return _samples.empty(); }
	size_t size() const { return _samples.size(); }

	/* 0x8105c088 */
	size_t expire(const unsigned long &now)
	{
		size_t removed = 0;
		while (!_samples.empty() && (now - _samples.back().timestamp) > _windowMs) {
			_samples.pop_back();
			++removed;
		}
		return removed;
	}

	/* 0x8105b75c */
	void collectPowers(unsigned long periodMs, const unsigned long &now,
		std::vector<int16_t> &out) const
	{
		for (std::list<AP>::const_iterator it = _samples.begin();
			it != _samples.end(); ++it) {
			if ((now - it->timestamp) > periodMs)
				break;
			out.push_back(it->rssi);
		}
	}

private:
	unsigned long _windowMs;
	std::list<AP> _samples;
};

/* size 0x24 */
class APObservationHistory {
public:
	typedef std::map<MAC, APPowerHistory *> APMap;

	explicit APObservationHistory(unsigned long windowMs)
		: _windowMs(windowMs)
		, _scanTimesWindow(windowMs)
		, _scanTimes()
		, _apMap()
		, _totalObservations(0)
	{
	}

	~APObservationHistory()
	{
		for (APMap::iterator it = _apMap.begin(); it != _apMap.end(); ++it)
			delete it->second;
	}

	/* 0x8105b96c */
	__attribute__((noinline)) APPowerHistory *findHistory(const MAC &mac)
	{
		APMap::iterator it = _apMap.find(mac);
		if (it != _apMap.end())
			return it->second;
		return 0;
	}

	/* 0x8105bf88 */
	bool addAP(const AP &ap)
	{
		APPowerHistory *hist = findHistory(ap.mac);
		if (hist != 0) {
			if (static_cast<long>(hist->front().timestamp - ap.timestamp) >= 0)
				return false;
			hist->pushFront(ap);
		} else {
			hist = new APPowerHistory(_windowMs);
			hist->pushFront(ap);
			_apMap[ap.mac] = hist;
		}
		++_totalObservations;
		return true;
	}

	/* 0x8105c110 */
	__attribute__((noinline)) size_t expireScanTimes(const unsigned long &now)
	{
		size_t removed = 0;
		while (!_scanTimes.empty() && (now - _scanTimes.back()) > _scanTimesWindow) {
			std::list<unsigned long>::iterator last = _scanTimes.end();
			--last;
			_scanTimes.erase(last);
			++removed;
		}
		return removed;
	}

	/* 0x8105c16c */
	void expire(const unsigned long &now)
	{
		APMap::iterator it = _apMap.begin();
		while (it != _apMap.end()) {
			APPowerHistory *hist = it->second;
			_totalObservations -= hist->expire(now);
			if (hist->empty()) {
				APMap::iterator toErase = it;
				++it;
				delete hist;
				_apMap.erase(toErase);
			} else {
				++it;
			}
		}
		expireScanTimes(now);
	}

	/* 0x8105c200 */
	void update(const std::vector<AP> &aps, const unsigned long &now,
		std::vector<AP> &outAdded)
	{
		for (std::vector<AP>::const_iterator it = aps.begin();
			it != aps.end(); ++it) {
			if (addAP(*it))
				outAdded.push_back(*it);
		}
		_scanTimes.push_front(now);
		expire(now);
	}

	size_t scanCount() const { return _scanTimes.size(); }
	size_t uniqueAPCount() const { return _apMap.size(); }
	size_t totalObservations() const { return _totalObservations; }
	const APMap &apMap() const { return _apMap; }

private:
	unsigned long _windowMs;
	unsigned long _scanTimesWindow;
	std::list<unsigned long> _scanTimes;
	APMap _apMap;
	size_t _totalObservations;
};

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline))
_List_buy<WPS::SPI::AccelerationSample, allocator<WPS::SPI::AccelerationSample> >::_Nodeptr
_List_buy<WPS::SPI::AccelerationSample, allocator<WPS::SPI::AccelerationSample> >::_Buynode(
	_Nodeptr next, _Nodeptr prev, const WPS::SPI::AccelerationSample &val)
{
	_Nodeptr pnode = this->_Buyheadnode();
	if (next != 0) {
		this->_Nextnode(pnode) = next;
		this->_Prevnode(pnode) = prev;
	}
	if (pnode != 0)
		new (&this->_Myval(pnode)) skyhook_detail::PlacementSlot<WPS::SPI::AccelerationSample>(val);
	return pnode;
}
} /* namespace std */

namespace WPS {

/* size 0x10 */
class AccelHistory {
public:
	explicit AccelHistory(unsigned long windowMs)
		: _windowMs(windowMs)
		, _samples()
	{
	}

	/* 0x8105c2cc */
	void addSample(const SPI::AccelerationSample &sample)
	{
		_samples.push_front(sample);
	}

	/* 0x8105c338 */
	size_t expire(const unsigned long &now)
	{
		size_t removed = 0;
		while (!_samples.empty() && (now - _samples.back().timestamp) > _windowMs) {
			_samples.pop_back();
			++removed;
		}
		return removed;
	}

	/* 0x8105b538 */
	void collectMagnitudes(std::vector<double> &out) const
	{
		for (std::list<SPI::AccelerationSample>::const_iterator it = _samples.begin();
			it != _samples.end(); ++it) {
			out.push_back(it->magnitude);
		}
	}

	size_t size() const { return _samples.size(); }

private:
	unsigned long _windowMs;
	std::list<SPI::AccelerationSample> _samples;
};

/* size 0x58 */
class MotionDetector {
public:
	/* 0x81053b10 */
	MotionDetector()
		: _logger("WPS.API.ScanObservation")
		, _apHistory(static_cast<unsigned long>(Config::instance->scanObservationPeriod))
		, _accelHistory(static_cast<unsigned long>(Config::instance->accelHistoryThreshold))
		, _powerStdDev(-1.0)
		, _apObsRatio(-1.0)
		, _accelVariance(-1.0)
	{
	}

	/* 0x810539b4 */
	__attribute__((noinline)) ~MotionDetector() {}

	/* 0x8102602c */
	void update(const std::vector<AP> &aps,
		const std::vector<SPI::AccelerationSample> &accelSamples,
		const unsigned long &now,
		std::vector<AP> &outAdded);

	/* 0x81026092 */
	bool hasStationaryEstimate() const;
	/* 0x810260ba */
	bool hasLowSpeedEstimate() const;
	/* 0x810260e2 */
	bool hasWalkingEstimate() const;
	/* 0x810260fa */
	bool isWalking() const;
	/* 0x81026114 */
	bool isStationary() const;
	/* 0x81026178 */
	bool isMovingSlowly() const;

private:
	/* 0x81025ebc */
	double computeAccelVariance() const;
	/* 0x81025f52 */
	double computeApObsRatio() const;
	/* 0x81025fa0 */
	double computePowerStdDev(const unsigned long &now) const;

	Logger _logger;
	APObservationHistory _apHistory;
	AccelHistory _accelHistory;
	double _powerStdDev;
	double _apObsRatio;
	double _accelVariance;
};

} /* namespace WPS */

#endif /* SKYHOOK_MOTION_DETECTOR_H */
