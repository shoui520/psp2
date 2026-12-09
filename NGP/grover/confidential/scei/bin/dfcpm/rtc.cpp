/*
 * The board's clock.
 */

#include <sys/time.h>
#include <sys/types.h>

#include "rtc.h"
#include "spi0.h"

#define SPI0_STATUS		5	/* a byte: bit 7 is set while the clock has its time */
#define SPI0_CLOCK		9	/* seven bytes, see below */
#define SPI0_SET_CLOCK		25

/* the clock's bytes: two decimal digits each, the day of the week one bit of seven */
enum {
	CLOCK_SECOND,
	CLOCK_MINUTE,
	CLOCK_HOUR,
	CLOCK_WEEKDAY,
	CLOCK_DAY,
	CLOCK_MONTH,
	CLOCK_YEAR,		/* from 2000 */
	CLOCK_SIZE
};

static bool started;
static bool is_set;
static unsigned int clock_difference;	/* what the time is ahead of the clock */
static int clock_difference_negative;	/* or behind it */

static inline u_int8_t
from_bcd(u_int8_t digits)
{
	return (digits >> 4) * 10 + (digits & 15);
}

static inline u_int8_t
to_bcd(unsigned int number)
{
	number %= 100;
	return (number % 10) | ((number / 10) << 4);
}

static inline bool
status_is_set(void)
{
	u_int8_t reply[32];

	if (spi0_ask(reply, 1, SPI0_STATUS) == 1 + 4)
		return reply[SPI0_REPLY_BYTES] >> 7;
	return false;
}

void
rtc_term(void)
{
	if (started)
		started = false;
}

void
rtc_set_difference(unsigned int difference, int negative)
{
	clock_difference = difference;
	clock_difference_negative = negative;
}

void
rtc_get_difference(unsigned int *difference, int *negative)
{
	*difference = clock_difference;
	*negative = clock_difference_negative;
}

int
rtc_set_system_time(int seconds)
{
	struct timeval time;

	if (seconds < 0)
		return RTC_BAD_TIME;
	time.tv_sec = seconds & 0x7fffffff;
	time.tv_usec = 0;
	if (settimeofday(&time, NULL) != 0)
		return RTC_NO_ANSWER;
	return 0;
}

int
rtc_read(struct datetime *datetime)
{
	u_int8_t reply[32];
	u_int8_t *clock = &reply[SPI0_REPLY_BYTES];
	u_int8_t weekday;

	if (!started)
		return RTC_NOT_STARTED;
	if (!is_set)
		return RTC_NOT_SET;
	if (spi0_ask(reply, CLOCK_SIZE, SPI0_CLOCK) != CLOCK_SIZE + 4)
		return RTC_NO_ANSWER;
	datetime->second = from_bcd(clock[CLOCK_SECOND]);
	datetime->minute = from_bcd(clock[CLOCK_MINUTE]);
	datetime->hour = from_bcd(clock[CLOCK_HOUR]);
	if (clock[CLOCK_WEEKDAY] & 1)
		weekday = 0;
	else if (clock[CLOCK_WEEKDAY] & 2)
		weekday = 1;
	else if (clock[CLOCK_WEEKDAY] & 4)
		weekday = 2;
	else if (clock[CLOCK_WEEKDAY] & 8)
		weekday = 3;
	else if (clock[CLOCK_WEEKDAY] & 16)
		weekday = 4;
	else if (clock[CLOCK_WEEKDAY] & 32)
		weekday = 5;
	else if (clock[CLOCK_WEEKDAY] & 64)
		weekday = 6;
	else
		weekday = 0;
	datetime->weekday = weekday;
	datetime->day = from_bcd(clock[CLOCK_DAY]);
	datetime->month = from_bcd(clock[CLOCK_MONTH]);
	datetime->year = from_bcd(clock[CLOCK_YEAR]) + 2000;
	return 0;
}

