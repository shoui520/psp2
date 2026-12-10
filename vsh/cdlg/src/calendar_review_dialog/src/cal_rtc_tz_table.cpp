/*
 * Sony libSceRtcUtil timezone table and DST evaluation helpers linked into
 * vs0:sys/external/libcdlg_calendar_review.suprx (0x810e31b8..0x810e3778).
 */
#include <stddef.h>
#include <std/string.h>
#include <scetypes.h>
#include <rtc.h>

#include "calendar_core_types.h"

#define CAL_RTC_TIMEZONE_COUNT		122
#define CAL_RTC_DEFAULT_TIMEZONE	29
#define CAL_RTC_DST_EXCEPTION_COUNT	2
#define CAL_RTC_DST_SKIP_RULE_COUNT	8
#define CAL_RTC_REG_KEY_COUNT		5U

struct CalRtcDstExceptionEntry {
	SceInt32 timeZoneId;
	SceUInt16 hasDst;
	CalRtcDstTransitionSpec dstStart;
	CalRtcDstTransitionSpec dstEnd;
	SceUInt16 alignmentPad;
};

struct CalRtcDstSkipRule {
	SceUInt32 timeZoneId;
	CalRtcDstTransitionSpec skipStart;
	CalRtcDstTransitionSpec skipEnd;
};

struct CalRtcRegKeySpec {
	const char *fullPath;
	const char *keyName;
	int *target;
};

extern "C" {
int sceRegMgrGetKeyInt(const char *category, const char *name, int *outVal);
}

static int s_regDateFormat = -1;
static int s_regTimeFormat = -1;
static int s_regTimeZone = -1;
static int s_regAutoSummerTime = -1;
static int s_regSummerTime = -1;

static const CalRtcRegKeySpec s_rtcRegKeys[CAL_RTC_REG_KEY_COUNT] = {
	{ "/CONFIG/DATE/date_format",      "date_format",      &s_regDateFormat },
	{ "/CONFIG/DATE/time_format",      "time_format",      &s_regTimeFormat },
	{ "/CONFIG/DATE/time_zone",        "time_zone",        &s_regTimeZone },
	{ "/CONFIG/DATE/auto_summer_time", "auto_summer_time", &s_regAutoSummerTime },
	{ "/CONFIG/DATE/summer_time",      "summer_time",      &s_regSummerTime }
};

