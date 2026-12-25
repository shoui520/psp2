/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): RCO string lookup and
 * locale-aware date/time formatting helpers (0x8100407c..0x81005807).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <resource/resource/resource_obj.h>

#include "msg_dialog_util.h"
#include "calendar_bg_internal.h"
#include "cal_tz_const.h"

namespace {

static const uint32_t kHashMsgAm = 0xB43853C8u;
static const uint32_t kHashMsgPm = 0x2701888Fu;
static const uint32_t kHashDateFmt = 0xB29010AFu;
static const uint32_t kHashRangeFmt = 0x0FA17713u;

static inline paf::rtc::DateTime MakeRtcDateTime(const paf::string &dateStr)
{
	uint16_t year = static_cast<uint16_t>(CalDateStrGetYear(dateStr));
	uint16_t month = static_cast<uint16_t>(CalDateStrGetMonth(dateStr));
	uint16_t day = static_cast<uint16_t>(CalDateStrGetDay(dateStr));
	uint16_t hour = static_cast<uint16_t>(CalDateStrGetHour(dateStr));
	uint16_t minute = static_cast<uint16_t>(CalDateStrGetMinute(dateStr));
	paf::rtc::DateTime dt;
	dt.year = year;
	dt.month = month;
	dt.day = day;
	dt.hour = hour;
	dt.minute = minute;
	dt.second = 0;
	dt.microsecond = 0;
	return dt;
}

} /* namespace */

/* 0x8100407C */
int CalBgGetResourceString(uint32_t hash, paf::wstring &outStr, int numArg)
{
	paf::resource::ResourceObj::Option opt;
	paf::resource::ResourceObj rco("vs0:app/NPXS10092/calendar_bg_plugin.rco", &opt);

	int lang;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang) != 0)
		return -1;
	if (ScePafResource_42E4E566(&rco, lang, NULL) != 0)
		return -1;

	const wchar_t *str;
	uint32_t len = 0;
	if (rco.GetString(hash, &str, &len) != 0)
		return -1;

	if (numArg != 0) {
		wchar_t numBuf[32];
		sce_paf_swprintf(numBuf, 32, L"%d", numArg);
		outStr = MsgDialogFormat(str, numBuf);
	} else {
		outStr = str;
	}
	return 0;
}

/* 0x810041AC */
paf::wstring CalBgFormatTime(const paf::rtc::DateTime &dt)
{
	paf::string timeStr("");
	paf::wstring ampmStr(L"");

	int timeFmt = CalBgGetTimeFormat();
	switch (timeFmt) {
	case 0: {
		uint8_t hour12 = static_cast<uint8_t>(dt.hour % 12);
		if (hour12 == 0)
			hour12 = 12;

		char hourBuf[64];
		sce_paf_snprintf(hourBuf, sizeof(hourBuf), "%lld",
				 static_cast<long long>(hour12));
		timeStr.append(paf::string(hourBuf));
		timeStr.append(":");
		if (dt.minute < 10)
			timeStr.append("0");

		char minBuf[64];
		sce_paf_snprintf(minBuf, sizeof(minBuf), "%lld",
				 static_cast<long long>(dt.minute));
		timeStr.append(paf::string(minBuf));
		timeStr.append(" ");

		if (dt.hour < 12)
			CalBgGetResourceString(kHashMsgAm, ampmStr, 0);
		else
			CalBgGetResourceString(kHashMsgPm, ampmStr, 0);
		break;
	}
	case 1: {
		char hourBuf[64];
		sce_paf_snprintf(hourBuf, sizeof(hourBuf), "%lld",
				 static_cast<long long>(dt.hour));
		timeStr.append(paf::string(hourBuf));
		timeStr.append(":");
		if (dt.minute < 10)
			timeStr.append("0");

		char minBuf[64];
		sce_paf_snprintf(minBuf, sizeof(minBuf), "%lld",
				 static_cast<long long>(dt.minute));
		timeStr.append(paf::string(minBuf));
		break;
	}
	default:
		break;
	}

	paf::wstring wideTime;
	paf::common::Utf8ToUtf16(timeStr, &wideTime, 0);
	return wideTime + ampmStr;
}

