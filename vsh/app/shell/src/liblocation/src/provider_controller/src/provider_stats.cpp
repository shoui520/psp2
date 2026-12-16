/*
 * provider_stats.cpp: TTFF and positioning telemetry counters.
 */
#define PROVIDER_EMIT_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <rtc.h>
#include "provider_internal.h"

extern "C" SceUInt64 sceRtcGetAccumulativeTime(void);

int providerStatsStartTtff(LocationStatsBlock *stats)
{
	stats->ttffFixTime = 0;
	stats->ttffStartTime = 0;
	stats->ttffStartTime = sceRtcGetAccumulativeTime();
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "[STATS] Start measuring TTFF\n");
	return 0;
}

int providerStatsRecordTtff(LocationStatsBlock *stats)
{
	int ret = 0;

	if (stats->ttffStartTime != 0) {
		SceUInt64 now = sceRtcGetAccumulativeTime();
		SceUInt64 elapsedUs = now - stats->ttffStartTime;

		stats->ttffFixTime = now;
		int sec = (int)((elapsedUs / 1000ULL) / 1000ULL);

		int group = -1;

		if (sec >= 0) {
			if (sec < 30)
				group = 0;
			else if (sec < 60)
				group = 1;
			else if (sec < 180)
				group = 2;
			else
				group = 3;
		}
		if (group >= 0 && group < 4)
			stats->ttffGroupCount[group]++;
		else
			ret = SCE_LOCATION_ERROR_FATAL_ERROR;
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[STATS] TTFF is %d sec\n", sec);
		stats->ttffFixTime = 0;
		stats->ttffStartTime = 0;
	}
	return ret;
}

int providerStatsCancelTtff(LocationStatsBlock *stats)
{
	if (stats->ttffStartTime != 0 && g_locationLogger != NULL)
		g_locationLogger->Log(8, "[STATS] No GPS Fix\n");
	stats->ttffFixTime = 0;
	stats->ttffStartTime = 0;
	return 0;
}

int providerStatsFlushTtff(LocationStatsBlock *stats)
{
	LocationSetting *cfg = g_locationConfig;
	int ret = 0;

	if (cfg == NULL)
		return SCE_LOCATION_ERROR_FATAL_ERROR;

	int groupIdx = 0;

	for (int id = 152; id <= 155; id++) {
		groupIdx++;
		int count = stats->ttffGroupCount[id - 152];

		if (count != 0) {
			int err = cfg->CountUp(id, count);

			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "[STATS] AddDifference %d to TTFF Group_%d\n",
						      stats->ttffGroupCount[id - 152], groupIdx);
			if (err != 0)
				ret = err;
			else
				stats->ttffGroupCount[id - 152] = 0;
		}
	}
	return ret;
}

int providerStatsCountXpsStart(unsigned char *pendingFlag)
{
	LocationSetting *cfg = g_locationConfig;
	int ret = SCE_LOCATION_ERROR_FATAL_ERROR;

	*pendingFlag = 0;
	if (cfg != NULL && cfg->IsWlanOrGpsAvailable() != 0) {
		ret = cfg->CountUp(156, 1);
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "[STATS] AddDifference 1 to Xps Start Count\n");
		*pendingFlag = 1;
	}
	return ret;
}

int providerStatsCountPositioning(unsigned char *pendingFlag, int result)
{
	LocationSetting *cfg = g_locationConfig;
	int ret = SCE_LOCATION_ERROR_FATAL_ERROR;

	if (cfg != NULL) {
		ret = cfg->CountUp(169, 1);
		if (result == 0) {
			int err = cfg->CountUp(170, 1);

			if (err != 0)
				ret = err;
			if (*pendingFlag != 0) {
				*pendingFlag = 0;
				int err2 = cfg->CountUp(171, 1);

				if (err2 != 0)
					ret = err2;
				if (g_locationLogger != NULL)
					g_locationLogger->Log(
						8, "[STATS] Count up # of successful positioning\n");
			}
		}
	}
	return ret;
}

int providerStatsReportTileNum(void)
{
	int ret = SCE_LOCATION_ERROR_FATAL_ERROR;

	if (g_locationLogger != NULL) {
		int tileCount;

		ret = g_locationLogger->CountUr0Files(&tileCount);
		if (ret == 0) {
			ret = g_locationConfig->SetTelemetryValue(172, tileCount);
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "[STATS] Current tile num is %d\n",
						      tileCount);
		}
	}
	return ret;
}
