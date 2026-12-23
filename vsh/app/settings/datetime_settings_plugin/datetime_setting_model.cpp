/*
 * SceSettings datetime_settings_plugin DateTimeSettingsModel
 * (0x81186d20..0x81187150 CEX):
 * Registry-backed date/time format, timezone, DST, and RTC synchronization model.
 */
#include <scetypes.h>
#include <std/string.h>
#include <rtc.h>
#include <datetime/datetime.h>
#include "datetime_settings_plugin.h"

struct SceRegMgrKeysInfo {
	SceUInt32 size;
	const char *name;
	SceUInt16 type;
	SceUInt16 len;
	SceInt32 value;
};

extern "C" {
int32_t sceRegMgrGetKeys(const char *category, SceRegMgrKeysInfo *keys, int32_t count);
int32_t SceShellUtil_40DFAC6B(const wchar_t *dateFmt, const wchar_t *timeFmt);
}

int rtcUtilSetLocalTime(const SceDateTime *localTime);
int rtcUtilSetConf(int dateFormat, int timeFormat, int regTimeZone, int autoSummerTime);
int rtcUtilHasSummerTime(int regTimeZone);

DateTimeSettingsModel::~DateTimeSettingsModel()
{
}

/* 0x81186d20 */
DateTimeSettingsModel *DateTimeSettingsModel::Instance()
{
	static DateTimeSettingsModel s_instance;
	return &s_instance;
}

/* 0x81186d80 */
SceInt32 DateTimeSettingsModel::ApplyRtcConf()
{
	int dateFmt = 0;
	switch (m_dateFormat) {
	case 0:
		dateFmt = 0;
		break;
	case 1:
		dateFmt = 1;
		break;
	case 2:
		dateFmt = 2;
		break;
	default:
		break;
	}

	int timeFmt = 0;
	switch (m_timeFormat) {
	case 0:
		timeFmt = 0;
		break;
	case 1:
		timeFmt = 1;
		break;
	default:
		break;
	}

	return rtcUtilSetConf(dateFmt, timeFmt, m_timeZone, m_autoSummerTime);
}

/* 0x81186dcc */
const wchar_t *DateTimeSettingsModel::GetDateFormatString()
{
	switch (m_dateFormat) {
	case 0:
		return L"%Y/%m/%d";
	case 1:
		return L"%d/%m/%Y";
	case 2:
		return L"%m/%d/%Y";
	default:
		return L"%Y/%m/%d";
	}
}

/* 0x81186ed6 */
const wchar_t *DateTimeSettingsModel::GetDateTimeFormatString(bool showSeconds)
{
	if (m_timeFormat == 0)
		return showSeconds ? L"%x %I:%M:%S %p" : L"%x %I:%M %p";
	if (m_timeFormat == 1)
		return showSeconds ? L"%x %H:%M:%S" : L"%x %H:%M";
	return showSeconds ? L"%x %H:%M:%S" : L"%x %H:%M";
}

/* 0x81186f2a */
void DateTimeSettingsModel::FormatDateTime(const SceDateTime *dt, paf::wstring *out,
					   bool showSeconds)
{
	wchar_t buf[64] = { 0 };
	paf::datetime::DateTime pdt(dt->year, dt->month, dt->day, dt->hour, dt->minute,
				    dt->second, dt->microsecond);
	pdt.Format(buf, 64, GetDateTimeFormatString(showSeconds), false);
	out->assign(buf, sce_paf_wcslen(buf));
}

/* 0x81186e0a */
SceInt32 DateTimeSettingsModel::ApplyPafDateTimeFormat()
{
	paf::datetime::DateTime::SetDateFormat(GetDateFormatString());
	const wchar_t *timeFmt;
	if (m_timeFormat == 0)
		timeFmt = L"%I:%M %p";
	else if (m_timeFormat == 1)
		timeFmt = L"%H:%M";
	else
		timeFmt = L"%H:%M:%S";
	paf::datetime::DateTime::SetTimeFormat(timeFmt);
	paf::datetime::DateTime::SetDateTimeFormat(L"%x  %X");

	const wchar_t *dateFmt = GetDateFormatString();
	if (m_timeFormat == 0)
		timeFmt = L"%I:%M %p";
	else if (m_timeFormat == 1)
		timeFmt = L"%H:%M";
	else
		timeFmt = L"%H:%M:%S";
	return SceShellUtil_40DFAC6B(dateFmt, timeFmt);
}

