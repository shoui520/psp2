#ifndef SKYHOOK_CONFIG_H
#define SKYHOOK_CONFIG_H

#include "wps_spi.h"

namespace WPS {

/* size 0x200 */
struct Config {
	/* 0x8101081e */
	Config();

	int maxOpenedFiles;
	long sleepFudge;
	double cellTileSizeRatio;
	int minApRssi;
	int maxApRssi;
	int geofenceRadiusFloor;
	long geofencePeriodFloor;
	int geofenceOverlapThreshold;
	double geofencingMaxAvgSpeed;
	long geofenceMaxTravelTime;
	long locationHistoryThreshold;
	long maxElapsedTime;
	long maxGapTime;
	double maxVirtualAPDistance;
	int minCellRssi;
	int maxCellRssi;
	int minCellHPE;
	int maxCellHPE;
	int defaultCellHPE;
	int defaultLacHPE;
	double cellColocationThreshold;
	double cellDistanceThreshold;
	long wpsRelevanceThreshold;
	long gpsReuseThreshold;
	long gpsHistoryThreshold;
	long gpsCarryOverThreshold;
	long smoothingThreshold;
	double smoothingJumpThreshold;
	double wpsJumpThreshold;
	double gpsJumpThreshold;
	int gpsSatThreshold;
	double untrustworthyGpsHpeFloor;
	bool wpsOverZeroSatGps;
	long scanObservationPeriod;
	long powerStdDevPeriod;
	long accelHistoryThreshold;
	int minPowerSamples;
	int minAPSamples;
	int minAccelSamples;
	double powerStdDevStationaryThreshold;
	double apObsStationaryThreshold;
	double apObsLowSpeedThreshold;
	double accelVarianceWalkingThreshold;
	int minNAP;
	double oneShotAPFilterRadius;
	double trackingAPFilterRadius;
	double apFilterDistancePerSecond;
	int minVelocitySamples;
	int maxVelocitySamples;
	int minBearingSamples;
	int maxBearingSamples;
	double velocityNormalizationFactor;
	double maxVelocity;
	double minHPE;
	double maxHPE;
	double hdopToHpe;
	long gkFilterLength;
	long gkStationaryFilterLength;
	long gbFilterLength;
	double velocityForgettingFactor;
	double minWalkingVelocity;
	double maxWalkingVelocity;
	double lowVelocity;
	int maxRemotePending;
	double fuzzyAPMatchFallbackProbability;
	long wifiStateChangeTime;
	long wifiMaxScanLength;
	long maxFailedScanTime;
	long maxWifiEnablingTime;
	long maxTrackingPeriod;
	long extPowerTrackingWifiPeriod;
	long extPowerBackgroundWifiPeriod;
	long extPowerWifiTilingRQPeriod;
	long extPowerWifiBackgroundTilingRQPeriod;
	long trackingResetTime;
	long trackingGpsCarryOverThreshold;
	long trackingGpsHistoryThreshold;
	long trackingWpsHistoryThreshold;
	int trackingWpsHistoryMinEntries;
	long backgroundGpsTimeout;
	long backgroundGpsOffTime;
	long backgroundGpsStartDelay;
	long networkAllowedPadding;
	int apCacheMaxSize;
	int macBlacklistMaxSize;
	int remoteCacheMaxSize;
	int scanHistoryMaxSize;
	long oneShotPeriod;
	int oneShotIterations;
	long oneShotTimeout;
	long backgroundScanTimeout;
	long activeScanTimeout;
	long wifiSlidingWindow;
	long cellSlidingWindow;

	/* 0x8103069c */
	static void init()
	{
		if (instance == NULL)
			instance = new Config();
	}

	/* 0x8108642c */
	static Config *instance;
};

} /* namespace WPS */

#endif /* SKYHOOK_CONFIG_H */
