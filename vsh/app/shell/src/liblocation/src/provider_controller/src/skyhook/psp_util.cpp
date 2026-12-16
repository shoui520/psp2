#include "wps_spi.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace WPS {
namespace SPI {

static unsigned long g_startTimeMs = getTickCountMs();

/* vtable 0x81081a54 */
class PspLogger : public LoggerImpl {
public:
	/* 0x8103e440 / 0x8103e524 */
	virtual ~PspLogger() {}

	/* 0x8103e478 */
	virtual bool isEnabled(const char *tag, LogLevel level)
	{
		(void)tag;
		return level <= LOG_ERROR;
	}

	/* 0x8103e484 */
	virtual void log(const char *tag, LogLevel level, const char *fmt, va_list args)
	{
		long elapsed = (long)(getTickCountMs() - g_startTimeMs);
		unsigned long tid = currentThreadId();
		const char *levelStr = Logger::levelToString(level);
		{
			std::string msg = Logger::formatMessage(fmt, args);
			std::printf("%ld %lu %s [%s] %s\n", elapsed, tid, tag, levelStr, msg.c_str());
		}
		std::fflush(stdout);
	}
};

/* 0x8100fa30 */
int abs(int value)
{
	return std::abs(value);
}

/* 0x8100fa38 */
double fabs(double value)
{
	return std::fabs(value);
}

/* 0x8100fa3e */
double pow(double base, double exp)
{
	return std::pow(base, exp);
}

/* 0x8100fa46 */
double sqrt(double value)
{
	return std::sqrt(value);
}

/* 0x8100fa4e */
double sin(double value)
{
	return std::sin(value);
}

/* 0x8100fa5a */
double cos(double value)
{
	return std::cos(value);
}

/* 0x8100fa66 */
double atan2(double y, double x)
{
	return std::atan2(y, x);
}

/* 0x8100fa6e */
double atan(double value)
{
	return std::atan(value);
}

/* 0x8100fa76 */
bool isnan(double value)
{
	return std::isnan(value);
}

/* 0x8100faac */
bool isinf(double value)
{
	return std::isinf(value);
}

/* 0x8100fae4 */
LoggerImpl &getLogger()
{
	static PspLogger instance;
	return instance;
}

/* 0x8100fb58 */
int vsnprintf(char *buf, size_t size, const char *fmt, va_list args)
{
	std::string fixedFmt(fmt);
	const char *needle = "%z";
	for (size_t pos = fixedFmt.find(needle, 0, std::char_traits<char>::length(needle));
	     pos != std::string::npos;
	     pos = fixedFmt.find(needle, pos, std::char_traits<char>::length(needle)))
		fixedFmt[pos + 1] = 'l';
	return std::vsnprintf(buf, size, fixedFmt.c_str(), args);
}

/* 0x8100fc12 */
unsigned long strtoul(const std::string &str)
{
	return std::strtoul(str.c_str(), NULL, 10);
}

/* 0x8100fc2a */
double strtod(const std::string &str)
{
	return std::strtod(str.c_str(), NULL);
}

/* 0x8100fc42 */
std::string ltoa(long value, int base)
{
	char buf[33];
	const char *fmt;
	if (base == 8)
		fmt = "%lo";
	else if (base == 10)
		fmt = "%ld";
	else
		fmt = "%lx";
	int len = std::snprintf(buf, sizeof(buf), fmt, value);
	return std::string(buf, len);
}

} /* namespace SPI */
} /* namespace WPS */
