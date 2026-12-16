#include "config.h"

#include <algorithm>
#include <memory>
#include <string>

namespace WPS {

Config *Config::instance = NULL;

namespace {

/* 0x81010520 */
long getLongPref(SPI::Preferences *prefs, const char *key, long defaultVal, long minVal, long maxVal)
{
	std::string val;
	if (prefs == NULL || prefs->get(std::string(key), val) != 0)
		return defaultVal;
	long parsed = static_cast<long>(SPI::strtoul(val));
	return std::max(minVal, std::min(parsed, maxVal));
}

/* 0x810105d4 */
int getIntPref(SPI::Preferences *prefs, const char *key, int defaultVal, int minVal, int maxVal)
{
	std::string val;
	if (prefs == NULL || prefs->get(std::string(key), val) != 0)
		return defaultVal;
	int parsed = static_cast<int>(SPI::strtoul(val));
	return std::max(minVal, std::min(parsed, maxVal));
}

/* 0x81010688 */
double getDoublePref(SPI::Preferences *prefs, const char *key, double defaultVal, double minVal, double maxVal)
{
	std::string val;
	if (prefs == NULL || prefs->get(std::string(key), val) != 0)
		return defaultVal;
	double parsed = SPI::strtod(val);
	return std::max(minVal, std::min(parsed, maxVal));
}

/* 0x81010756 */
bool getBoolPref(SPI::Preferences *prefs, const char *key, bool defaultVal)
{
	std::string val;
	if (prefs == NULL || prefs->get(std::string(key), val) != 0)
		return defaultVal;
	if (val == "true")
		return true;
	if (val == "false")
		return false;
	return defaultVal;
}

} /* anonymous namespace */

/* 0x8101081e */
Config::Config()
{
	std::auto_ptr<SPI::Preferences> prefs(SPI::Preferences::newInstance());
	prefs->open(std::string(""));

	maxOpenedFiles = getIntPref(prefs.get(), "MaxOpenedFiles", 25, 1, 1024);
	sleepFudge = getLongPref(prefs.get(), "SleepFudge", 40, 0, 1000);
	cellTileSizeRatio = getDoublePref(prefs.get(), "CellTileSizeRatio", 0.0, 0.0, 1.0);
	geofenceRadiusFloor = getIntPref(prefs.get(), "GeofenceRadiusFloor", 10, 0, 1000);
	geofencePeriodFloor = getLongPref(prefs.get(), "GeofencePeriodFloor", 500, 0, 1000);
	geofenceOverlapThreshold = getIntPref(prefs.get(), "GeofenceOverlapThreashold", 90, 50, 100);
	geofencingMaxAvgSpeed = getDoublePref(prefs.get(), "GeofencingMaxAvgSpeed", 50.0 / 3600.0, 1.0 / 3600.0, 1000.0 / 3600.0);
	geofenceMaxTravelTime = getLongPref(prefs.get(), "GeofenceMaxTravelTime", 3600000, 1, 0x7FFFFFFF);
	minApRssi = getIntPref(prefs.get(), "MinApRssi", -255, -255, 0);
	maxApRssi = getIntPref(prefs.get(), "MaxApRssi", -20, minApRssi, 0);
	locationHistoryThreshold = getLongPref(prefs.get(), "LocationHistoryThreshold", 40000, 0, 300000);
	maxElapsedTime = getLongPref(prefs.get(), "MaxElapsedTime", 20000, 0, 300000);
	maxGapTime = getLongPref(prefs.get(), "MaxGapTime", 20000, 0, 300000);
	maxVirtualAPDistance = getDoublePref(prefs.get(), "MaxVirtualAPDistance", 1000.0, 100.0, 10000.0);
	minCellRssi = getIntPref(prefs.get(), "MinCellRssi", -128, -255, 0);
	maxCellRssi = getIntPref(prefs.get(), "MaxCellRssi", -32, minCellRssi, 0);
	minCellHPE = getIntPref(prefs.get(), "MinCellHPE", 50, 450, 30000);
	maxCellHPE = getIntPref(prefs.get(), "MaxCellHPE", 2500, minCellHPE, 30000);
	defaultCellHPE = getIntPref(prefs.get(), "DefaultCellHPE", 750, minCellHPE, maxCellHPE);
	defaultLacHPE = getIntPref(prefs.get(), "DefaultLacHPE", 100000, minCellHPE, 200000);
	cellColocationThreshold = getDoublePref(prefs.get(), "CellColocationThreshold", 50.0, 10.0, 500.0);
	cellDistanceThreshold = getDoublePref(prefs.get(), "CellDistanceThreshold", 1200.0, 500.0, 30000.0);
	wpsRelevanceThreshold = getLongPref(prefs.get(), "WpsRelevanceThreshold", 5000, 0, 60000);
	gpsReuseThreshold = getLongPref(prefs.get(), "GpsReuseThreshold", 2000, 0, 10000);
	gpsHistoryThreshold = getLongPref(prefs.get(), "GpsHistoryThreshold", 10000, 0, 300000);
	gpsCarryOverThreshold = getLongPref(prefs.get(), "GpsCarryOverThreshold", 5000, 0, 60000);
	smoothingThreshold = getLongPref(prefs.get(), "SmoothingThreshold", 10000, 0, 60000);
	wpsJumpThreshold = getDoublePref(prefs.get(), "WpsJumpThreshold", 150.0, 50.0, 1000.0);
	gpsJumpThreshold = getDoublePref(prefs.get(), "GpsJumpThreshold", 500.0, 50.0, 1000.0);
	smoothingJumpThreshold = getDoublePref(prefs.get(), "SmoothingJumpThreshold", 1500.0, 500.0, 100000.0);
	gpsSatThreshold = getIntPref(prefs.get(), "GpsSatThreshold", 5, 1, 10);
	untrustworthyGpsHpeFloor = getDoublePref(prefs.get(), "UntrustworthyGpsHpeFloor", 85.0, 0.0, 500.0);
	wpsOverZeroSatGps = getBoolPref(prefs.get(), "WpsOverZeroSatGps", false);
	scanObservationPeriod = getLongPref(prefs.get(), "ScanObservationPeriod", 21000, 0, 60000);
	powerStdDevPeriod = getLongPref(prefs.get(), "PowerStdDevPeriod", 11000, 0, 60000);
	accelHistoryThreshold = getLongPref(prefs.get(), "AccelHistoryThreshold", 10000, 0, 60000);
	minPowerSamples = getIntPref(prefs.get(), "MinPowerSamples", 4, 2, 60);
	minAPSamples = getIntPref(prefs.get(), "MinAPSamples", 4, 2, 60);
	minAccelSamples = getIntPref(prefs.get(), "MinAccelSamples", 20, 2, 200);
	powerStdDevStationaryThreshold = getDoublePref(prefs.get(), "PowerStdDevStationaryThreshold", 2.0, 0.1, 10.0);
	apObsStationaryThreshold = getDoublePref(prefs.get(), "APObsStationaryThreshold", 8.0 / 21.0, 0.1, 1.0);
	apObsLowSpeedThreshold = getDoublePref(prefs.get(), "APObsLowSpeedThreshold", 5.0 / 14.0, 0.1, 1.0);
	accelVarianceWalkingThreshold = getDoublePref(prefs.get(), "AccelVarianceWalkingThreshold", 1.0, 0.1, 10.0);
	minNAP = getIntPref(prefs.get(), "MinNAP", 3, 1, 5);
	oneShotAPFilterRadius = getDoublePref(prefs.get(), "OneShotAPFilterRadius", 225.0, 25.0, 1000.0);
	trackingAPFilterRadius = getDoublePref(prefs.get(), "TrackingAPFilterRadius", 75.0, 25.0, 1000.0);
	apFilterDistancePerSecond = getDoublePref(prefs.get(), "APFilterDistancePerSecond", 10.0, 1.0, 100.0);
	minVelocitySamples = getIntPref(prefs.get(), "MinVelocitySamples", 3, 2, 60);
	maxVelocitySamples = getIntPref(prefs.get(), "MaxVelocitySamples", 5, minVelocitySamples, 60);
	minBearingSamples = getIntPref(prefs.get(), "MinBearingSamples", 3, 2, 60);
	maxBearingSamples = getIntPref(prefs.get(), "MaxBearingSamples", 21, minBearingSamples, 60);
	velocityNormalizationFactor = getDoublePref(prefs.get(), "VelocityNormalizationFactor", 1.8, 0.5, 3.0);
	maxVelocity = getDoublePref(prefs.get(), "MaxVelocity", 150.0 / 3.6, 100.0 / 3.6, 500.0 / 3.6);
	minHPE = getDoublePref(prefs.get(), "MinHPE", 10.0, 1.0, 1000.0);
	maxHPE = getDoublePref(prefs.get(), "MaxHPE", 450.0, minHPE, 1000.0);
	hdopToHpe = getDoublePref(prefs.get(), "HdopToHpe", 10.0, 5.0, 100.0);
	gkFilterLength = getLongPref(prefs.get(), "GkFilterLength", 8000, 1000, 60000);
	gkStationaryFilterLength = getLongPref(prefs.get(), "GkStationaryFilterLength", 10000, 1000, 60000);
	gbFilterLength = getLongPref(prefs.get(), "GbFilterLength", 6000, 1000, 60000);
	velocityForgettingFactor = getDoublePref(prefs.get(), "VelocityForgettingFactor", 0.88, 0.0, 1.0);
	minWalkingVelocity = getDoublePref(prefs.get(), "MinWalkingVelocity", 1.0, 0.1, 10.0);
	maxWalkingVelocity = getDoublePref(prefs.get(), "MaxWalkingVelocity", 8.0, minWalkingVelocity, 10.0);
	lowVelocity = getDoublePref(prefs.get(), "LowVelocity", 2.0, 0.1, 10.0);
	maxRemotePending = getIntPref(prefs.get(), "MaxRemotePending", 2, 0, 100);
	fuzzyAPMatchFallbackProbability = getDoublePref(prefs.get(), "FuzzyAPMatchFallbackProbability", 0.0, 0.0, 0.8);
	wifiStateChangeTime = getLongPref(prefs.get(), "WifiStateChangeTime", 5000, 1000, 60000);
	wifiMaxScanLength = getLongPref(prefs.get(), "WifiMaxScanLength", 5000, 1000, 60000);
	maxFailedScanTime = getLongPref(prefs.get(), "MaxFailedScanTime", 10000, 0, 3600000);
	long maxWifiEnable = std::max(maxFailedScanTime - 200, 0L);
	maxWifiEnablingTime = getLongPref(prefs.get(), "MaxWifiEnablingTime", maxWifiEnable, 0, maxWifiEnable);
	maxTrackingPeriod = getLongPref(prefs.get(), "MaxTrackingPeriod", 20000, 1000, 60000);
	extPowerTrackingWifiPeriod = getLongPref(prefs.get(), "ExtPowerTrackingWifiPeriod", 1000, 100, 60000);
	extPowerBackgroundWifiPeriod = getLongPref(prefs.get(), "ExtPowerBackgroundWifiPeriod", 120000, 1000, 3600000);
	extPowerWifiTilingRQPeriod = getLongPref(prefs.get(), "ExtPowerWifiTilingRQPeriod", 3600000, 900000, 86400000);
	extPowerWifiBackgroundTilingRQPeriod = getLongPref(prefs.get(), "ExtPowerWifiBackgroundTilingRQPeriod", 900000, 60000, 86400000);
	trackingResetTime = getLongPref(prefs.get(), "TrackingResetTime", 10000, 3000, 60000);
	trackingGpsCarryOverThreshold = getLongPref(prefs.get(), "TrackingGpsCarryOverThreshold", 2000, 0, 60000);
	trackingGpsHistoryThreshold = getLongPref(prefs.get(), "TrackingGpsHistoryThreshold", 20000, 0, 60000);
	trackingWpsHistoryThreshold = getLongPref(prefs.get(), "TrackingWpsHistoryThreshold", 20000, 0, 60000);
	trackingWpsHistoryMinEntries = getIntPref(prefs.get(), "TrackingWpsHistoryMinEntries", 4, 0, 60);
	backgroundGpsTimeout = getLongPref(prefs.get(), "BackgroundGpsTimeout", 120000, 1000, 3600000);
	backgroundGpsOffTime = getLongPref(prefs.get(), "BackgroundGpsOffTime", 120000, 0, 3600000);
	backgroundGpsStartDelay = getLongPref(prefs.get(), "BackgroundGpsStartDelay", 10000, 0, 60000);
	networkAllowedPadding = getLongPref(prefs.get(), "NetworkAllowedPadding", 300000, 0, 3600000);
	apCacheMaxSize = getIntPref(prefs.get(), "APCacheMaxSize", 50, 1, 10000);
	macBlacklistMaxSize = getIntPref(prefs.get(), "MACBlacklistMaxSize", 256, 1, 10000);
	remoteCacheMaxSize = getIntPref(prefs.get(), "RemoteCacheMaxSize", 60, 1, 10000);
	scanHistoryMaxSize = getIntPref(prefs.get(), "ScanHistoryMaxSize", 500, 1, 10000);
	oneShotPeriod = getLongPref(prefs.get(), "OneShotPeriod", 500, 100, 1000);
	oneShotIterations = getIntPref(prefs.get(), "OneShotIterations", 20, 1, 1000);
	oneShotTimeout = getLongPref(prefs.get(), "OneShotTimeout", 10000, 0, 60000);
	backgroundScanTimeout = getLongPref(prefs.get(), "BackgroundScanTimeout", 20000, 0, 3600000);
	activeScanTimeout = getLongPref(prefs.get(), "ActiveScanTimeout", 10000, 1000, 60000);
	wifiSlidingWindow = getLongPref(prefs.get(), "WifiSlidingWindow", 5000, 1000, 60000);
	cellSlidingWindow = getLongPref(prefs.get(), "CellSlidingWindow", 20000, 1000, 60000);
}

} /* namespace WPS */
