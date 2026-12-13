#include "iwnn_internal.h"

uint16_t *IwnnStrCpy(uint16_t *dst, const uint16_t *src)
{
	uint16_t *ret = dst;

	while (*src != 0)
		*dst++ = *src++;
	*dst = 0;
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

int IwnnStrNCmp(const uint16_t *a, const uint16_t *b, uint16_t maxLen)
{
	uint16_t rem = (uint16_t)maxLen;

	while (rem != 0) {
		const uint16_t *curB = b++;
		if (*a != *curB) {
			const uint8_t *pa = (const uint8_t *)a;
			const uint8_t *pb = (const uint8_t *)curB;
			if (pa[0] == pb[0])
				return (int16_t)(pa[1] - pb[1]);
			return (int16_t)(pa[0] - pb[0]);
		}
		if (*a++ == 0)
			break;
		--rem;
	}
	return 0;
}

static const uint8_t s_highSurrogateFirst[2] = { 0xD8, 0x00 };
static const uint8_t s_highSurrogateLast[2] = { 0xDB, 0xFF };

static inline int IwnnCharUnits(const uint16_t *s)
{
	const uint8_t *c = (const uint8_t *)s;
	int units = 1;

	if ((c[0] > 0xD8 || (c[0] == 0xD8 && c[1] >= s_highSurrogateFirst[1])) &&
	    (c[0] < 0xDB || (c[0] == 0xDB && c[1] <= s_highSurrogateLast[1]))) {
		units = (s[1] != 0) ? 2 : 1;
	}
	return units;
}

int IwnnCharStrLen(const uint16_t *s)
{
	uint16_t count = 0;

	if (*s != 0) {
		do {
			int units;
			++count;
			units = IwnnCharUnits(s);
			s += units;
		} while (*s != 0);
	}
	return (int)count;
}

int IwnnCharStrNCmp(const uint16_t *a, const uint16_t *b, int16_t charCount)
{
	uint16_t rem = (uint16_t)charCount;

	while (rem != 0) {
		uint16_t units = (uint16_t)IwnnCharUnits(a);

		while (units != 0) {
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
		}
		--rem;
	}
	return 0;
}

uint16_t *IwnnCharStrNCpy(uint16_t *dst, const uint16_t *src, int16_t charCount)
{
	uint16_t *out = dst;
	uint16_t rem = (uint16_t)charCount;

	while (rem != 0) {
		uint16_t units = (uint16_t)IwnnCharUnits(src);

		while (units != 0) {
			*out = *src;
			if (*src == 0)
				return dst;
			++out;
			++src;
			--units;
		}
		--rem;
	}
	*out = 0;
	return dst;
}

int IwnnStrNLen(const uint16_t *s, uint16_t maxLen)
{
	uint16_t count = 0;

	while (*s++ != 0 && maxLen-- != 0)
		++count;
	return (int)count;
}
