#include "location_smoother.h"

#include <algorithm>

namespace WPS {

namespace {

typedef double (*WeightFunc)(double ageSec, double windowSec);

/* 0x8105c808 */
double movingWeight(double ageSec, double windowSec)
{
	double w = (ageSec < windowSec * 0.5) ? ageSec : (windowSec - ageSec);
	return w + 2.0;
}

/* 0x8105c828 */
double stationaryWeight(double, double)
{
	return 1.0;
}

/* 0x8105c830 */
double bearingWeight(double ageSec, double windowSec)
{
	double w = (ageSec < windowSec * 0.5) ? ageSec : (windowSec - ageSec);
	return w + 1.0;
}

/* size 0x18 */
struct WeightCollector {
	double windowSec;
	WeightFunc func;
	unsigned long now;
	std::vector<double> *weights;

	/* 0x8105c3a0 */
	WeightCollector(unsigned long windowMs, WeightFunc fn,
		const unsigned long &ts, std::vector<double> *outWeights)
		: windowSec(static_cast<double>(windowMs) / 1000.0)
		, func(fn)
		, now(ts)
		, weights(outWeights)
	{
	}
};

/* size 0x28 */
struct PositionCollector {
	std::vector<double> *lats;
	std::vector<double> *lons;
	WeightCollector weightCollector;
	bool skipCellOnly;

	/* 0x8105c3d0 */
	PositionCollector(std::vector<double> *latVec, std::vector<double> *lonVec,
		const WeightCollector &wc, bool skipCell)
		: lats(latVec)
		, lons(lonVec)
		, weightCollector(wc)
		, skipCellOnly(skipCell)
	{
	}

	/* 0x8105c490 */
	__attribute__((noinline)) PositionCollector(const PositionCollector &other)
		: lats(other.lats)
		, lons(other.lons)
		, weightCollector(other.weightCollector)
		, skipCellOnly(other.skipCellOnly)
	{
	}

	/* 0x8105c3f4 */
	void operator()(const Location &loc) const
	{
		if (loc.ncell == 0 || loc.nap != 0 || loc.nsat != 0 || !skipCellOnly) {
			lats->push_back(loc.latitude);
			lons->push_back(loc.longitude);
			double ageSec = static_cast<double>(weightCollector.now - loc.timestamp) / 1000.0;
			weightCollector.weights->push_back(
				weightCollector.func(ageSec, weightCollector.windowSec));
		}
	}
};

/* size 0x20 */
struct BearingCollector {
	std::vector<double> *bearings;
	WeightCollector weightCollector;

	/* 0x8105c578 */
	__attribute__((noinline)) BearingCollector(std::vector<double> *bearingVec, const WeightCollector &wc)
		: bearings(bearingVec)
		, weightCollector(wc)
	{
	}

	/* 0x8105c610 */
	__attribute__((noinline)) BearingCollector(const BearingCollector &other)
		: bearings(other.bearings)
		, weightCollector(other.weightCollector)
	{
	}

	/* 0x8105c590 */
	void operator()(const Location &loc) const
	{
		if (loc.bearing != -1.0) {
			bearings->push_back(loc.bearing);
			double ageSec = static_cast<double>(weightCollector.now - loc.timestamp) / 1000.0;
			weightCollector.weights->push_back(
				weightCollector.func(ageSec, weightCollector.windowSec));
		}
	}
};

} /* namespace */

/* 0x810261a8 */
void LocationSmoother::smoothPosition(const Location &in, Location &out,
	const unsigned long &now)
{
	Location last = _history->lastLocation();
	if (!isValidLocation(last))
		return;

	bool stationary = (last.speed == -1.0 || isLowSpeedLocation(last));
	unsigned long windowMs = static_cast<unsigned long>(
		stationary ? Config::instance->gkStationaryFilterLength
			: Config::instance->gkFilterLength);
	if ((now - in.timestamp) > windowMs)
		return;

	std::vector<double> lats;
	std::vector<double> lons;
	std::vector<double> weights;

	WeightCollector wc(windowMs, stationary ? stationaryWeight : movingWeight, now, &weights);
	PositionCollector collector(&lats, &lons, wc, !isCellOnlyLocation(in));
	collector(in);
	_history->forEachRecentRaw(windowMs, now, collector);

	if (weights.size() >= 2) {
		double avgLat = weightedAverage(lats, weights);
		double avgLon = weightedAverage(lons, weights);
		if (!SPI::isinf(avgLat) && !SPI::isinf(avgLon)) {
			out.latitude = avgLat;
			out.longitude = avgLon;
			out.extrapolated = true;
		}
	}
}

/* 0x81026344 */
void LocationSmoother::smoothBearing(const Location &in, Location &out,
	const unsigned long &now)
{
	unsigned long windowMs = static_cast<unsigned long>(Config::instance->gbFilterLength);
	if ((now - in.timestamp) > windowMs)
		return;

	std::vector<double> bearings;
	std::vector<double> weights;

	WeightCollector wc(windowMs, bearingWeight, now, &weights);
	BearingCollector collector(&bearings, wc);
	collector(in);
	_history->forEachRecentRaw(windowMs, now, collector);

	if (weights.size() >= 2) {
		normalizeAngles(bearings, true);
		double avgBearing = weightedAverage(bearings, weights);
		if (!SPI::isinf(avgBearing))
			out.bearing = wrapAngle(avgBearing, false);
	}
}

/* 0x81026444 */
void LocationSmoother::smoothSpeed(const Location &in, Location &out)
{
	if (in.speed != -1.0) {
		Location last = _history->lastLocation();
		if (last.speed != -1.0) {
			double alpha = Config::instance->velocityForgettingFactor;
			out.speed = last.speed * (1.0 - alpha) + in.speed * alpha;
		}
	}

	if (_motion->hasWalkingEstimate() && _motion->isWalking()) {
		_logger.debug("user is probably walking");
		if (in.speed != -1.0) {
			out.speed = clampDouble(in.speed,
				Config::instance->minWalkingVelocity,
				Config::instance->maxWalkingVelocity);
		}
	} else if (_motion->hasStationaryEstimate() && _motion->isStationary()) {
		_logger.debug("user is probably stationary (based on scan observation)");
		out.speed = 0.0;
	} else if (_motion->hasLowSpeedEstimate() && _motion->isMovingSlowly()) {
		_logger.debug("user is probably moving slowly (based on scan observation)");
		if (in.speed != -1.0)
			out.speed = std::min(in.speed, Config::instance->lowVelocity);
	}
}

} /* namespace WPS */