/* the difference made what gives these seconds now */
int
rtc_set_difference_from(unsigned int seconds)
{
	struct datetime now;
	int result;

	result = rtc_read(&now);
	if (result == 0) {
		unsigned int clock_seconds = 0;

		if (datetime_to_seconds(&now, &clock_seconds) != 0)
			return RTC_BAD_TIME;
		if (clock_seconds < seconds) {
			clock_difference = seconds - clock_seconds;
			clock_difference_negative = 0;
		} else {
			clock_difference = clock_seconds - seconds;
			clock_difference_negative = 1;
		}
	}
	return result;
}

/* the clock's own seconds */
int
rtc_get_seconds(unsigned int *seconds)
{
	struct datetime now;
	int result;

	result = rtc_read(&now);
	if (result == 0) {
		if (datetime_to_seconds(&now, seconds) != 0)
			return RTC_BAD_TIME;
		return 0;
	}
	return result;
}

int
rtc_is_set(void)
{
	int8_t reply[32];

	if (spi0_ask((u_int8_t *)reply, 1, SPI0_STATUS) == 1 + 4)
		return (unsigned int)reply[SPI0_REPLY_BYTES] >> 31;
	return 0;
}

int
rtc_init(unsigned int difference, int negative)
{
	if (started)
		return -1;
	is_set = status_is_set();
	clock_difference = difference;
	clock_difference_negative = negative;
	started = true;
	return 0;
}

/* the time: the clock's seconds and the difference */
int
rtc_get_time(unsigned int *seconds)
{
	unsigned int clock_seconds = 0;
	struct datetime now;
	int result;

	result = rtc_read(&now);
	if (result == 0) {
		if (datetime_to_seconds(&now, &clock_seconds) != 0)
			return RTC_BAD_TIME;
		unsigned int time;

		if (!clock_difference_negative)
			time = clock_seconds + clock_difference;
		else
			time = clock_seconds - clock_difference;
		*seconds = time;
	}
	return result;
}

int
rtc_set_difference_from_datetime(const struct datetime *datetime)
{
	unsigned int seconds = 0;

	if (datetime_to_seconds(datetime, &seconds) == 0) {
		struct datetime now;
		unsigned int wanted = seconds;
		int result = rtc_read(&now);
		unsigned int clock_seconds;

		if (result != 0)
			return result;
		clock_seconds = 0;
		if (datetime_to_seconds(&now, &clock_seconds) == 0) {
			if (wanted > clock_seconds) {
				clock_difference = wanted - clock_seconds;
				clock_difference_negative = 0;
			} else {
				clock_difference = clock_seconds - wanted;
				clock_difference_negative = 1;
			}
			return result;
		}
	}
	return RTC_BAD_TIME;
}

/* the time as a date */
int
rtc_get_datetime(struct datetime *datetime)
{
	unsigned int clock_seconds = 0;
	struct datetime now;
	int result;

	result = rtc_read(&now);
	if (result == 0) {
		result = RTC_BAD_TIME;
		if (datetime_to_seconds(&now, &clock_seconds) == 0) {
			unsigned int seconds;

			if (!clock_difference_negative)
				seconds = clock_seconds + clock_difference;
			else
				seconds = clock_seconds - clock_difference;
			result = datetime_set(datetime, seconds);
		}
	}
	return result;
}

int
rtc_write(const struct datetime *datetime)
{
	u_int8_t clock[32];

	if (!started)
		return RTC_NOT_STARTED;
	clock[CLOCK_SECOND] = to_bcd(datetime->second);
	clock[CLOCK_MINUTE] = to_bcd(datetime->minute);
	clock[CLOCK_HOUR] = to_bcd(datetime->hour);
	clock[CLOCK_WEEKDAY] = 1 << datetime->weekday;
	clock[CLOCK_DAY] = to_bcd(datetime->day);
	clock[CLOCK_MONTH] = to_bcd(datetime->month);
	clock[CLOCK_YEAR] = to_bcd(datetime->year);
	if (spi0_tell(clock, CLOCK_SIZE, SPI0_SET_CLOCK) < 0)
		return RTC_NO_ANSWER;
	is_set = status_is_set();
	return 0;
}

int
rtc_set_seconds(unsigned int seconds)
{
	struct datetime datetime;

	datetime_set(&datetime, seconds);
	return rtc_write(&datetime);
}