/* 0x8116c0e8: 122 timezone entries (32 bytes each) */
static const CalRtcTimeZoneEntry s_timeZoneTable[CAL_RTC_TIMEZONE_COUNT] = {
	{ -660, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -660, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -600, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -540, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -480, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -480, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -420, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -420, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -420, 1, { 0,  4,  0,  2, 0, 1, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{ -360, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -360, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -360, 1, { 0,  4,  0,  2, 0, 1, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{ -360, 1, { 0,  4,  0,  2, 0, 1, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{ -360, 1, { 0,  4,  0,  2, 0, 1, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{ -300, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -300, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -300, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -300, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -300, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -270, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -240, 1, { 0,  9,  0,  0, 0, 1, 0 }, { 0,  4,  0,  0, 0, 0, 0 } },
	{ -240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -240, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -210, 1, { 0,  3,  0,  2, 0, 2, 0 }, { 0, 11,  0,  2, 0, 1, 0 } },
	{ -180, 1, { 0, 10,  0,  0, 0, 3, 0 }, { 0,  2,  0,  0, 0, 3, 0 } },
	{ -180, 1, { 0, 10,  0,  0, 0, 3, 0 }, { 0,  2,  0,  0, 0, 3, 0 } },
	{ -180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{ -120, 1, { 0,  4,  0,  2, 0, 1, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{ -120, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  -60, 1, { 0,  3,  0,  0, 0, 0, 0 }, { 0, 10,  0,  1, 0, 0, 0 } },
	{    0, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{    0, 1, { 0,  3,  0,  1, 0, 0, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{    0, 1, { 0,  3,  0,  1, 0, 0, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{    0, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{    0, 1, { 0,  3,  0,  1, 0, 0, 0 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  9,  0,  2, 0, 1, 0 }, { 0,  4,  0,  2, 0, 1, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{   60, 1, { 0,  3,  0,  2, 0, 0, 0 }, { 0, 10,  0,  3, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  0, 0, 0, 5 }, { 0, 10,  0,  1, 0, 0, 5 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  2, 0, 4, 5 }, { 0, 10,  0,  2, 0, 0, 0 } },
	{  120, 1, { 0,  4,  0,  0, 0, 0, 5 }, { 0,  9,  0,  0, 0, 0, 5 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  0, 0, 0, 5 }, { 0, 10,  0,  0, 0, 0, 5 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  0, 0, 0, 0 }, { 0, 10,  0,  0, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  120, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  120, 1, { 0,  3,  0,  3, 0, 0, 0 }, { 0, 10,  0,  4, 0, 0, 0 } },
	{  180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  210, 1, { 0,  3, 22,  0, 0, 0, 0 }, { 0,  9, 22,  0, 0, 0, 0 } },
	{  180, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  240, 1, { 0,  3,  0,  4, 0, 0, 0 }, { 0, 10,  0,  5, 0, 0, 0 } },
	{  240, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  270, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  300, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  300, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  330, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  345, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  360, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  360, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  360, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  420, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  480, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  480, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  480, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  480, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  480, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  480, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  540, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  540, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  570, 1, { 0, 10,  0,  2, 0, 1, 0 }, { 0,  4,  0,  3, 0, 1, 0 } },
	{  570, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  600, 1, { 0, 10,  0,  2, 0, 1, 0 }, { 0,  4,  0,  3, 0, 1, 0 } },
	{  600, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  720, 1, { 0,  9,  0,  2, 0, 0, 0 }, { 0,  4,  0,  3, 0, 1, 0 } },
	{  720, 1, { 0, 10,  0,  2, 0, 4, 0 }, { 0,  1,  0,  2, 0, 4, 0 } },
	{  780, 1, { 0,  9,  0,  3, 0, 0, 0 }, { 0,  4,  0,  4, 0, 1, 0 } },
	{ -360, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } },
	{  660, 0, { 0,  0,  0,  0, 0, 0, 0 }, { 0,  0,  0,  0, 0, 0, 0 } }
};

/* 0x8116d028: year-specific Brazil DST override exceptions */
static const CalRtcDstExceptionEntry s_dstExceptions[CAL_RTC_DST_EXCEPTION_COUNT] = {
	{ 27, 1, { 2014, 10, 19, 0, 0, 0, 0 }, { 2015, 2, 22, 0, 0, 0, 0 }, 0 },
	{ 28, 1, { 2014, 10, 19, 0, 0, 0, 0 }, { 2015, 2, 22, 0, 0, 0, 0 }, 0 }
};

/* 0x8116d070: Ramadan DST suspension windows */
static const CalRtcDstSkipRule s_dstSkipRules[CAL_RTC_DST_SKIP_RULE_COUNT] = {
	{ 33U, { 2014, 6, 28, 3, 0, 0, 0 }, { 2014, 8,  2, 2, 0, 0, 0 } },
	{ 33U, { 2015, 6, 13, 3, 0, 0, 0 }, { 2015, 7, 18, 2, 0, 0, 0 } },
	{ 33U, { 2016, 6,  4, 3, 0, 0, 0 }, { 2016, 7,  9, 2, 0, 0, 0 } },
	{ 33U, { 2017, 5, 27, 3, 0, 0, 0 }, { 2017, 7,  1, 2, 0, 0, 0 } },
	{ 72U, { 2014, 6, 27, 0, 0, 0, 0 }, { 2014, 8,  1, 0, 0, 0, 0 } },
	{ 72U, { 2015, 6, 18, 1, 0, 0, 0 }, { 2015, 7, 18, 0, 0, 0, 0 } },
	{ 72U, { 2016, 6,  7, 1, 0, 0, 0 }, { 2016, 7,  7, 0, 0, 0, 0 } },
	{ 72U, { 2017, 5, 27, 1, 0, 0, 0 }, { 2017, 6, 26, 0, 0, 0, 0 } }
};

/* 0x8116d170: registry time_zone value -> s_timeZoneTable index */
static const int s_timeZoneIndexMap[CAL_RTC_TIMEZONE_COUNT] = {
	  0,   1,   2,   3,   4,   5,   6,   8, 120,  10,  12,  14,  15,  16,  17,  18,
	 19,  20,  22,  24,  25,  26,  27,  29,  32,  33,  34,  35,  36,  37,  38,  39,
	 40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  54,  55,
	 56,  57,  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  71,
	 72,  73,  74,  75,  76,  77,  78,  79,  80,  81,  82,  83,  84,  85,  86,  87,
	 90,  88,  89,  91,  92,  93,  94,  95,  96,  97,  98, 101,  99, 100, 102, 103,
	104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 115, 117, 118, 119,   7,   9,
	 11,  13,  21,  23,  28,  30,  31, 114, 116, 121
};

/* 0x810e36e4 */
static __attribute__((noinline)) int CalRtcGetTimeZoneCount()
{
	return CAL_RTC_TIMEZONE_COUNT;
}

/* 0x810e36e8 */
static __attribute__((noinline)) const CalRtcTimeZoneEntry *CalRtcGetTimeZoneEntryPtr(int regTimeZone)
{
	if (regTimeZone < 0 || regTimeZone >= CAL_RTC_TIMEZONE_COUNT)
		regTimeZone = CAL_RTC_DEFAULT_TIMEZONE;
	return &s_timeZoneTable[s_timeZoneIndexMap[regTimeZone]];
}

/* 0x810e370c */
static __attribute__((noinline)) int CalRtcGetDstExceptionCount()
{
	return CAL_RTC_DST_EXCEPTION_COUNT;
}

/* 0x810e3710 */
static __attribute__((noinline)) int CalRtcGetDstSkipRuleCount()
{
	return CAL_RTC_DST_SKIP_RULE_COUNT;
}

/* 0x810e3714 */
static __attribute__((noinline)) const CalRtcDstExceptionEntry *CalRtcGetDstExceptionPtr(int index, int regTimeZone)
{
	if (index < 0 || index >= CAL_RTC_DST_EXCEPTION_COUNT)
		index = 0;
	if (s_dstExceptions[index].timeZoneId == s_timeZoneIndexMap[regTimeZone])
		return &s_dstExceptions[index];
	return NULL;
}

/* 0x810e3748 */
static __attribute__((noinline)) const CalRtcDstSkipRule *CalRtcGetDstSkipRulePtr(int index, int regTimeZone)
{
	if (index < 0 || index >= CAL_RTC_DST_SKIP_RULE_COUNT)
		index = 0;
	if ((int)s_dstSkipRules[index].timeZoneId == s_timeZoneIndexMap[regTimeZone])
		return &s_dstSkipRules[index];
	return NULL;
}

/* 0x810e31b8 */
static __attribute__((noinline)) int CalRtcResolveTransitionDate(SceUInt16 targetYear,
								 const CalRtcDstTransitionSpec *spec,
								 SceDateTime *outDateTime)
{
	if (spec == NULL || outDateTime == NULL)
		return -1;

	SceUInt16 year = (spec->year != 0) ? spec->year : targetYear;
	outDateTime->year = year;
	outDateTime->month = spec->month;

	if (spec->day != 0) {
		outDateTime->day = spec->day;
	} else {
		int daysInMonth = sceRtcGetDaysInMonth(year, spec->month);
		if (spec->weekIndex != 0) {
			int matchCount = 1;
			for (int day = 1; day <= daysInMonth; ++day) {
				if (sceRtcGetDayOfWeek(year, spec->month, day) == (int)spec->dayOfWeek) {
					if (matchCount == (int)spec->weekIndex) {
						outDateTime->day = (SceUInt16)day;
						break;
					}
					++matchCount;
				}
			}
		} else {
			for (int day = daysInMonth; day > 0; --day) {
				if (sceRtcGetDayOfWeek(year, spec->month, day) == (int)spec->dayOfWeek) {
					outDateTime->day = (SceUInt16)day;
					break;
				}
			}
		}
	}

	outDateTime->hour = spec->hour;
	outDateTime->minute = spec->minute;
	outDateTime->second = 0;
	outDateTime->microsecond = 0;
	return 0;
}

/* 0x810e3278 */
static __attribute__((noinline)) int CalRtcIsInDstRange(const SceDateTime *localTime,
							const CalRtcDstTransitionSpec *startSpec,
							const CalRtcDstTransitionSpec *endSpec,
							int adjustMode, SceBool *outInDst)
{
	if (localTime == NULL || startSpec == NULL || endSpec == NULL || outInDst == NULL)
		return -1;

	int yearSpanMode = 0;
	if (startSpec->month > endSpec->month) {
		if (startSpec->month > localTime->month || localTime->month > 12)
			yearSpanMode = 2;
		else
			yearSpanMode = 1;
	}

	SceUInt16 startYear = localTime->year;
	SceUInt16 endYear = localTime->year;
	if (yearSpanMode != 0) {
		if (yearSpanMode == 1)
			endYear = (SceUInt16)(localTime->year + 1);
		else
			startYear = (SceUInt16)(localTime->year - 1);
	}

	SceDateTime startDateTime;
	SceDateTime endDateTime;
	SceRtcTick startTick;
	SceRtcTick endTick;
	SceRtcTick currentTick;

	if (CalRtcResolveTransitionDate(startYear, startSpec, &startDateTime) != 0)
		return -1;
	if (sceRtcGetTick(&startDateTime, &startTick) != 0)
		return -1;
	if (CalRtcResolveTransitionDate(endYear, endSpec, &endDateTime) != 0)
		return -1;
	if (sceRtcGetTick(&endDateTime, &endTick) != 0)
		return -1;

	switch (adjustMode) {
	case 1:
		sceRtcTickAddHours(&startTick, &startTick, 1);
		break;
	case 2:
		sceRtcTickAddHours(&endTick, &endTick, -1);
		break;
	case 3:
		sceRtcTickAddHours(&endTick, &endTick, 1);
		break;
	case 4:
		sceRtcTickAddHours(&startTick, &startTick, -1);
		break;
	default:
		break;
	}

	sceRtcSetTick(&startDateTime, &startTick);
	sceRtcSetTick(&endDateTime, &endTick);

	if (sceRtcGetTick(localTime, &currentTick) != 0)
		return -1;

	int cmpStart = sceRtcCompareTick(&startTick, &currentTick);
	int cmpEnd = sceRtcCompareTick(&currentTick, &endTick);
	*outInDst = ((cmpStart == 0 || cmpStart == -1) && cmpEnd == -1) ? SCE_TRUE : SCE_FALSE;
	return 0;
}

/* 0x810e33d6 */
static __attribute__((noinline)) int CalRtcCheckDstActive(int regTimeZone,
							  const SceDateTime *localTime,
							  const CalRtcTimeZoneEntry *tzEntry,
							  int adjustMode, SceBool *outInDst)
{
	if (localTime == NULL || tzEntry == NULL || outInDst == NULL)
		return -1;

	if (CalRtcIsInDstRange(localTime, &tzEntry->dstStart, &tzEntry->dstEnd,
			       adjustMode, outInDst) != 0) {
		return -1;
	}

	if (*outInDst) {
		int skipCount = CalRtcGetDstSkipRuleCount();
		for (int i = 0; i < skipCount; ++i) {
			const CalRtcDstSkipRule *skipRule = CalRtcGetDstSkipRulePtr(i, regTimeZone);
			if (skipRule != NULL) {
				SceBool inSkipWindow = SCE_FALSE;
				int skipAdjust = 0;
				if (adjustMode == 1)
					skipAdjust = 3;
				else if (adjustMode == 2)
					skipAdjust = 4;

				if (CalRtcIsInDstRange(localTime, &skipRule->skipStart,
						       &skipRule->skipEnd,
						       skipAdjust, &inSkipWindow) != 0) {
					return -1;
				}
				if (inSkipWindow) {
					*outInDst = SCE_FALSE;
					return 0;
				}
			}
		}
	}
	return 0;
}

/* 0x810e348c */
static __attribute__((noinline)) int CalRtcResolveTimeZoneRule(int regTimeZone,
							       const SceDateTime *localTime,
							       CalRtcTimeZoneEntry *outEntry)
{
	const CalRtcTimeZoneEntry *baseEntry = CalRtcGetTimeZoneEntryPtr(regTimeZone);
	if (localTime == NULL || baseEntry == NULL)
		return -1;

	int yearSpanMode = 0;
	if (baseEntry->dstStart.month > baseEntry->dstEnd.month) {
		if (baseEntry->dstStart.month > localTime->month || localTime->month > 12)
			yearSpanMode = 2;
		else
			yearSpanMode = 1;
	}

	SceUInt16 startYear = localTime->year;
	SceUInt16 endYear = localTime->year;
	if (yearSpanMode != 0) {
		if (yearSpanMode == 1)
			endYear = (SceUInt16)(localTime->year + 1);
		else
			startYear = (SceUInt16)(localTime->year - 1);
	}

	int matchedException = -1;
	int exCount = CalRtcGetDstExceptionCount();
	for (int i = 0; i < exCount; ++i) {
		const CalRtcDstExceptionEntry *ex = CalRtcGetDstExceptionPtr(i, regTimeZone);
		if (ex != NULL &&
		    ex->dstStart.year == startYear &&
		    ex->dstEnd.year == endYear) {
			matchedException = i;
		}
	}

	outEntry->utcOffsetMinutes = baseEntry->utcOffsetMinutes;
	if (matchedException == -1) {
		outEntry->hasDst = baseEntry->hasDst;
		outEntry->dstStart = baseEntry->dstStart;
		outEntry->dstEnd = baseEntry->dstEnd;
	} else {
		const CalRtcDstExceptionEntry *ex =
			CalRtcGetDstExceptionPtr(matchedException, regTimeZone);
		outEntry->hasDst = ex->hasDst;
		outEntry->dstStart = ex->dstStart;
		outEntry->dstEnd = ex->dstEnd;
	}
	return 0;
}

/* 0x810e35f0 */
int CalRtcIsSummerTime(int regTimeZone, const SceDateTime *localTime)
{
	if (regTimeZone < 0 || regTimeZone >= CalRtcGetTimeZoneCount())
		return -1;
	if (localTime == NULL)
		return -1;

	for (unsigned int i = 0; i < CAL_RTC_REG_KEY_COUNT; ++i) {
		if (sceRegMgrGetKeyInt("/CONFIG/DATE",
				       s_rtcRegKeys[i].keyName,
				       s_rtcRegKeys[i].target) != 0) {
			break;
		}
	}

	SceBool inDst = SCE_FALSE;
	CalRtcTimeZoneEntry resolved;
	CalRtcResolveTimeZoneRule(regTimeZone, localTime, &resolved);
	if (s_regAutoSummerTime == 1 && (SceInt16)resolved.hasDst == 1) {
		if (CalRtcCheckDstActive(regTimeZone, localTime, &resolved, 0, &inDst) != 0)
			return -1;
	}
	return (int)inDst;
}

/* 0x810e36ac */
int CalRtcGetTimeZoneEntry(int regTimeZone, CalRtcTimeZoneEntry *outEntry)
{
	if (regTimeZone < 0 || regTimeZone >= CalRtcGetTimeZoneCount())
		return -1;
	if (outEntry == NULL)
		return -1;

	const CalRtcTimeZoneEntry *entry = CalRtcGetTimeZoneEntryPtr(regTimeZone);
	sce_paf_memcpy(outEntry, entry, sizeof(CalRtcTimeZoneEntry));
	return 0;
}
