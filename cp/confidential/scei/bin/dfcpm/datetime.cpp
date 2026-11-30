/*
 * Calendar dates and seconds since 1970, for the CP's clock: the years 1970 to 2100.
 */

#include <sys/time.h>
#include <string.h>

#include "datetime.h"

#define EPOCH_YEAR		1970
#define LAST_YEAR		2100
#define SECONDS_PER_DAY		86400
#define EPOCH_WEEKDAY		4		/* 1970-01-01, a Thursday */

static const int month_days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

/* the second each year starts at, worked out at the first use */
static unsigned int year_seconds[LAST_YEAR - EPOCH_YEAR + 1] = { 0xffffffff };

static inline int
days_in_year(unsigned int year)
{
	if (year % 400 == 0)
		return 366;
	if (year % 100 == 0 || year % 4 != 0)
		return 365;
	return 366;
}

static inline int
days_in_month(unsigned int year, u_int8_t month)
{
	int days = 0;

	if ((unsigned int)(month - 1) < 12) {
		days = month_days[month - 1];
		if (month == 2 && days_in_year(year) == 366)
			days++;
	}
	return days;
}

void
datetime_term(void)
{
}

/*
 * The days from 1970 to the start of `year'.
 */
int
datetime_days_before_year(unsigned int year)
{
	unsigned int y;
	int days;

	days = 0;
	for (y = EPOCH_YEAR; y < year; y++)
		days += days_in_year(y);
	return days;
}

/*
 * The days of `year' to the end of `month'.
 */
int
datetime_days_to_month(unsigned int year, unsigned int month)
{
	u_int8_t m;
	int days = 0;

	if (month - 1 < 12) {
		for (m = 1; m <= month; m++)
			days += days_in_month(year, m);
	}
	return days;
}

/*
 * The days from 1970-01-01 to a date.
 */
int
datetime_days(unsigned int year, int month, int day)
{
	return datetime_days_before_year(year) + datetime_days_to_month(year, month - 1) +
	    day - 1;
}

/*
 * The date and time of `seconds': -1 past the year 2100.
 */
int
datetime_from_seconds(struct datetime *datetime, unsigned int seconds)
{
	unsigned int yday, rest, y;
	u_int16_t year;
	int days;

	if (year_seconds[0] == 0xffffffff) {
		days = 0;
		for (y = EPOCH_YEAR; y <= LAST_YEAR; y++) {
			year_seconds[y - EPOCH_YEAR] = days * SECONDS_PER_DAY;
			days += days_in_year(y);
		}
	}
	for (year = EPOCH_YEAR; seconds >= year_seconds[year - EPOCH_YEAR]; ) {
		year++;
		if (year == LAST_YEAR + 1)
			return -1;
	}
	rest = seconds - year_seconds[year - 1 - EPOCH_YEAR];
	yday = rest / SECONDS_PER_DAY;
	rest -= yday * SECONDS_PER_DAY;
	datetime->year = year - 1;
	datetime->hour = rest / 3600;
	datetime->minute = (rest - datetime->hour * 3600) / 60;
	datetime->second = rest % 60;
	datetime_month_day(yday, datetime->year, &datetime->month, &datetime->day);
	datetime->weekday = (seconds / SECONDS_PER_DAY + EPOCH_WEEKDAY) % 7;
	return 0;
}

/*
 * The same: the offset from UTC is not applied.
 */
int
datetime_from_local_seconds(struct datetime *datetime, unsigned int seconds, int offset,
    int *negative)
{
	return datetime_from_seconds(datetime, seconds);
}

/*
 * The month and the day of the `yday'th day of `year', from 0.
 */
int
datetime_month_day(unsigned int yday, unsigned int year, u_int8_t *month, u_int8_t *day)
{
	unsigned int days = 0;
	unsigned int mday;
	u_int8_t m;

	for (m = 1; m != 13; m++) {
		mday = yday - days;
		days += days_in_month(year, m);
		if (yday < days)
			break;
	}
	*month = m;
	*day = mday + 1;
	return 0;
}

/*
 * The seconds since 1970 of a date and time; 0 for 1970-01-01 at any time.
 */
unsigned int
datetime_seconds(const struct datetime *datetime)
{
	int days;

	days = datetime_days(datetime->year, datetime->month, datetime->day);
	if (days == 0)
		return 0;
	return ((days * 24 + datetime->hour) * 60 + datetime->minute) * 60 + datetime->second;
}

/*
 * The time now, in seconds since 1970.
 */
int
datetime_now(unsigned int *seconds)
{
	struct datetime datetime;
	struct timeval now;

	gettimeofday(&now, NULL);
	if (now.tv_sec != 0) {
		*seconds = now.tv_sec;
	} else {
		datetime.day = 0;
		datetime.weekday = 0;
		datetime.year = 0;
		datetime.month = 0;
		datetime.hour = 0;
		datetime.minute = 0;
		datetime.second = 0;
		*seconds = datetime_seconds(&datetime);
	}
	return 0;
}

/*
 * The seconds since 1970 of a date and time: -1 when that is 0.
 */
int
datetime_to_seconds(const struct datetime *datetime, unsigned int *seconds)
{
	*seconds = datetime_seconds(datetime);
	return (*seconds != 0) ? 0 : -1;
}
