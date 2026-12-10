/*
 * Sony CalendarCore RTC DateTime utilities (0x81020d60..0x81021010).
 */
#include <rtc/rtc.h>

#include "calendar_core_types.h"

void CalDateTimeInitZero(paf::rtc::DateTime &dt)
{
	dt.year = 0;
	dt.month = 0;
	dt.day = 0;
	dt.hour = 0;
	dt.minute = 0;
	dt.second = 0;
	dt.microsecond = 0;
}

void CalDateTimeFromSeconds(paf::rtc::DateTime &outDt, uint64_t totalSeconds)
{
	uint16_t hours = (uint16_t)(totalSeconds / 3600ULL);
	uint16_t minutes = (uint16_t)((totalSeconds % 3600ULL) / 60ULL);
	outDt.year = 0;
	outDt.month = 0;
	outDt.day = 0;
	outDt.hour = hours;
	outDt.minute = minutes;
	outDt.second = 0;
	outDt.microsecond = 0;
}

int CalGetCurrentUtcString(paf::string &outStr)
{
	paf::rtc::Tick tick;
	paf::rtc::DateTime dt;

	int ret = paf::rtc::GetCurrentTick(&tick);
	if (ret == 0) {
		ret = paf::rtc::ConvertTickToDateTime(&tick, &dt, NULL);
		if (ret == 0)
			outStr = CalFormatRtcDateTime(dt, false);
	}
	return ret;
}

int CalDateTimeAddDuration(const paf::rtc::DateTime &inDt, bool subtract,
			   const paf::rtc::DateTime &delta, paf::rtc::DateTime &outDt)
{
	paf::rtc::Tick baseTick = 0;
	paf::rtc::Tick resultTick = 0;
	paf::rtc::DateTime tmpDt;

	paf::rtc::ConvertDateTimeToTick(&inDt, &baseTick);

	uint64_t deltaTicks =
		(uint64_t)delta.microsecond * 1000ULL +
		(uint64_t)delta.second * 1000000ULL +
		(uint64_t)delta.minute * 60000000ULL +
		(uint64_t)delta.hour * 3600000000ULL +
		(uint64_t)delta.day * 86400000000ULL;

	if (subtract)
		resultTick = baseTick - deltaTicks;
	else
		resultTick = baseTick + deltaTicks;

	int ret = paf::rtc::ConvertTickToDateTime(&resultTick, &tmpDt, NULL);
	if (ret == 0)
		outDt = tmpDt;
	return ret;
}

int CalDateTimeAddDays(const paf::rtc::DateTime &inDt, int days, paf::rtc::DateTime &outDt)
{
	paf::rtc::Tick baseTick;
	paf::rtc::Tick resultTick;

	paf::rtc::ConvertDateTimeToTick(&inDt, &baseTick);
	paf::rtc::TickAddDays(&resultTick, &baseTick, days);
	paf::rtc::ConvertTickToDateTime(&resultTick, &outDt, NULL);
	return 0;
}

void CalDateTimeCopy(SceDateTime &dst, const paf::rtc::DateTime &src)
{
	dst.year = src.year;
	dst.month = src.month;
	dst.day = src.day;
	dst.hour = src.hour;
	dst.minute = src.minute;
	dst.second = src.second;
	dst.microsecond = src.microsecond;
}
