/*
 * CalendarDateTime implementation and compact YYYYMMDD[HHMMSS] parser
 * (0x8103a2e8..0x8103a504 and 0x810e8154).
 */
#include "calendar_core_types.h"
#include "cal_tz_const.h"
#include <std/stdlib.h>

/* 0x810e8154 */
void CalParseCompactDateTime(const paf::string &str, paf::rtc::DateTime &outDt)
{
	paf::string yearStr("");
	if (str.size() >= 4u)
		yearStr = str.substr(0, 4);
	outDt.year = yearStr.empty() ? 0 : static_cast<uint16_t>(sce_paf_atoi(yearStr.c_str()));

	paf::string monthStr("");
	if (str.size() >= 6u)
		monthStr = str.substr(4, 2);
	outDt.month = monthStr.empty() ? 0 : static_cast<uint16_t>(sce_paf_atoi(monthStr.c_str()));

	paf::string dayStr("");
	if (str.size() >= 8u)
		dayStr = str.substr(6, 2);
	outDt.day = dayStr.empty() ? 0 : static_cast<uint16_t>(sce_paf_atoi(dayStr.c_str()));

	paf::string hourStr("");
	if (str.size() >= 10u)
		hourStr = str.substr(8, 2);
	outDt.hour = hourStr.empty() ? 0 : static_cast<uint16_t>(sce_paf_atoi(hourStr.c_str()));

	paf::string minStr("");
	if (str.size() >= 12u)
		minStr = str.substr(10, 2);
	outDt.minute = minStr.empty() ? 0 : static_cast<uint16_t>(sce_paf_atoi(minStr.c_str()));

	paf::string secStr("");
	if (str.size() >= 14u)
		secStr = str.substr(12, 2);
	outDt.second = secStr.empty() ? 0 : static_cast<uint16_t>(sce_paf_atoi(secStr.c_str()));

	outDt.microsecond = 0;
}

/* 0x8103a2e8 */
CalendarDateTime::CalendarDateTime()
	: m_str(""),
	  m_tzIndex(0),
	  m_summerOffset(0),
	  m_tzOffset(-1)
{
	m_tzIndex = static_cast<int16_t>(CalendarSystemInfo::Instance()->m_langParam);
}

/* 0x8103a328 */
void CalendarDateTime::GetDateTime(paf::rtc::DateTime &outDt) const
{
	CalParseCompactDateTime(m_str, outDt);
}

/* 0x8103a330 */
int CalConvertCalendarDateTimeTz(CalendarDateTime &dt, int16_t targetTz)
{
	int ret = 0;

	if (dt.m_str.size() <= 8u) {
		dt.m_tzIndex = targetTz;
		paf::rtc::DateTime rtcDt;
		CalParseCompactDateTime(dt.m_str, rtcDt);
		int32_t dstOff = -1;
		if (CalGetTzOffsetForDate(dt.m_tzIndex, rtcDt, &dstOff))
			dt.m_tzOffset = dstOff;
		else
			dt.m_tzOffset = -1;
		return 0;
	}

	if (dt.m_tzIndex == 124) {
		if (dt.m_tzOffset == -1) {
			if (dt.m_summerOffset != 0) {
				paf::rtc::DateTime srcDt, utcDt;
				CalParseCompactDateTime(dt.m_str, srcDt);
				if (CalDateTimeAddSeconds(srcDt, true, dt.m_summerOffset, utcDt) == 0) {
					dt.m_str = CalFormatRtcDateTime(utcDt, false);
					dt.m_summerOffset = 0;
					dt.m_tzOffset = -1;
				}
			}
		} else {
			paf::rtc::DateTime srcDt, utcDt;
			CalParseCompactDateTime(dt.m_str, srcDt);
			if (CalDateTimeAddSeconds(srcDt, true, dt.m_tzOffset, utcDt) == 0) {
				dt.m_str = CalFormatRtcDateTime(utcDt, false);
				dt.m_summerOffset = 0;
				dt.m_tzOffset = -1;
			}
		}
		dt.m_tzIndex = -1;
	}

	if (targetTz != 123) {
		paf::rtc::DateTime srcDt, dstDt;
		CalParseCompactDateTime(dt.m_str, srcDt);
		ret = CalDateTimeConvertTz(srcDt, dt.m_tzIndex, targetTz, dstDt, dt.m_tzOffset);
		if (ret == 0) {
			dt.m_str = CalFormatRtcDateTime(dstDt, false);
			dt.m_tzIndex = targetTz;
			int32_t dstOff = -1;
			if (CalGetTzOffsetForDate(targetTz, dstDt, &dstOff))
				dt.m_tzOffset = dstOff;
			else
				dt.m_tzOffset = -1;
		}
	}

	return ret;
}
