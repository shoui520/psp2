/*
 * CalendarCore timezone offset lookup, DST rule matching, and UTC <-> local
 * timezone conversion helpers (0x81045be4..0x810472c0).
 */
#include "calendar_core_types.h"
#include "cal_ical_const.h"
#include <std/string.h>
#include <libical/ical.h>

namespace {

static const int32_t kCalErrInvalidTz = (-2146400766);	/* 0x80108602 */
static const int32_t kDefaultTzOffsetOverride = -1;

} /* anonymous namespace */

/* 0x81045be4 */
int CalGetTzOffsetEntry(int16_t tzIndex, CalendarTzOffsetEntry &outEntry)
{
	if (tzIndex >= 122) {
		if (tzIndex == 122) {
			int32_t sysTz = CalendarSystemInfo::Instance()->m_langParam;
			outEntry = kCalendarTzOffsets[sysTz + 1];
			return 0;
		}
		return kCalErrInvalidTz;
	}

	outEntry = kCalendarTzOffsets[tzIndex + 1];
	return 0;
}

/* 0x81045c68 */
bool CalLookupSpecialTzName(const paf::string &tzName, int16_t *outTzIndex)
{
	for (unsigned int i = 0; i < 2u; ++i) {
		if (sce_paf_strcmp(tzName.c_str(), kCalendarTzSpecialNames[i].tzName.c_str()) == 0) {
			*outTzIndex = static_cast<int16_t>(kCalendarTzSpecialNames[i].tzId);
			return true;
		}
	}
	return false;
}

/* 0x81045cb2 */
bool CalMatchTzRuleRRule(const paf::string &rruleStr, const CalRtcDstTransitionSpec &spec)
{
	bool matched = false;
	struct icalrecurrencetype recur = icalrecurrencetype_from_string(rruleStr.c_str());

	if (spec.month == static_cast<uint16_t>(recur.by_month[0])) {
		if (spec.day == static_cast<uint16_t>(recur.by_month_day[0])) {
			matched = true;
		} else {
			int16_t week = 0;
			CalRRuleGetWeekIndex(recur, &week);
			if (spec.weekIndex != 0) {
				if (spec.weekIndex == static_cast<uint16_t>(week)) {
					int16_t dow = 0;
					CalRRuleGetDayOfWeek(recur, &dow);
					matched = (spec.dayOfWeek == static_cast<uint16_t>(dow));
				}
			} else if (week == -1) {
				int16_t dow = 0;
				CalRRuleGetDayOfWeek(recur, &dow);
				matched = (spec.dayOfWeek == static_cast<uint16_t>(dow));
			}
		}
	}

	return matched;
}

/* 0x81045d5a */
bool CalFindSystemTzByOffsetAndRules(int32_t offsetSec, int16_t *outTzIndex,
				     const paf::string &dstStartRRule,
				     const paf::string &dstEndRRule)
{
	bool isNegative = false;
	int32_t absSec = offsetSec;
	if (offsetSec < 0) {
		isNegative = true;
		absSec = -offsetSec;
	}

	paf::rtc::DateTime durDt;
	CalDateTimeFromSeconds(durDt, static_cast<uint64_t>(absSec));

	for (unsigned int i = 0; i < 123u; ++i) {
		const CalendarTzOffsetEntry &entry = kCalendarTzOffsets[i];
		if (isNegative != entry.isNegative ||
		    durDt.hour != entry.hours ||
		    durDt.minute != entry.minutes) {
			continue;
		}

		CalRtcTimeZoneEntry rtcEntry;
		if (CalRtcGetTimeZoneEntry(static_cast<int32_t>(entry.tzId), &rtcEntry) != 0)
			continue;

		if (!dstStartRRule.empty() && !dstEndRRule.empty()) {
			if (rtcEntry.hasDst != 0 &&
			    CalMatchTzRuleRRule(dstStartRRule, rtcEntry.dstStart) &&
			    CalMatchTzRuleRRule(dstEndRRule, rtcEntry.dstEnd)) {
				*outTzIndex = static_cast<int16_t>(entry.tzId);
				return true;
			}
		} else if (rtcEntry.hasDst == 0) {
			*outTzIndex = static_cast<int16_t>(entry.tzId);
			return true;
		}
	}

	return false;
}

/* 0x81045e4a */
int CalDateTimeAddSeconds(const paf::rtc::DateTime &inDt, bool subtract, int32_t seconds,
			  paf::rtc::DateTime &outDt)
{
	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&inDt, &tick);

	int64_t deltaUs = 1000000LL * static_cast<int64_t>(seconds);
	paf::rtc::Tick outTick = subtract ? (tick - deltaUs) : (tick + deltaUs);

	return paf::rtc::ConvertTickToDateTime(&outTick, &outDt, 0);
}

