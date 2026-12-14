/*
 * Calendar dates and seconds since 1970, for the CP's clock.
 */

#ifndef DATETIME_H
#define DATETIME_H

#include <sys/types.h>

struct datetime {
	u_int16_t year;
	u_int8_t month;			/* 1 to 12 */
	u_int8_t day;			/* 1 to 31 */
	u_int8_t hour;
	u_int8_t minute;
	u_int8_t second;
	u_int8_t weekday;		/* 0: Sunday */

	datetime()
	{
		year = 0;
		month = 0;
		day = 0;
		hour = 0;
		minute = 0;
		second = 0;
		weekday = 0;
	}
};

void datetime_term(void);
int datetime_days_before_year(unsigned int year);
int datetime_days_to_month(unsigned int year, unsigned int month);
int datetime_days(unsigned int year, int month, int day);
int datetime_from_seconds(struct datetime *datetime, unsigned int seconds);
int datetime_set(struct datetime *datetime, unsigned int seconds);
int datetime_month_day(unsigned int yday, unsigned int year, u_int8_t *month, u_int8_t *day);
unsigned int datetime_seconds(const struct datetime *datetime)
    __attribute__((noinline));
int datetime_now(unsigned int *seconds);
int datetime_to_seconds(const struct datetime *datetime, unsigned int *seconds);

#endif /* DATETIME_H */
