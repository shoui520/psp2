/*
 * UI date/time string formatting helpers (0x810154dc..0x81015be8).
 */
#include <std/string.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include "calendar_review_dialog_plugin.h"
#include "cal_ui_const.h"

using namespace paf;

/* Resource hash for "%1 - %2" range format string */
static const uint32_t kHashRangeFmt = 0x0FA17713u;

/* 0x810154dc */
wstring CalendarFormatDateOrDateTime(const string &compactDt, bool dateOnly)
{
	uint16_t year = (uint16_t)CalDateStrGetYear(compactDt);
	uint16_t month = (uint16_t)CalDateStrGetMonth(compactDt);
	uint16_t day = (uint16_t)CalDateStrGetDay(compactDt);
	uint16_t hour = (uint16_t)CalDateStrGetHour(compactDt);
	uint16_t minute = (uint16_t)CalDateStrGetMinute(compactDt);
	datetime::DateTime dt(year, month, day, hour, minute, 0, 0);

	wchar_t buf[24];
	buf[0] = L'\0';
	sce_paf_memset(buf + 1, 0, sizeof(buf) - sizeof(wchar_t));
	if (dateOnly)
		dt.Format(buf, 23, L"%x", false);
	else
		dt.Format(buf, 23, L"%c", false);
	return wstring(buf);
}

/* 0x810155b0 */
wstring CalendarFormatDateStr(const string &compactDt)
{
	uint16_t year = (uint16_t)CalDateStrGetYear(compactDt);
	uint16_t month = (uint16_t)CalDateStrGetMonth(compactDt);
	uint16_t day = (uint16_t)CalDateStrGetDay(compactDt);
	uint16_t hour = (uint16_t)CalDateStrGetHour(compactDt);
	uint16_t minute = (uint16_t)CalDateStrGetMinute(compactDt);
	datetime::DateTime dt(year, month, day, hour, minute, 0, 0);

	wchar_t buf[24];
	buf[0] = L'\0';
	sce_paf_memset(buf + 1, 0, sizeof(buf) - sizeof(wchar_t));
	dt.Format(buf, 23, L"%x", false);
	return wstring(buf);
}

/* 0x81015666 */
wstring CalendarFormatRtcDate(const rtc::DateTime &dt)
{
	string compact = CalFormatRtcDateTime(dt, false);
	return CalendarFormatDateStr(compact);
}

/* 0x810156ae */
wstring CalendarFormatTimeStr(const string &compactDt)
{
	wstring out;
	uint16_t year = (uint16_t)CalDateStrGetYear(compactDt);
	uint16_t month = (uint16_t)CalDateStrGetMonth(compactDt);
	uint16_t day = (uint16_t)CalDateStrGetDay(compactDt);
	uint16_t hour = (uint16_t)CalDateStrGetHour(compactDt);
	uint16_t minute = (uint16_t)CalDateStrGetMinute(compactDt);
	datetime::DateTime dt(year, month, day, hour, minute, 0, 0);

	wchar_t buf[24];
	buf[0] = L'\0';
	sce_paf_memset(buf + 1, 0, sizeof(buf) - sizeof(wchar_t));
	dt.Format(buf, 23, L"%X", false);
	out.assign(buf, sce_paf_wcslen(buf));
	return out;
}

/* 0x81015768 */
wstring CalendarFormatRtcTime(const rtc::DateTime &dt)
{
	wstring out;
	datetime::DateTime d(dt.year, dt.month, dt.day, dt.hour, dt.minute, 0, 0);

	wchar_t buf[24];
	buf[0] = L'\0';
	sce_paf_memset(buf + 1, 0, sizeof(buf) - sizeof(wchar_t));
	d.Format(buf, 23, L"%X", false);
	out.assign(buf, sce_paf_wcslen(buf));
	return out;
}

/* 0x81015800 */
wstring CalendarFormatTimeRange(Plugin *plugin, const string &startDt, const string &endDt)
{
	const wchar_t *fmt = plugin->GetString(IDParam(kHashRangeFmt));
	wstring startStr = CalendarFormatTimeStr(startDt);
	wstring endStr = CalendarFormatTimeStr(endDt);
	return MsgDialogFormat(fmt, startStr.c_str(), endStr.c_str());
}

/* 0x810158fa */
wstring CalendarFormatDateRange(Plugin *plugin, const string &startDt, const string &endDt)
{
	const wchar_t *fmt = plugin->GetString(IDParam(kHashRangeFmt));
	wstring startStr = CalendarFormatDateStr(startDt);
	wstring endStr = CalendarFormatDateStr(endDt);
	return MsgDialogFormat(fmt, startStr.c_str(), endStr.c_str());
}

/* 0x810159f4 */
wstring CalendarFormatDateTimeRange(Plugin *plugin, const string &startDt, const string &endDt)
{
	const wchar_t *fmt = plugin->GetString(IDParam(kHashRangeFmt));
	wstring startStr = CalendarFormatDateOrDateTime(startDt, false);
	wstring endStr = CalendarFormatDateOrDateTime(endDt, false);
	return MsgDialogFormat(fmt, startStr.c_str(), endStr.c_str());
}

/* 0x81015af2 */
int CalendarAddDays(const rtc::DateTime &inDt, int days, rtc::DateTime &outDt)
{
	rtc::Tick tick;
	rtc::Tick nextTick;
	rtc::ConvertDateTimeToTick(&inDt, &tick);
	rtc::TickAddDays(&nextTick, &tick, days);
	rtc::ConvertTickToDateTime(&nextTick, &outDt, NULL);
	return 0;
}
