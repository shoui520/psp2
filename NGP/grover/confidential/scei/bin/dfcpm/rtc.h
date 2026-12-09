/*
 * The board's clock, kept by its controller, and the difference between it and the time
 * the target counts by.
 */

#ifndef RTC_H
#define RTC_H

#include "datetime.h"

#define RTC_NOT_STARTED		(-2)
#define RTC_NOT_SET		(-3)	/* the clock has lost its time */
#define RTC_NO_ANSWER		(-4)
#define RTC_BAD_TIME		(-5)

void rtc_term(void);
void rtc_set_difference(unsigned int difference, int negative);
void rtc_get_difference(unsigned int *difference, int *negative);
int rtc_set_system_time(int seconds);
int rtc_read(struct datetime *datetime);
int rtc_set_difference_from(unsigned int seconds);
int rtc_get_seconds(unsigned int *seconds);
int rtc_is_set(void);
int rtc_init(unsigned int difference, int negative);
int rtc_get_time(unsigned int *seconds);
int rtc_set_difference_from_datetime(const struct datetime *datetime);
int rtc_get_datetime(struct datetime *datetime);
int rtc_write(const struct datetime *datetime);
int rtc_set_seconds(unsigned int seconds);

#endif /* RTC_H */
