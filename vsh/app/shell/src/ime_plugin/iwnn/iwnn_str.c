#include "iwnn_internal.h"

uint16_t *IwnnStrCpy(uint16_t *dst, const uint16_t *src)
{
	uint16_t *ret = dst;
	uint16_t ch = *src;

	if (ch != 0) {
		do {
			*dst++ = ch;
			ch = *++src;
		} while (ch != 0);
	}
	*dst = ch;
	return ret;
}

int IwnnStrCmp(const uint16_t *a, const uint16_t *b)
{
	const uint8_t *pa = (const uint8_t *)a;
	const uint8_t *pb = (const uint8_t *)b;
	uint16_t ca = *a;
	uint16_t cb = *b;

	while (ca == cb) {
		if (ca == 0)
			return 0;
		++a;
		++b;
		pa = (const uint8_t *)a;
		pb = (const uint8_t *)b;
		ca = *a;
		cb = *b;
	}
	if (pa[0] == pb[0])
		return (int16_t)(pa[1] - pb[1]);
	return (int16_t)(pa[0] - pb[0]);
}

int IwnnStrNCmp(const uint16_t *a, const uint16_t *b, int16_t maxLen)
{
	const uint8_t *pa;
	const uint8_t *pb;

	if (maxLen == 0)
		return 0;

	while (*a == *b) {
		if (*a == 0 || --maxLen == 0)
			return 0;
		++a;
		++b;
	}
	pa = (const uint8_t *)a;
	pb = (const uint8_t *)b;
	if (pa[0] == pb[0])
		return (int16_t)(pa[1] - pb[1]);
	return (int16_t)(pa[0] - pb[0]);
}

/* first and last high surrogate, in the dictionaries' big-endian byte order */
static const uint8_t g_iwnnHighSurrogateFirst[2] = { 0xD8, 0x00 };
static const uint8_t g_iwnnHighSurrogateLast[2] = { 0xDB, 0xFF };

/* the big-endian order of two characters: below 0 when a sorts first */
static inline int IwnnCharDiff(const uint8_t *a, const uint8_t *b)
{
	if (a[0] != b[0])
		return (int)a[0] - (int)b[0];
	return (int)a[1] - (int)b[1];
}

/* the units of the character at s: 2 for a high surrogate with a unit after it */
static inline int IwnnCharUnits(const uint16_t *s)
{
	const uint8_t *c = (const uint8_t *)s;

	if (IwnnCharDiff(c, g_iwnnHighSurrogateFirst) >= 0 &&
	    IwnnCharDiff(g_iwnnHighSurrogateLast, c) >= 0)
		return s[1] != 0 ? 2 : 1;
	return 1;
}

int IwnnCharStrLen(const uint16_t *s)
{
	int count = 0;

	while (*s != 0) {
		++count;
		s += IwnnCharUnits(s);
	}
	return (uint16_t)count;
}

int IwnnCharStrNCmp(const uint16_t *a, const uint16_t *b, int16_t charCount)
{
	uint16_t rem = (uint16_t)charCount;

	while (rem != 0) {
		int16_t units = IwnnCharUnits(a);

		do {
			if (*a != *b) {
				const uint8_t *ba = (const uint8_t *)a;
				const uint8_t *bb = (const uint8_t *)b;
				if (ba[0] == bb[0])
					return (int16_t)(ba[1] - bb[1]);
				return (int16_t)(ba[0] - bb[0]);
			}
			if (*a == 0)
				break;
			++a;
			++b;
			--units;
		} while (units != 0);
		--rem;
	}
	return 0;
}

uint16_t *IwnnCharStrNCpy(uint16_t *dst, const uint16_t *src, int16_t charCount)
{
	uint16_t *out = dst;
	uint16_t rem = (uint16_t)charCount;

	while (rem != 0) {
		int16_t units = IwnnCharUnits(src);

		do {
			*out = *src;
			if (*src == 0)
				return dst;
			++out;
			++src;
			--units;
		} while (units != 0);
		--rem;
	}
	*out = 0;
	return dst;
}

int IwnnStrNLen(const uint16_t *s, uint16_t maxLen)
{
	uint16_t count = 0;
	uint16_t rem = maxLen;

	while (*s != 0 && rem != 0) {
		--rem;
		++count;
		++s;
	}
	return (int)count;
}