/* 0x81045eca */
int CalGetTzBaseOffsetSec(int16_t tzIndex)
{
	int32_t resolved = tzIndex;
	int offsetSec = 0;

	if (tzIndex != -1) {
		if (tzIndex == 122) {
			CalendarSystemInfo *sys = CalendarSystemInfo::Instance();
			if (sys != NULL)
				resolved = sys->m_langParam;
		}
		CalRtcTimeZoneEntry entry;
		if (CalRtcGetTimeZoneEntry(resolved, &entry) == 0)
			offsetSec = 60 * entry.utcOffsetMinutes;
	}

	return offsetSec;
}

/* 0x81045f22 */
int CalGetTzOffsetSecWithDst(int16_t tzIndex, const paf::rtc::DateTime &localDt,
			     bool isLocalToUtc)
{
	int16_t tz = tzIndex;
	if (tzIndex == 122) {
		CalendarSystemInfo *sys = CalendarSystemInfo::Instance();
		if (sys != NULL)
			tz = static_cast<int16_t>(sys->m_langParam);
	}

	SceDateTime checkDt;
	CalDateTimeCopy(checkDt, localDt);

	if (CalRtcIsSummerTime(tz, &checkDt) == 1) {
		paf::rtc::DateTime oneHour;
		oneHour.year = 0;
		oneHour.month = 0;
		oneHour.day = 0;
		oneHour.hour = 1;
		oneHour.minute = 0;
		oneHour.second = 0;
		oneHour.microsecond = 0;

		paf::rtc::DateTime shiftedDt;
		SceDateTime probeDt;
		CalDateTimeAddDuration(localDt, true, oneHour, shiftedDt);
		CalDateTimeCopy(probeDt, shiftedDt);

		if (CalRtcIsSummerTime(tz, &probeDt) == 1) {
			CalDateTimeAddDuration(localDt, false, oneHour, shiftedDt);
			CalDateTimeCopy(probeDt, shiftedDt);
			if (CalRtcIsSummerTime(tz, &probeDt) == 1)
				return CalGetTzBaseOffsetSec(tz) + 3600;
			return CalGetTzBaseOffsetSec(tz);
		}

		if (isLocalToUtc)
			return CalGetTzBaseOffsetSec(tz);
		return CalGetTzBaseOffsetSec(tz) + 3600;
	}

	return CalGetTzBaseOffsetSec(tz);
}

/* 0x810460fe */
int CalConvertToSystemLocal(const paf::rtc::DateTime &srcDt, int16_t srcTz,
			    paf::rtc::DateTime &outDt)
{
	paf::rtc::DateTime utcDt = srcDt;

	if (srcTz != -1) {
		int baseOff = CalGetTzBaseOffsetSec(srcTz);
		paf::rtc::Tick tick;
		paf::rtc::ConvertDateTimeToTick(&srcDt, &tick);
		paf::rtc::Tick utcTick = tick - 1000000LL * static_cast<int64_t>(baseOff);
		int ret = paf::rtc::ConvertTickToDateTime(&utcTick, &utcDt, 0);
		if (ret != 0)
			return ret;
	}

	int sysOff = CalGetTzBaseOffsetSec(122);
	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&utcDt, &tick);
	paf::rtc::Tick localTick = tick + 1000000LL * static_cast<int64_t>(sysOff);
	return paf::rtc::ConvertTickToDateTime(&localTick, &outDt, 0);
}

/* 0x81046220 */
int CalConvertUtcToTz(const paf::rtc::DateTime &utcDt, int16_t dstTz,
		      paf::rtc::DateTime &outDt, const int32_t &overrideOffset)
{
	int32_t offset = overrideOffset;
	if (offset == -1) {
		CalendarSystemInfo *sys;
		if (dstTz == 122 && (sys = CalendarSystemInfo::Instance()) != NULL &&
		    !sys->m_autoSummerTime) {
			offset = CalGetTzBaseOffsetSec(122);
		} else {
			paf::rtc::DateTime sysLocal;
			CalConvertToSystemLocal(utcDt, -1, sysLocal);
			offset = CalGetTzOffsetSecWithDst(dstTz, sysLocal, false);
		}
	}

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&utcDt, &tick);
	paf::rtc::Tick outTick = tick + 1000000LL * static_cast<int64_t>(offset);
	return paf::rtc::ConvertTickToDateTime(&outTick, &outDt, 0);
}

