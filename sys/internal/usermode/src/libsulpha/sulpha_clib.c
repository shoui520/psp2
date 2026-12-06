/*
 * SceSulpha wrappers around the SceLibKernel clib functions.
 */

#include "sulpha_internal.h"

extern void *sceClibMemcpy_safe(void *dst, const void *src, SceSize len);
extern void *sceClibMemset(void *dst, int ch, SceSize len);
extern char *sceClibStrncpy(char *dst, const char *src, SceSize len);
extern SceSize sceClibStrnlen(const char *s, SceSize maxLen);
extern int sceClibVsnprintf(char *dst, SceSize maxLen, const char *fmt, va_list args);

void *sulphaClibMemcpy(void *dst, const void *src, SceSize len)
{
	return sceClibMemcpy_safe(dst, src, len);
}

void *sulphaClibMemset(void *dst, int ch, SceSize len)
{
	return sceClibMemset(dst, ch, len);
}

char *sulphaClibStrncpy(char *dst, const char *src, SceSize len)
{
	return sceClibStrncpy(dst, src, len);
}

SceSize sulphaClibStrnlen(const char *s)
{
	return sceClibStrnlen(s, 0x1000U);
}

SceInt32 sulphaClibVsnprintf(char *dst, SceSize size, const char *fmt, va_list args)
{
	return sceClibVsnprintf(dst, size, fmt, args);
}
