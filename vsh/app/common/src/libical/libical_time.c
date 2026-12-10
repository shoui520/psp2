/*
 * Sony Vita date/time conversion helpers called by contrib/sce-libical-0.48's
 * icaltime.c (and exported by SceLibical).
 */
#include "config.h"
#include <libical/ical.h>

void convert_time_to_date(const uint64_t in_time, struct tm *out_date)
{
	unsigned char days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	uint64_t sec = in_time;
	unsigned short tm_sec = (unsigned short)(sec % 60ULL);
	unsigned short tm_min;
	unsigned short tm_hour;
	uint64_t quad_centuries, rem, year;
	unsigned int y = 0, mo = 0;
	int leap = 0;
	unsigned short mday;
	struct tm tmp;

	sec /= 60ULL;
	tm_min = (unsigned short)(sec % 60ULL);
	sec /= 60ULL;
	tm_hour = (unsigned short)(sec % 24ULL);
	sec /= 24ULL;
	quad_centuries = sec / 146097ULL;
	rem = sec % 146097ULL;

	for (; y < 400; ++y) {
		unsigned int yr = y + 1904;
		unsigned int yd;
		if (yr % 400 == 0)
			leap = 1;
		else if (yr % 100 != 0 && (yr & 3) == 0)
			leap = 1;
		else
			leap = 0;
		yd = leap ? 366 : 365;
		if (rem < yd)
			break;
		rem -= yd;
	}

	year = 400ULL * quad_centuries + y + 1ULL;
	for (; mo < 12; ++mo) {
		uint64_t md = days[mo];
		if (mo == 1 && leap != 0)
			md += 1ULL;
		if (rem < md)
			break;
		rem -= md;
	}

	mday = (unsigned short)(rem + 2);
	sce_paf_memset(&tmp, 0, sizeof(tmp));
	tmp.tm_sec = tm_sec;
	tmp.tm_min = tm_min;
	tmp.tm_hour = tm_hour;
	tmp.tm_mday = mday;
	tmp.tm_mon = (unsigned short)(mo + 1);
	tmp.tm_year = (int)year;
	sce_paf_memcpy(out_date, &tmp, sizeof(tmp));
}

uint64_t convert_date_to_time(struct tm *in_date)
{
	unsigned char days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	struct tm tmp;
	int64_t total;
	uint64_t target, y, mo;
	int leap = 0;

	if (in_date->tm_year - 1904 < 0)
		return (uint64_t)(unsigned int)sce_paf_printf_dummy();

	sce_paf_memset(&tmp, 0, sizeof(tmp));
	sce_paf_memcpy(&tmp, in_date, sizeof(tmp));

	total = 146097LL * ((tmp.tm_year - 1904) / 400);
	target = (uint64_t)(int64_t)tmp.tm_year;
	for (y = 1; y < target; ++y) {
		int yleap;
		if (y % 400ULL == 0)
			yleap = 1;
		else if (y % 100ULL != 0 && (y & 3ULL) == 0)
			yleap = 1;
		else
			yleap = 0;
		total += yleap ? 366 : 365;
	}

	if (tmp.tm_year % 400 == 0)
		leap = 1;
	else if (tmp.tm_year % 100 != 0 && tmp.tm_year % 4 == 0)
		leap = 1;

	for (mo = 0; mo < 12; ++mo) {
		int64_t md;
		if ((int64_t)tmp.tm_mon - (int64_t)mo < 2)
			break;
		md = days[mo];
		if ((unsigned int)mo == 1 && leap != 0)
			md += 1;
		total += md;
	}

	return (uint64_t)(86400LL * (total + tmp.tm_mday - 1) +
			  3600LL * tmp.tm_hour + 60LL * tmp.tm_min + tmp.tm_sec);
}

__attribute__((noinline))
struct icaltimetype add_date_to_icaltimetype(const char *str, struct icaltimetype tt)
{
	char *buf;
	int year, month, day;

	buf = (char *)sce_paf_malloc(5);
	sce_paf_memset(buf, 0, 5);
	sce_paf_strncpy(buf, str, 4);
	year = sce_paf_atoi(buf);
	sce_paf_free(buf);

	buf = (char *)sce_paf_malloc(3);
	sce_paf_memset(buf, 0, 3);
	sce_paf_strncpy(buf, str + 4, 2);
	month = sce_paf_atoi(buf);
	sce_paf_free(buf);

	buf = (char *)sce_paf_malloc(3);
	sce_paf_memset(buf, 0, 3);
	sce_paf_strncpy(buf, str + 6, 2);
	day = sce_paf_atoi(buf);
	sce_paf_free(buf);

	tt.year = year;
	tt.month = month;
	tt.day = day;
	return tt;
}

struct icaltimetype add_date_time_to_icaltimetype(const char *str, struct icaltimetype tt)
{
	char *buf;
	struct icaltimetype res = add_date_to_icaltimetype(str, tt);

	buf = (char *)sce_paf_malloc(3);
	sce_paf_memset(buf, 0, 3);
	sce_paf_strncpy(buf, str + 9, 2);
	res.hour = sce_paf_atoi(buf);
	sce_paf_free(buf);

	buf = (char *)sce_paf_malloc(3);
	sce_paf_memset(buf, 0, 3);
	sce_paf_strncpy(buf, str + 11, 2);
	res.minute = sce_paf_atoi(buf);
	sce_paf_free(buf);

	buf = (char *)sce_paf_malloc(3);
	sce_paf_memset(buf, 0, 3);
	sce_paf_strncpy(buf, str + 13, 2);
	res.second = sce_paf_atoi(buf);
	sce_paf_free(buf);

	return res;
}
