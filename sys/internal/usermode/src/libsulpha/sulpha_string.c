/*
 * SceSulpha string and memory helpers.
 */

#include "sulpha_internal.h"

SceSize sulphaStrlen(const char *s)
{
	if (s == NULL)
		return 0;
	return sulphaClibStrnlen(s);
}

char *sulphaStrncpy(char *dst, const char *src, SceSize len)
{
	return sulphaClibStrncpy(dst, src, len);
}

void *sulphaMemset(void *dst, int ch, SceSize len)
{
	return sulphaClibMemset(dst, ch, len);
}

void *sulphaMemcpy(void *dst, const void *src, SceSize len)
{
	return sulphaClibMemcpy(dst, src, len);
}
