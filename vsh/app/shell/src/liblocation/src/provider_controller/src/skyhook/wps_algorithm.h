#ifndef SKYHOOK_WPS_ALGORITHM_H
#define SKYHOOK_WPS_ALGORITHM_H

#include "config.h"
#include "location_smoother.h"
#include "motion_detector.h"
#include "tile_format.h"
#include "xml_protocol.h"

#include <vector>

namespace WPS {

/* size 0x10 */
class WPSAlgorithm {
public:
	/* 0x81026de8 */
	WPSAlgorithm(MotionDetector *motion, LocationHistory *history);

	/* 0x81028690 */
	int calculateLocation(const Location &injectedLoc,
		const std::vector<AP> &aps,
		const std::vector<APLocation> &apLocs,
		const unsigned long &now,
		bool oneShot,
		Location &out) const;

private:
	/* 0x81026e08 */
	bool collectSamples(size_t minSamples,
		size_t maxSamples,
		unsigned long minAge,
		unsigned long maxAge,
		const unsigned long &now,
		std::vector<const Location *> &samples) const;

	/* 0x81026eba */
	double calculateBearing(const Location &loc, const unsigned long &now) const;

	/* 0x81027114 */
	double calculateSpeed(const Location &loc, const unsigned long &now) const;

	/* 0x810272c6 */
	double calculateHpe(const std::vector<AP> &aps,
		const std::vector<APLocation> &apLocs) const;

	/* 0x8102757a */
	double calculateWeight(const AP &ap, const APLocation &apLoc, bool oneShot) const;

	/* 0x8102761e */
	void calculatePosition(const std::vector<AP> &aps,
		const std::vector<APLocation> &apLocs,
		const unsigned long &now,
		bool oneShot,
		Location &out) const;

	/* 0x8102779c */
	void filterByAdaptiveDistance(const Location &center,
		double initialRadius,
		const unsigned long &now,
		std::vector<APLocation> &apLocs) const;

	/* 0x810279e4 */
	Location selectCenter(const Location &histLoc,
		const Location &injectedLoc,
		unsigned long maxAge,
		const unsigned long &now) const;

	/* 0x81027bec */
	Location cluster(const Location &injectedLoc,
		const unsigned long &now,
		bool oneShot,
		std::vector<APLocation> &apLocs) const;

	/* 0x8102817c */
	void collapseVirtualAPs(std::vector<long> &groups,
		std::vector<APLocation> &apLocs) const;

	/* 0x810283e8 */
	void groupVirtualAPs(std::vector<APLocation> &apLocs) const;

	Logger _logger;
	MotionDetector *_motion;
	LocationHistory *_history;
};

} /* namespace WPS */

#endif /* SKYHOOK_WPS_ALGORITHM_H */
