#include "wps_spi.h"

namespace WPS {

/* 0x8100f2f4 */
void Logger::error(const char *fmt, ...) const
{
	va_list args;
	va_start(args, fmt);
	if (_impl->isEnabled(_name, SPI::LOG_ERROR))
		_impl->log(_name, SPI::LOG_ERROR, fmt, args);
	va_end(args);
}

/* 0x8100f350 */
void Logger::warn(const char *fmt, ...) const
{
	va_list args;
	va_start(args, fmt);
	if (_impl->isEnabled(_name, SPI::LOG_WARN))
		_impl->log(_name, SPI::LOG_WARN, fmt, args);
	va_end(args);
}

/* 0x8100f3ac */
void Logger::info(const char *fmt, ...) const
{
	va_list args;
	va_start(args, fmt);
	if (_impl->isEnabled(_name, SPI::LOG_INFO))
		_impl->log(_name, SPI::LOG_INFO, fmt, args);
	va_end(args);
}

/* 0x8100f408 */
void Logger::debug(const char *fmt, ...) const
{
	va_list args;
	va_start(args, fmt);
	if (_impl->isEnabled(_name, SPI::LOG_DEBUG))
		_impl->log(_name, SPI::LOG_DEBUG, fmt, args);
	va_end(args);
}

/* 0x8100f464 */
const char *Logger::levelToString(SPI::LogLevel level)
{
	switch (level) {
	case SPI::LOG_OFF:
		return "OFF";
	case SPI::LOG_FATAL:
		return "FATAL";
	case SPI::LOG_ALERT:
		return "ALERT";
	case SPI::LOG_CRITICAL:
		return "CRITICAL";
	case SPI::LOG_ERROR:
		return "ERROR";
	case SPI::LOG_WARN:
		return "WARN";
	case SPI::LOG_NOTICE:
		return "NOTICE";
	case SPI::LOG_INFO:
		return "INFO";
	case SPI::LOG_DEBUG:
		return "DEBUG";
	case SPI::LOG_ON:
		return "ON";
	default:
		return "???";
	}
}

/* 0x8100f4e6 */
std::string Logger::formatMessage(const char *fmt, va_list args)
{
	char stackBuf[512];
	unsigned int len = (unsigned int)SPI::vsnprintf(stackBuf, sizeof(stackBuf), fmt, args);
	if (len >= sizeof(stackBuf)) {
		unsigned int allocSize = len + 1;
		char *heapBuf = new char[allocSize];
		int written = SPI::vsnprintf(heapBuf, allocSize, fmt, args);
		std::string result(heapBuf, written);
		delete[] heapBuf;
		return result;
	}
	return std::string(stackBuf, len);
}

} /* namespace WPS */
