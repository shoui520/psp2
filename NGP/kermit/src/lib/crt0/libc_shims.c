/*
 * NGP/kermit/src/lib/crt0/libc_shims.c
 *
 * Thin standard math/string forwarding wrappers to SceLibm / SceLibKernel
 * used by libpd and factTest.
 */

#include "kermit_types.h"
#include "sce_kernel.h"

/* Dinkumware SceLibm trigonometric entry points imported via SceLibm */
float  _FSinx(float x, unsigned int quadrant, int dflag);
double _Sinx(double x, unsigned int quadrant, int dflag);

/* SceLibKernel string helper */
char *sceClibStrchr(const char *s, int c);

float sinf(float x)
{
	return _FSinx(x, 0, 0);
}

float cosf(float x)
{
	return _FSinx(x, 1, 0);
}

double sin(double x)
{
	return _Sinx(x, 0, 0);
}

double cos(double x)
{
	return _Sinx(x, 1, 0);
}

char *strchr(const char *s, int c)
{
	return sceClibStrchr(s, c);
}

char *strcpy(char *dst, const char *src)
{
	char *out = dst;
	while ((*dst++ = *src++) != '\0')
		;
	return out;
}

int abs(int x)
{
	return (x < 0) ? -x : x;
}

float fabsf(float x)
{
	return (x < 0.0f) ? -x : x;
}

unsigned long strtoul(const char *nptr, char **endptr, int base)
{
	return _Stoul(nptr, endptr, base);
}

char *strstr(const char *haystack, const char *needle)
{
	SceSize nlen;

	if (haystack == SCE_NULL || needle == SCE_NULL)
		return SCE_NULL;
	if (*needle == '\0')
		return (char *)haystack;

	nlen = strlen(needle);
	for (; *haystack != '\0'; haystack++) {
		if (*haystack == *needle && strncmp(haystack, needle, nlen) == 0)
			return (char *)haystack;
	}
	return SCE_NULL;
}
