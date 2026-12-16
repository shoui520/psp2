#include "motion_detector.h"

#include <algorithm>

namespace std {
template <>
inline __attribute__((noinline)) void vector<short>::reserve(size_type count)
{
	if (capacity() < count) {
		if (max_size() < count)
			_Xlength_error("vector<T> too long");
		_Reallocate(count);
	}
}
} /* namespace std */

namespace WPS {

namespace {

struct PowerStdDevAccumulator {
	double *weightedSum;
	size_t *sampleCount;
	unsigned long periodMs;
	unsigned long now;

	PowerStdDevAccumulator(double *sum, size_t *count, unsigned long period, unsigned long ts)
		: weightedSum(sum)
		, sampleCount(count)
		, periodMs(period)
		, now(ts)
	{
	}

	/* 0x8105b828 */
	void addPowers(const std::vector<int16_t> &powers)
	{
		size_t n = powers.size();
		if (n > 1) {
			double sd = SPI::sqrt(computeVariance(powers));
			*sampleCount += n;
			*weightedSum += sd * static_cast<double>(n);
		}
	}

	inline __attribute__((always_inline)) void operator()(const APObservationHistory::APMap::value_type &entry)
	{
		std::vector<int16_t> powers;
		powers.reserve(entry.second->size());
		entry.second->collectPowers(periodMs, now, powers);
		addPowers(powers);
	}
};

} /* namespace */

/* 0x81025ebc */
double MotionDetector::computeAccelVariance() const
{
	size_t n = _accelHistory.size();
	if (n < static_cast<size_t>(Config::instance->minAccelSamples)) {
		_logger.debug("not enough acceleration samples (%zu) in history", n);
		return -1.0;
	}
	std::vector<double> mags;
	_accelHistory.collectMagnitudes(mags);
	double var = computeVariance(mags);
	_logger.debug("total acceleration variance is %f (over %zu samples in history)", var, n);
	return var;
}

/* 0x81025f52 */
double MotionDetector::computeApObsRatio() const
{
	size_t totalObs = _apHistory.totalObservations();
	if (totalObs < static_cast<size_t>(Config::instance->minAPSamples)) {
		_logger.debug("not enough AP samples (%zu) in history", totalObs);
		return -1.0;
	}
	return static_cast<double>(totalObs)
		/ static_cast<double>(_apHistory.uniqueAPCount())
		/ static_cast<double>(_apHistory.scanCount());
}

/* 0x81025fa0 */
double MotionDetector::computePowerStdDev(const unsigned long &now) const
{
	size_t totalSamples = 0;
	double weightedSum = 0.0;
	PowerStdDevAccumulator accum(&weightedSum, &totalSamples,
		static_cast<unsigned long>(Config::instance->powerStdDevPeriod), now);
	std::for_each(_apHistory.apMap().begin(), _apHistory.apMap().end(), accum);
	if (totalSamples < static_cast<size_t>(Config::instance->minPowerSamples)) {
		_logger.debug("not enough power samples (%zu) in history", totalSamples);
		return -1.0;
	}
	return weightedSum / static_cast<double>(totalSamples);
}

/* 0x8102602c */
void MotionDetector::update(const std::vector<AP> &aps,
	const std::vector<SPI::AccelerationSample> &accelSamples,
	const unsigned long &now,
	std::vector<AP> &outAdded)
{
	_apHistory.update(aps, now, outAdded);
	for (std::vector<SPI::AccelerationSample>::const_iterator it = accelSamples.begin();
		it != accelSamples.end(); ++it) {
		_accelHistory.addSample(*it);
	}
	_accelHistory.expire(now);
	_powerStdDev = computePowerStdDev(now);
	_apObsRatio = computeApObsRatio();
	_accelVariance = computeAccelVariance();
}

/* 0x81026092 */
bool MotionDetector::hasStationaryEstimate() const
{
	return _powerStdDev != -1.0 && _apObsRatio != -1.0;
}

/* 0x810260ba */
bool MotionDetector::hasLowSpeedEstimate() const
{
	return _powerStdDev != -1.0 && _apObsRatio != -1.0;
}

/* 0x810260e2 */
bool MotionDetector::hasWalkingEstimate() const
{
	return _accelVariance != -1.0;
}

/* 0x810260fa */
bool MotionDetector::isWalking() const
{
	return _accelVariance > 1.0;
}

/* 0x81026114 */
bool MotionDetector::isStationary() const
{
	return (_accelVariance == -1.0 || _accelVariance <= 1.0)
		&& (_powerStdDev < 2.0 || _apObsRatio > (8.0 / 21.0));
}

/* 0x81026178 */
bool MotionDetector::isMovingSlowly() const
{
	return _apObsRatio > (5.0 / 14.0);
}

} /* namespace WPS */
