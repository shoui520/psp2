/*
 * Sony CalendarCore compact / iCalendar / SQL / RFC3339 date string utilities
 * (0x8101bc7e..0x8101e5da).
 */
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>

#include "calendar_core_types.h"

namespace {

static const paf::string kSepSlash("/");
static const paf::string kSepHyphen("-");
static const paf::string kSepColon(":");
static const paf::string kSepSpace(" ");
static const paf::string kSepTimeT("T");
static const paf::string kSuffixUtcZ("Z");
static const paf::string kZeroZero("00");
static const paf::string kDateSep(kSepSlash);
static const paf::string kTimeSep(kSepColon);
static const paf::string kDateTimeSep(kSepSpace);

} /* namespace */

/* 0x8101bc7e */
int CalDateStrGetYear(const paf::string &str)
{
	paf::string part("");
	if (str.size() >= 4u)
		part = str.substr(0, 4);
	return (uint16_t)sce_paf_atoi(part.c_str());
}

/* 0x8101bd1a */
int CalDateStrGetMonth(const paf::string &str)
{
	paf::string part("");
	if (str.size() >= 6u)
		part = str.substr(4, 2);
	return (uint16_t)sce_paf_atoi(part.c_str());
}

/* 0x8101bdb6 */
int CalDateStrGetDay(const paf::string &str)
{
	paf::string part("");
	if (str.size() >= 8u)
		part = str.substr(6, 2);
	return (uint16_t)sce_paf_atoi(part.c_str());
}

/* 0x8101be52 */
int CalDateStrGetHour(const paf::string &str)
{
	paf::string part("");
	if (str.size() >= 10u)
		part = str.substr(8, 2);
	return (uint16_t)sce_paf_atoi(part.c_str());
}

/* 0x8101beee */
int CalDateStrGetMinute(const paf::string &str)
{
	paf::string part("");
	if (str.size() >= 12u)
		part = str.substr(10, 2);
	return (uint16_t)sce_paf_atoi(part.c_str());
}

/* 0x8101bf8c */
paf::string CalFormatTwoDigits(uint16_t value)
{
	char buf[24];
	sce_paf_snprintf(buf, sizeof(buf), "%02d", value);
	paf::string out;
	out.assign(buf, sce_paf_strlen(buf));
	return out;
}

/* 0x8101bfe4 */
paf::string CalFormatRtcDateTime(const paf::rtc::DateTime &dt, bool dateOnly)
{
	paf::string out;
	char buf[24];

	sce_paf_snprintf(buf, sizeof(buf), "%04d", dt.year);
	out.append(buf);
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.month);
	out.append(buf);
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.day);
	out.append(buf);

	if (!dateOnly) {
		sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.hour);
		out.append(buf);
		sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.minute);
		out.append(buf);
		sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.second);
		out.append(buf);
	}
	return out;
}

/* 0x8101c442 */
paf::string CalFormatCompactToIcal(const paf::string &compactStr, bool dateOnly)
{
	paf::string out("");
	if (compactStr.size() >= 8u) {
		out = compactStr.substr(0, 4) + compactStr.substr(4, 2) + compactStr.substr(6, 2);
		if (!dateOnly && compactStr.size() >= 14u) {
			out.append(kSepTimeT + compactStr.substr(8, 2) +
				   compactStr.substr(10, 2) + compactStr.substr(12, 2));
		}
	}
	return out;
}

/* 0x8101c968 */
paf::string CalFormatRtcToIcal(const paf::rtc::DateTime &dt, bool dateOnly)
{
	char yearBuf[64];
	char partBuf[24];

	sce_paf_snprintf(yearBuf, sizeof(yearBuf), "%lld", (int64_t)dt.year);
	paf::string yearStr(yearBuf);

	sce_paf_snprintf(partBuf, sizeof(partBuf), "%02d", dt.month);
	paf::string monthStr(partBuf);

	sce_paf_snprintf(partBuf, sizeof(partBuf), "%02d", dt.day);
	paf::string dayStr(partBuf);

	paf::string out = yearStr + monthStr + dayStr;

	if (!dateOnly) {
		sce_paf_snprintf(partBuf, sizeof(partBuf), "%02d", dt.hour);
		paf::string hourStr(partBuf);

		sce_paf_snprintf(partBuf, sizeof(partBuf), "%02d", dt.minute);
		paf::string minStr(partBuf);

		sce_paf_snprintf(partBuf, sizeof(partBuf), "%02d", dt.second);
		paf::string secStr(partBuf);

		out.append(kSepTimeT + hourStr + minStr + secStr);
	}
	return out;
}