/* 0x810047C6 */
paf::wstring CalBgFormatDateTime(const paf::rtc::DateTime &dt, bool dateOnly)
{
	wchar_t yearBuf[16];
	wchar_t monthBuf[8];
	wchar_t dayBuf[8];
	sce_paf_memset(yearBuf, 0, sizeof(yearBuf));
	sce_paf_memset(monthBuf, 0, sizeof(monthBuf));
	sce_paf_memset(dayBuf, 0, sizeof(dayBuf));

	sce_paf_swprintf(yearBuf, 16, L"%ld", dt.year);
	sce_paf_swprintf(monthBuf, 8, L"%ld", dt.month);
	sce_paf_swprintf(dayBuf, 8, L"%ld", dt.day);

	paf::wstring out(L"");
	CalBgGetResourceString(kHashDateFmt, out, 0);

	int dateFmt = CalBgGetDateFormat();
	switch (dateFmt) {
	case 0:
		out = MsgDialogFormat(out.c_str(), yearBuf, monthBuf, dayBuf);
		break;
	case 1:
		out = MsgDialogFormat(out.c_str(), dayBuf, monthBuf, yearBuf);
		break;
	case 2:
		out = MsgDialogFormat(out.c_str(), monthBuf, dayBuf, yearBuf);
		break;
	default:
		break;
	}

	if (!dateOnly) {
		out.append(L" ");
		out.append(CalBgFormatTime(dt));
	}
	return out;
}

/* 0x810049C6 */
paf::wstring CalBgFormatDateTime(const paf::string &dateStr, bool dateOnly)
{
	paf::rtc::DateTime dt = MakeRtcDateTime(dateStr);
	return CalBgFormatDateTime(dt, dateOnly);
}

/* 0x81004A3C */
paf::wstring CalBgFormatDate(const paf::rtc::DateTime &dt)
{
	wchar_t yearBuf[16];
	wchar_t monthBuf[8];
	wchar_t dayBuf[8];
	sce_paf_memset(yearBuf, 0, sizeof(yearBuf));
	sce_paf_memset(monthBuf, 0, sizeof(monthBuf));
	sce_paf_memset(dayBuf, 0, sizeof(dayBuf));

	sce_paf_swprintf(yearBuf, 16, L"%ld", dt.year);
	sce_paf_swprintf(monthBuf, 8, L"%ld", dt.month);
	sce_paf_swprintf(dayBuf, 8, L"%ld", dt.day);

	paf::wstring out(L"");
	CalBgGetResourceString(kHashDateFmt, out, 0);

	int dateFmt = CalBgGetDateFormat();
	switch (dateFmt) {
	case 0:
		out = MsgDialogFormat(out.c_str(), yearBuf, monthBuf, dayBuf);
		break;
	case 1:
		out = MsgDialogFormat(out.c_str(), dayBuf, monthBuf, yearBuf);
		break;
	case 2:
		out = MsgDialogFormat(out.c_str(), monthBuf, dayBuf, yearBuf);
		break;
	default:
		break;
	}

	return out;
}

/* 0x81004BDA */
paf::wstring CalBgFormatDate(const paf::string &dateStr)
{
	paf::rtc::DateTime dt = MakeRtcDateTime(dateStr);
	return CalBgFormatDate(dt);
}

/* 0x81004C4E */
paf::wstring CalBgFormatTimeRange(const paf::string &startStr, const paf::string &endStr)
{
	paf::wstring fmt(L"");
	CalBgGetResourceString(kHashRangeFmt, fmt, 0);

	paf::rtc::DateTime startDt = MakeRtcDateTime(startStr);
	paf::rtc::DateTime endDt = MakeRtcDateTime(endStr);

	return MsgDialogFormat(fmt.c_str(), CalBgFormatTime(startDt).c_str(),
			       CalBgFormatTime(endDt).c_str());
}

/* 0x81004DBA */
paf::wstring CalBgFormatDateRange(const paf::string &startStr, const paf::string &endStr)
{
	paf::wstring fmt(L"");
	CalBgGetResourceString(kHashRangeFmt, fmt, 0);

	paf::rtc::DateTime startDt = MakeRtcDateTime(startStr);
	paf::rtc::DateTime endDt = MakeRtcDateTime(endStr);

	return MsgDialogFormat(fmt.c_str(), CalBgFormatDate(startDt).c_str(),
			       CalBgFormatDate(endDt).c_str());
}

/* 0x81004F26 */
paf::wstring CalBgFormatDateTimeRange(const paf::string &startStr, const paf::string &endStr)
{
	paf::wstring fmt(L"");
	CalBgGetResourceString(kHashRangeFmt, fmt, 0);

	paf::rtc::DateTime startDt = MakeRtcDateTime(startStr);
	paf::rtc::DateTime endDt = MakeRtcDateTime(endStr);

	return MsgDialogFormat(fmt.c_str(), CalBgFormatDateTime(startDt, false).c_str(),
			       CalBgFormatDateTime(endDt, false).c_str());
}
