/*
 * NGP/kermit/src/lib/crt0/libc_shims.c
 *
 * Thin standard math/string forwarding wrappers to SceLibm / SceLibKernel
 * used by libpd and factTest.
 */

#include "kermit_types.h"
#include "sce_kernel.h"

#ifdef KERMIT_APP_COMMITMENT_REPORT
/* SDK 3.30 commitmentReport links static libm instead of importing _FSinx/_Sinx */
static double kermit_sin_poly(double x)
{
	const double two_pi = 6.28318530717958647692;
	const double pi     = 3.14159265358979323846;
	const double half_p = 1.57079632679489661923;
	double x2, term, sum;
	int k;

	while (x > pi)
		x -= two_pi;
	while (x < -pi)
		x += two_pi;
	if (x > half_p)
		x = pi - x;
	else if (x < -half_p)
		x = -pi - x;

	x2 = x * x;
	term = x;
	sum = x;
	for (k = 1; k <= 7; ++k) {
		term = -term * x2 / (double)((2 * k) * (2 * k + 1));
		sum += term;
	}
	return sum;
}

float sinf(float x)
{
	return (float)kermit_sin_poly((double)x);
}

float cosf(float x)
{
	return (float)kermit_sin_poly((double)x + 1.57079632679489661923);
}

double sin(double x)
{
	return kermit_sin_poly(x);
}

double cos(double x)
{
	return kermit_sin_poly(x + 1.57079632679489661923);
}

void *memmove(void *dst, const void *src, size_t n)
{
	SceUInt8 *d = (SceUInt8 *)dst;
	const SceUInt8 *s = (const SceUInt8 *)src;
	if (d < s) {
		while (n-- > 0u)
			*d++ = *s++;
	} else if (d > s) {
		d += n;
		s += n;
		while (n-- > 0u)
			*--d = *--s;
	}
	return dst;
}
#else
/* Dinkumware SceLibm trigonometric entry points imported via SceLibm */
float  _FSinx(float x, unsigned int quadrant, int dflag);
double _Sinx(double x, unsigned int quadrant, int dflag);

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
#endif

/* SceLibKernel string helper */
char *sceClibStrchr(const char *s, int c);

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