/* 0x8101cef0 */
paf::string CalFormatRtcToRfc3339Utc(const paf::rtc::DateTime &dt)
{
	paf::string out("");
	char buf[24];

	sce_paf_snprintf(buf, sizeof(buf), "%04d", dt.year);
	out.append(buf);
	out.append("-");
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.month);
	out.append(buf);
	out.append("-");
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.day);
	out.append(buf);
	out.append("T");
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.hour);
	out.append(buf);
	out.append(":");
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.minute);
	out.append(buf);
	out.append(":");
	sce_paf_snprintf(buf, sizeof(buf), "%02d", dt.second);
	out.append(buf);
	out.append("Z");
	return out;
}

/* 0x8101d584 */
paf::string CalFormatCompactToIcalUtc(const paf::string &compactStr)
{
	return CalFormatCompactToIcal(compactStr, false) + kSuffixUtcZ;
}

/* 0x8101d668 */
paf::string CalFormatRtcToIcalUtc(const paf::rtc::DateTime &dt)
{
	return CalFormatRtcToIcal(dt, false) + kSuffixUtcZ;
}

/* 0x8101d74c */
paf::string CalStripTAndZ(const paf::string &icalStr)
{
	paf::string out(icalStr);
	if (icalStr.size() >= 8u) {
		out = icalStr.substr(0, 8);
		if (icalStr.size() >= 15u)
			out.append(icalStr.substr(9, 6));
	}
	return out;
}

/* 0x8101d838 */
paf::string CalFormatCompactToSql(const paf::string &compactStr)
{
	paf::string out("");
	if (compactStr.size() >= 8u) {
		out.append(compactStr.substr(0, 4));
		out.append(kSepHyphen);
		out.append(compactStr.substr(4, 2));
		out.append(kSepHyphen);
		out.append(compactStr.substr(6, 2));
		if (compactStr.size() >= 14u) {
			out.append(" ");
			out.append(compactStr.substr(8, 2));
			out.append(kTimeSep);
			out.append(compactStr.substr(10, 2));
			out.append(kTimeSep);
			out.append(compactStr.substr(12, 2));
		}
	}
	return out;
}

/* 0x8101dd2a */
paf::string CalParseSqlToCompact(const paf::string &sqlStr)
{
	paf::string out("");
	size_t hyLen = kSepHyphen.size();
	size_t dtLen = kDateTimeSep.size();
	size_t tmLen = kTimeSep.size();

	size_t monthPos = 4u + hyLen;
	size_t dayPos = 6u + 2u * hyLen;
	size_t dateMinLen = 8u + 2u * hyLen;
	size_t hourPos = 8u + 2u * hyLen + dtLen;
	size_t minPos = 10u + 2u * hyLen + dtLen + tmLen;
	size_t secPos = 12u + 2u * hyLen + dtLen + 2u * tmLen;
	size_t fullMinLen = 14u + 2u * hyLen + dtLen + 2u * tmLen;

	if (sqlStr.size() >= dateMinLen) {
		out.append(sqlStr.substr(0, 4));
		out.append(sqlStr.substr(monthPos, 2));
		out.append(sqlStr.substr(dayPos, 2));
		if (sqlStr.size() >= fullMinLen) {
			out.append(sqlStr.substr(hourPos, 2));
			out.append(sqlStr.substr(minPos, 2));
			out.append(sqlStr.substr(secPos, 2));
		}
	}
	return out;
}

/* 0x8101e0c0 */
paf::string CalConvertRfc3339ToCompact(const paf::string &rfc3339)
{
	paf::string out("");
	size_t hyLen = kSepHyphen.size();
	size_t tLen = kSepTimeT.size();
	size_t tmLen = kTimeSep.size();

	size_t monthPos = 4u + hyLen;
	size_t dayPos = 6u + 2u * hyLen;
	size_t dateMinLen = 8u + 2u * hyLen;
	size_t hourPos = 8u + 2u * hyLen + tLen;
	size_t minPos = 10u + 2u * hyLen + tLen + tmLen;
	size_t secPos = 12u + 2u * hyLen + tLen + 2u * tmLen;
	size_t fullMinLen = 14u + 2u * hyLen + tLen + 2u * tmLen;

	if (rfc3339.size() >= dateMinLen) {
		out.append(rfc3339.substr(0, 4));
		out.append(rfc3339.substr(monthPos, 2));
		out.append(rfc3339.substr(dayPos, 2));
		if (rfc3339.size() >= fullMinLen) {
			out.append(rfc3339.substr(hourPos, 2));
			out.append(rfc3339.substr(minPos, 2));
			out.append(rfc3339.substr(secPos, 2));
		}
	}
	return out;
}
