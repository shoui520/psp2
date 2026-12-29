/*
 * Auto check-in periodic trigger timer helpers (NPXS10025, timer id 1).
 */
#include "auto_checkin.h"

#include <libkernel/libkernel.h>
#include <net.h>
#include <vsh/app/shell/src/trigger_util/trigger_util.h>

extern "C" {
int sceRtcFormatRFC3339(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
int sceRtcConvertUtcToLocalTime(const SceRtcTick *pUtc, SceRtcTick *pLocalTime);
int sceRtcTickAddDays(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt32 lAdd);
int sceRtcSetTick(SceDateTime *pTime, const SceRtcTick *pTick);
int sceRtcGetTick(const SceDateTime *pTime, SceRtcTick *pTick);
}

namespace auto_checkin_trigger {

static const SceUInt64 kTicksPerMinute = 60000000ULL;
static const SceUInt64 kSixHoursTicks = 21600000000ULL;
static const int kIntervalMinutes = 360;
static const SceUInt64 kDayPrimeMod = 569ULL;

int getInterval()
{
	return kIntervalMinutes;
}

int registerTimer(int initialDelayMinutes, int intervalMinutes)
{
	struct {
		SceUInt32 version;
		SceUInt32 initialDelayMinutes;
		SceUInt32 intervalMinutes;
		bool persistOnSleep;
		bool wakeUp;
		SceUInt8 reserved[0x42];
	} param;

	sceClibMemset(&param, 0, sizeof(param));
	param.initialDelayMinutes = (SceUInt32)initialDelayMinutes;
	param.intervalMinutes = (SceUInt32)intervalMinutes;
	param.version = 0x03100000;
	param.wakeUp = true;
	param.persistOnSleep = true;
	return sceTriggerUtilRegisterPeriodicTimer(
		"NPXS10025", (const SceTriggerUtilPeriodicTimerParam *)&param, 1, NULL, NULL);
}

/* 0x8100566e */
int truncateToMidnight(const SceRtcTick *tick, SceRtcTick *outMidnight)
{
	if (outMidnight == NULL)
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;

	SceDateTime dt;
	dt.year = 0;
	dt.month = 0;
	dt.day = 0;
	dt.hour = 0;
	dt.minute = 0;
	dt.second = 0;
	dt.microsecond = 0;

	int ret = sceRtcSetTick(&dt, tick);
	if (ret != 0)
		return ret;

	dt.microsecond = 0;
	dt.second = 0;
	dt.minute = 0;
	dt.hour = 0;
	return sceRtcGetTick(&dt, outMidnight);
}

int calcNextIntervalMinutes(const SceRtcTick *nowUtc, const SceRtcTick *baseUtc, int *outMinutes)
{
	if (outMinutes == NULL)
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;

	char nowUtcStr[128], baseUtcStr[128], nowLocalStr[128], baseLocalStr[128];
	char baseMidnightStr[128], nextDayStr[128], initialCandidateStr[128];
	char stepCandidateStr[128], wrappedCandidateStr[128], finalCandidateStr[128];
	sceRtcFormatRFC3339(nowUtcStr, nowUtc, 0);
	sceRtcFormatRFC3339(baseUtcStr, baseUtc, 0);

	SceNetEtherAddr mac;
	int ret = sceNetGetMacAddress(&mac, 0);
	if (ret != 0)
		return ret;

	SceUInt64 macVal = 0;
	for (int i = 0; i < 6; ++i)
		macVal = (macVal << 8) | mac.data[i];

	SceRtcTick nowLocal;
	nowLocal.tick = 0;
	ret = sceRtcConvertUtcToLocalTime(nowUtc, &nowLocal);
	if (ret != 0)
		return ret;
	sceRtcFormatRFC3339(nowLocalStr, &nowLocal, 0);

	SceRtcTick baseLocal;
	baseLocal.tick = 0;
	ret = sceRtcConvertUtcToLocalTime(baseUtc, &baseLocal);
	if (ret != 0)
		return ret;
	sceRtcFormatRFC3339(baseLocalStr, &baseLocal, 0);

	SceRtcTick baseMidnight;
	baseMidnight.tick = 0;
	ret = truncateToMidnight(&baseLocal, &baseMidnight);
	if (ret != 0)
		return ret;
	sceRtcFormatRFC3339(baseMidnightStr, &baseMidnight, 0);

	SceRtcTick nextDayMidnight;
	nextDayMidnight.tick = 0;
	ret = sceRtcTickAddDays(&nextDayMidnight, &baseMidnight, 1);
	if (ret != 0)
		return ret;
	sceRtcFormatRFC3339(nextDayStr, &nextDayMidnight, 0);

	SceUInt64 baseMin = baseMidnight.tick / kTicksPerMinute;
	SceUInt64 jitter = ((macVal % (SceUInt64)kIntervalMinutes) +
			    ((baseMin % kDayPrimeMod) % (SceUInt64)kIntervalMinutes)) %
			   (SceUInt64)kIntervalMinutes;
	SceRtcTick candidate;
	candidate.tick = (baseMin + jitter) * kTicksPerMinute;
	sceRtcFormatRFC3339(initialCandidateStr, &candidate, 0);

	while (candidate.tick < nowLocal.tick + kTicksPerMinute) {
		candidate.tick += kSixHoursTicks;
		sceRtcFormatRFC3339(stepCandidateStr, &candidate, 0);
	}

	if (candidate.tick > nextDayMidnight.tick) {
		SceUInt64 ndBaseMin = nextDayMidnight.tick / kTicksPerMinute;
		SceUInt64 ndJitter = ((macVal % (SceUInt64)kIntervalMinutes) +
				      ((ndBaseMin % kDayPrimeMod) % (SceUInt64)kIntervalMinutes)) %
				     (SceUInt64)kIntervalMinutes;
		candidate.tick = (ndBaseMin + ndJitter) * kTicksPerMinute;
		sceRtcFormatRFC3339(wrappedCandidateStr, &candidate, 0);
	}

	sceRtcFormatRFC3339(finalCandidateStr, &candidate, 0);
	*outMinutes = (int)((candidate.tick - nowLocal.tick) / kTicksPerMinute);
	return ret;
}

bool isEnabled()
{
	SceUInt32 remaining;
	return sceTriggerUtilGetPeriodicTimerRemainingTime(1, &remaining, NULL, NULL) == 0;
}

} /* namespace auto_checkin_trigger */