/* 0x81186e8a */
SceInt32 DateTimeSettingsModel::SetDateFormat(SceInt32 fmt)
{
	m_dateFormat = fmt;
	ApplyPafDateTimeFormat();
	return ApplyRtcConf();
}

/* 0x81186e9c */
SceInt32 DateTimeSettingsModel::SetTimeFormat(SceInt32 fmt)
{
	m_timeFormat = fmt;
	ApplyPafDateTimeFormat();
	return ApplyRtcConf();
}

/* 0x81186eae */
SceInt32 DateTimeSettingsModel::SetTimeZone(SceInt32 tz)
{
	m_timeZone = tz;
	return ApplyRtcConf();
}

/* 0x81186eb8 */
SceInt32 DateTimeSettingsModel::SetAutoSummerTime(SceInt32 enable)
{
	m_autoSummerTime = enable;
	return ApplyRtcConf();
}

/* 0x81186ec2 */
bool DateTimeSettingsModel::HasSummerTime()
{
	return rtcUtilHasSummerTime(m_timeZone) != 0;
}

SceInt32 DateTimeSettingsModel::GetDateFormat()
{
	return m_dateFormat;
}

SceInt32 DateTimeSettingsModel::GetTimeFormat()
{
	return m_timeFormat;
}

/* 0x81186fda */
SceInt32 DateTimeSettingsModel::GetCurrentDateTime(SceDateTime *out)
{
	SceDateTime local;
	sceRtcGetCurrentClockLocalTime(&local);
	out->year = local.year;
	out->month = local.month;
	out->day = local.day;
	out->hour = local.hour;
	out->minute = local.minute;
	out->second = local.second;
	out->microsecond = local.microsecond;
	return 0;
}

/* 0x81187030 */
SceInt32 DateTimeSettingsModel::SetDateTime(const SceDateTime *dt)
{
	SceDateTime local;
	local.year = dt->year;
	local.month = dt->month;
	local.day = dt->day;
	local.hour = dt->hour;
	local.minute = dt->minute;
	local.second = dt->second;
	local.microsecond = dt->microsecond;
	return rtcUtilSetLocalTime(&local);
}

/* 0x8118708e */
SceInt16 DateTimeSettingsModel::GetMinYear()
{
	return 2000;
}

/* 0x81187094 */
SceInt16 DateTimeSettingsModel::GetMaxYear()
{
	return 2099;
}

/* 0x8118709c */
SceInt32 DateTimeSettingsModel::LoadFromRegistry()
{
	SceRegMgrKeysInfo keys[4];
	sce_paf_memset(keys, 0, sizeof(keys));

	keys[0].size = sizeof(SceRegMgrKeysInfo);
	keys[0].name = "date_format";
	keys[0].type = 2;
	keys[0].len = 4;

	keys[1].size = sizeof(SceRegMgrKeysInfo);
	keys[1].name = "time_format";
	keys[1].type = 2;
	keys[1].len = 4;

	keys[2].size = sizeof(SceRegMgrKeysInfo);
	keys[2].name = "time_zone";
	keys[2].type = 2;
	keys[2].len = 4;

	keys[3].size = sizeof(SceRegMgrKeysInfo);
	keys[3].name = "auto_summer_time";
	keys[3].type = 2;
	keys[3].len = 4;

	SceInt32 ret = sceRegMgrGetKeys("/CONFIG/DATE", keys, 4);
	if (ret < 0)
		return ret;

	m_dateFormat = keys[0].value;
	m_timeFormat = keys[1].value;
	m_timeZone = keys[2].value;
	m_autoSummerTime = keys[3].value;
	return 0;
}
