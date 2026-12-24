/*
 * rtc.h: the real-time clock's error codes and records, under Sony's names and with Sony's
 * definitions (SDK Release 03.570.011, target/include/rtc.h). The kernel takes the records; user
 * code also the user library's functions, as user code needs them.
 */
#ifndef _SCE_RTC_RTC_H
#define _SCE_RTC_RTC_H

#include <scetypes.h>

#if !defined(_LANGUAGE_ASSEMBLY)

/* error codes */
#define SCE_RTC_ERROR_INVALID_VALUE		-2145054720	/* 0x80251000 */
#define SCE_RTC_ERROR_INVALID_POINTER		-2145054719	/* 0x80251001 */
#define SCE_RTC_ERROR_NOT_INITIALIZED		-2145054718	/* 0x80251002 */
#define SCE_RTC_ERROR_ALREADY_REGISTERD		-2145054717	/* 0x80251003 */
#define SCE_RTC_ERROR_NOT_FOUND			-2145054716	/* 0x80251004 */
#define SCE_RTC_ERROR_BAD_PARSE			-2145054592	/* 0x80251080 */
#define SCE_RTC_ERROR_INVALID_YEAR		-2145054591	/* 0x80251081 */
#define SCE_RTC_ERROR_INVALID_MONTH		-2145054590	/* 0x80251082 */
#define SCE_RTC_ERROR_INVALID_DAY		-2145054589	/* 0x80251083 */
#define SCE_RTC_ERROR_INVALID_HOUR		-2145054588	/* 0x80251084 */
#define SCE_RTC_ERROR_INVALID_MINUTE		-2145054587	/* 0x80251085 */
#define SCE_RTC_ERROR_INVALID_SECOND		-2145054586	/* 0x80251086 */
#define SCE_RTC_ERROR_INVALID_MICROSECOND	-2145054585	/* 0x80251087 */

/* a point in time: microseconds since 0001-01-01 00:00:00 */
typedef struct SceRtcTick {
	SceUInt64 tick;
} SceRtcTick;

/* sceRtcGetDayOfWeek's result */
#define SCE_RTC_DAYOFWEEK_SUNDAY	0
#define SCE_RTC_DAYOFWEEK_MONDAY	1
#define SCE_RTC_DAYOFWEEK_TUESDAY	2
#define SCE_RTC_DAYOFWEEK_WEDNESDAY	3
#define SCE_RTC_DAYOFWEEK_THURSDAY	4
#define SCE_RTC_DAYOFWEEK_FRIDAY	5
#define SCE_RTC_DAYOFWEEK_SATURDAY	6

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
extern "C" {
#endif	/* defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus) */

/* SceRtcUser */
int sceRtcGetCurrentTick(SceRtcTick *pTick);
int sceRtcGetCurrentClock(SceDateTime *pTime, int iTimeZone);
int sceRtcGetCurrentClockLocalTime(SceDateTime *pTime);
int sceRtcGetCurrentNetworkTick(SceRtcTick *pTick);
/* SceRtcUser exports the SDK does not declare, under the names of its stub library */
int sceRtcGetCurrentAdNetworkTick(SceRtcTick *pTick);
int sceRtcGetCurrentDebugNetworkTick(SceRtcTick *pTick);
unsigned int sceRtcGetTickResolution(void);
int sceRtcConvertUtcToLocalTime(const SceRtcTick *pUtc, SceRtcTick *pLocalTime);
int sceRtcConvertLocalTimeToUtc(const SceRtcTick *pLocalTime, SceRtcTick *pUtc);
int sceRtcIsLeapYear(int year);
int sceRtcGetDaysInMonth(int year, int month);
int sceRtcGetDayOfWeek(int year, int month, int day);
int sceRtcCheckValid(const SceDateTime *pTime);
/*
 * Sony's rtc.h includes <time.h> for these; ours declares them only after the SDK's time.h
 * (a module's private time.h can shadow it: libssl's), and not for the kernel, whose take an
 * unsigned int (rtc/rtc.h) and whose code may use another libc's time_t.
 */
#if !defined(PSP2_KERNEL) && defined(_TIME)
int sceRtcSetTime_t(SceDateTime *pTime, time_t iTime);
int sceRtcGetTime_t(const SceDateTime *pTime, time_t *piTime);
#endif
int sceRtcSetTime64_t(SceDateTime *pTime, SceUInt64 ullTime);
int sceRtcGetTime64_t(const SceDateTime *pTime, SceUInt64 *pullTime);
int sceRtcSetTick(SceDateTime *pTime, const SceRtcTick *pTick);
int sceRtcGetTick(const SceDateTime *pTime, SceRtcTick *pTick);
int sceRtcCompareTick(const SceRtcTick *pTick1, const SceRtcTick *pTick2);
int sceRtcTickAddTicks(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceLong64 lAdd);
int sceRtcTickAddMicroseconds(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceLong64 lAdd);
int sceRtcTickAddSeconds(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceLong64 lAdd);
int sceRtcTickAddMinutes(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceLong64 lAdd);
int sceRtcTickAddHours(SceRtcTick *pTick0, const SceRtcTick *pTick1, int lAdd);
int sceRtcTickAddDays(SceRtcTick *pTick0, const SceRtcTick *pTick1, int lAdd);
int sceRtcTickAddMonths(SceRtcTick *pTick0, const SceRtcTick *pTick1, int lAdd);
int sceRtcTickAddYears(SceRtcTick *pTick0, const SceRtcTick *pTick1, int lAdd);
int sceRtcFormatRFC2822(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
int sceRtcFormatRFC2822LocalTime(char *pszDateTime, const SceRtcTick *pUtc);
int sceRtcFormatRFC3339(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
int sceRtcFormatRFC3339LocalTime(char *pszDateTime, const SceRtcTick *pUtc);
int sceRtcParseRFC3339(SceRtcTick *pUtc, const char *pszDateTime);
int sceRtcParseDateTime(SceRtcTick *pUtc, const char *pszDateTime);

/* Set microsecond field(0-999999) */
static __inline__ int sceRtcSetMicrosecond(SceDateTime *pTime, int microsecond)
{
	if (pTime == SCE_NULL)
		return SCE_RTC_ERROR_INVALID_POINTER;
	if (microsecond < 0 || microsecond > 999999)
		return SCE_RTC_ERROR_INVALID_MICROSECOND;
	pTime->microsecond = (unsigned int)microsecond;
	return 0;
}

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
}
#endif	/* defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus) */

#endif /* !_LANGUAGE_ASSEMBLY */

#endif /* _SCE_RTC_RTC_H */
