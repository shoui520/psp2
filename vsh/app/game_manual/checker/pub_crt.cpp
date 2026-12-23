#include <stdarg.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "pub_crt.h"

extern "C" int sce_paf_vprintf_dummy(const char *format, va_list arguments);

char *PubStrncat(char *to, const char *from, uint32_t size)
{
	return sce_paf_strncat(to, from, size);
}

char *PubStrncpy(char *to, const char *from, uint32_t size)
{
	return sce_paf_strncpy(to, from, size);
}

int PubStrcmp(const char *left, const char *right)
{
	return sce_paf_strcmp(left, right);
}

int PubStrncmp(const char *left, const char *right, uint32_t size)
{
	return sce_paf_strncmp(left, right, size);
}

void *PubMemset(void *to, int value, uint32_t size)
{
	return sce_paf_memset(to, value, size);
}

void *PubMemcpy(void *to, const void *from, uint32_t size)
{
	return sce_paf_memcpy(to, from, size);
}

void *PubMemmove(void *to, const void *from, uint32_t size)
{
	return sce_paf_memmove(to, from, size);
}

int PubMemcmp(const void *left, const void *right, uint32_t size)
{
	return sce_paf_memcmp(left, right, size);
}

uint32_t PubStrlen(const char *string)
{
	return sce_paf_strlen(string);
}

char *PubStrchr(const char *string, int character)
{
	return sce_paf_strchr(string, character);
}

char *PubStrrchr(const char *string, int character)
{
	return sce_paf_strrchr(string, character);
}

uint32_t PubStrtoul(const char *string, char **end, int base)
{
	return sce_paf_strtoul(string, end, base);
}

int PubPrintf(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	int ret = sce_paf_vprintf_dummy(format, arguments);
	va_end(arguments);
	return ret;
}

int PubSnprintf(char *buffer, uint32_t size, const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	int ret = sce_paf_vsnprintf(buffer, size, format, arguments);
	va_end(arguments);
	return ret;
}

void PubGetLocalTime(PubTime *time)
{
	SceDateTime now;

	sceRtcGetCurrentClockLocalTime(&now);
	time->timezone = 0;
	time->year = now.year;
	time->month = now.month;
	time->day = now.day;
	time->hour = now.hour;
	time->minute = now.minute;
	time->second = now.second;
	time->centisecond = now.microsecond / 10000;
}
