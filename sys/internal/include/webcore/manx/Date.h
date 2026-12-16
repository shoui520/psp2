#ifndef MANX_DATE_H
#define MANX_DATE_H

namespace Manx {

struct Date {
	Date()
		: year(0), month(0), day(0), hour(0), minute(0), second(0)
	{
	}

	int year;
	int month;
	int day;
	int hour;
	int minute;
	int second;
};

double monotonicallyIncreasingTime();

} // namespace Manx

#endif /* MANX_DATE_H */
