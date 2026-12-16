/*
 * datetime_setting_model: singleton model for /CONFIG/DATE registry keys and RTC settings
 * (0x8103bec0..0x8103c154).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <rtc.h>
#include "initialsetup_plugin.h"

struct SceRegMgrKeysInfo {
	uint32_t size;
	const char *name;
	uint16_t type;
	uint16_t len;
	int32_t value;
};

extern "C" {
int32_t sceRegMgrGetKeys(const char *category, SceRegMgrKeysInfo *keys, int32_t count);
}

int32_t rtcUtilSetLocalTime(const SceDateTime *dt);
int32_t rtcUtilSetConf(int32_t dateFormat, int32_t timeFormat, int32_t timeZone,
		       int32_t autoSummerTime);

DateTimeSettingModel::~DateTimeSettingModel()
{
}

DateTimeSettingModel *DateTimeSettingModel::Instance()
{
	static DateTimeSettingModel s_instance;
	return &s_instance;
}

int32_t DateTimeSettingModel::ApplyRtcConf()
{
	int32_t dateFmt = 0;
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

	int32_t timeFmt = 0;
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

void DateTimeSettingModel::SetTimeZone(int32_t tz)
{
	m_timeZone = tz;
	ApplyRtcConf();
}

int32_t DateTimeSettingModel::GetDateFormat()
{
	return m_dateFormat;
}

int32_t DateTimeSettingModel::GetTimeFormat()
{
	return m_timeFormat;
}

int32_t DateTimeSettingModel::GetTimeZone()
{
	return m_timeZone;
}

int32_t DateTimeSettingModel::GetCurrentDateTime(SceDateTime *out)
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

int32_t DateTimeSettingModel::SetDateTime(const SceDateTime *dt)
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

int32_t DateTimeSettingModel::GetDefaultYear()
{
	return 2015;
}

void DateTimeSettingModel::GetDefaultDateTime(SceDateTime *out)
{
	out->year = 2015;
	out->month = 1;
	out->day = 1;
	out->hour = 0;
	out->minute = 0;
	out->second = 0;
	out->microsecond = 0;
}

int16_t DateTimeSettingModel::GetMinYear()
{
	return 2000;
}

int16_t DateTimeSettingModel::GetMaxYear()
{
	return 2099;
}

bool DateTimeSettingModel::HasStoredDateTime()
{
	SceRtcTick tick;
	return sceRtcGetCurrentTick(&tick) != static_cast<int32_t>(0x80251002);
}

int32_t DateTimeSettingModel::LoadFromRegistry()
{
	SceRegMgrKeysInfo keys[4];
	sce_paf_memset(keys, 0, sizeof(keys));
	for (int32_t i = 0; i < 4; ++i) {
		keys[i].size = sizeof(SceRegMgrKeysInfo);
		keys[i].type = 0;
		keys[i].len = 4;
	}
	keys[0].name = "date_format";
	keys[1].name = "time_format";
	keys[2].name = "time_zone";
	keys[3].name = "auto_summer_time";

	int32_t ret = sceRegMgrGetKeys("/CONFIG/DATE", keys, 4);
	if (ret == 0) {
		m_dateFormat = keys[0].value;
		m_timeFormat = keys[1].value;
		m_timeZone = keys[2].value;
		m_autoSummerTime = keys[3].value;
	}
	return ret;
}