/* 0x81046300 */
int CalConvertTzToUtc(int16_t srcTz, const paf::rtc::DateTime &localDt,
		      paf::rtc::DateTime &outDt, const int32_t &overrideOffset)
{
	int32_t offset = overrideOffset;
	if (offset == -1) {
		CalendarSystemInfo *sys;
		if (srcTz == 122 && (sys = CalendarSystemInfo::Instance()) != NULL &&
		    !sys->m_autoSummerTime) {
			offset = CalGetTzBaseOffsetSec(122);
		} else {
			paf::rtc::DateTime sysLocal;
			CalConvertToSystemLocal(localDt, srcTz, sysLocal);
			offset = CalGetTzOffsetSecWithDst(srcTz, sysLocal, true);
		}
	}

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&localDt, &tick);
	paf::rtc::Tick outTick = tick - 1000000LL * static_cast<int64_t>(offset);
	return paf::rtc::ConvertTickToDateTime(&outTick, &outDt, 0);
}

/* 0x810463de */
int CalDateTimeConvertTz(const paf::rtc::DateTime &src, int16_t srcTz, int16_t dstTz,
			 paf::rtc::DateTime &dst, int32_t srcOffset)
{
	if (srcTz == dstTz) {
		dst = src;
		return 0;
	}

	if (srcTz >= 0 && srcTz < 122 && dstTz == -1)
		return CalConvertTzToUtc(srcTz, src, dst, srcOffset);

	if (srcTz == -1) {
		if (dstTz >= 0 && dstTz < 122)
			return CalConvertUtcToTz(src, dstTz, dst, srcOffset);
		if (dstTz == 122)
			return CalConvertUtcToTz(src, 122, dst, kDefaultTzOffsetOverride);
	}

	if (srcTz == 122) {
		if (dstTz == -1)
			return CalConvertTzToUtc(122, src, dst, kDefaultTzOffsetOverride);
		if (dstTz >= 0 && dstTz < 122) {
			paf::rtc::DateTime utcDt;
			int ret = CalConvertTzToUtc(122, src, utcDt, kDefaultTzOffsetOverride);
			if (ret == 0)
				ret = CalConvertUtcToTz(utcDt, dstTz, dst, kDefaultTzOffsetOverride);
			return ret;
		}
	}

	if (srcTz >= 0 && srcTz < 122 && dstTz == 122) {
		paf::rtc::DateTime utcDt;
		int ret = CalConvertTzToUtc(srcTz, src, utcDt, kDefaultTzOffsetOverride);
		if (ret == 0)
			ret = CalConvertUtcToTz(utcDt, 122, dst, kDefaultTzOffsetOverride);
		return ret;
	}

	return kCalErrInvalidTz;
}

/* 0x81046578 */
bool CalGetTzOffsetForDate(int16_t tzIndex, const paf::rtc::DateTime &dt, int32_t *outOffset)
{
	*outOffset = -1;
	bool isDst = false;

	CalendarSystemInfo *sys = NULL;
	if (tzIndex != 122 || (sys = CalendarSystemInfo::Instance()) == NULL || sys->m_autoSummerTime) {
		int32_t resolved = tzIndex;
		if (tzIndex != -1 && tzIndex != 124) {
			if (tzIndex == 122) {
				CalendarSystemInfo *sys2 = CalendarSystemInfo::Instance();
				if (sys2 != NULL)
					resolved = sys2->m_langParam;
			}

			SceDateTime copyDt;
			CalDateTimeCopy(copyDt, dt);
			if (CalRtcIsSummerTime(static_cast<int16_t>(resolved), &copyDt) == 1)
				isDst = true;

			if (isDst) {
				CalRtcTimeZoneEntry entry;
				if (CalRtcGetTimeZoneEntry(resolved, &entry) == 0)
					*outOffset = 60 * entry.utcOffsetMinutes + 3600;
			}
		}
	}

	return isDst;
}

/* 0x81046622 */
bool CalGetTzDstTransitions(int16_t tzIndex, CalRtcDstTransitionSpec &outStart,
			    CalRtcDstTransitionSpec &outEnd)
{
	if (tzIndex == -1)
		return false;

	int32_t resolved = tzIndex;
	if (tzIndex == 122) {
		CalendarSystemInfo *sys = CalendarSystemInfo::Instance();
		if (sys != NULL)
			resolved = sys->m_langParam;
	}

	CalRtcTimeZoneEntry entry;
	if (CalRtcGetTimeZoneEntry(resolved, &entry) != 0)
		return false;

	outStart = entry.dstStart;
	outEnd = entry.dstEnd;
	return true;
}

/* 0x81046702 */
int CalDateTimeShiftByTzBase(int16_t tzIndex, const paf::rtc::DateTime &inDt,
			     bool subtract, paf::rtc::DateTime &outDt)
{
	int baseOff = CalGetTzBaseOffsetSec(tzIndex);
	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&inDt, &tick);

	int64_t deltaUs = 1000000LL * static_cast<int64_t>(baseOff);
	paf::rtc::Tick outTick = subtract ? (tick - deltaUs) : (tick + deltaUs);

	return paf::rtc::ConvertTickToDateTime(&outTick, &outDt, 0);
}
