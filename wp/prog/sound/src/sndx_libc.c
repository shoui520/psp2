#include <stddef.h>
#include <stdint.h>

void *sndxMemZero(void *dst, unsigned int size)
{
	if (((uintptr_t)dst | size) & 3u) {
		if (((uintptr_t)dst | size) & 1u) {
			uint8_t *p = (uint8_t *)dst;
			for (; size != 0; size--)
				*p++ = 0;
		} else {
			uint16_t *p = (uint16_t *)dst;
			unsigned int count = size >> 1;
			for (; count != 0; count--)
				*p++ = 0;
		}
	} else {
		uint32_t *p = (uint32_t *)dst;
		unsigned int count = size >> 2;
		for (; count != 0; count--)
			*p++ = 0;
	}
	return dst;
}

int sndxMemCmp(const void *a, const void *b, unsigned int size)
{
	unsigned int mask = (uintptr_t)a | (uintptr_t)b | size;
	const uint8_t *pa;
	const uint8_t *pb;

	if ((mask & 7u) == 0) {
		const uint32_t *wa = (const uint32_t *)a;
		const uint32_t *wb = (const uint32_t *)b;
		unsigned int count = size >> 2;
		for (; count != 0; count--, wa++, wb++) {
			if (*wa != *wb)
				break;
		}
		if (count == 0)
			return 0;
		pa = (const uint8_t *)wa;
		pb = (const uint8_t *)wb;
		size = count;
	} else if ((mask & 3u) == 0) {
		const uint16_t *ha = (const uint16_t *)a;
		const uint16_t *hb = (const uint16_t *)b;
		unsigned int count = size >> 1;
		for (; count != 0; count--, ha++, hb++) {
			if (*ha != *hb)
				break;
		}
		if (count == 0)
			return 0;
		pa = (const uint8_t *)ha;
		pb = (const uint8_t *)hb;
		size = count;
	} else {
		pa = (const uint8_t *)a;
		pb = (const uint8_t *)b;
	}

	for (; size != 0; size--) {
		if (*pa != *pb)
			return (int)*pa - (int)*pb;
	}
	return 0;
}

char *sndxStrCopyN(char *dst, int dstSize, const char *src)
{
	char *p = dst;
	int remain;

	if (dst != NULL && dstSize != 0)
		dst[dstSize - 1] = '\0';
	remain = dstSize - 1;
	while (*src != '\0') {
		if (remain == 0)
			return dst;
		*p++ = *src++;
		remain--;
	}
	if (remain != 0)
		*p = '\0';
	return dst;
}

int sndxStrLen(const char *str)
{
	int len = 0;

	if (str == NULL)
		return 0;
	while (*str != '\0') {
		len++;
		str++;
	}
	return len;
}

char *sndxStrCatN(char *dst, unsigned int dstSize, const char *src)
{
	unsigned int curLen = (unsigned int)sndxStrLen(dst);

	if (curLen < dstSize)
		sndxStrCopyN(dst + curLen, (int)(dstSize - curLen), src);
	return dst;
}

int sndxStrCmp(const char *a, const char *b)
{
	while (*a != '\0' && *b != '\0' && *a == *b) {
		a++;
		b++;
	}
	return (int)*a - (int)*b;
}

int sndxWildcardMatch(const char *text, const char *pattern)
{
	char p = *pattern;

	if (p == '?') {
		if (*text != '\0')
			return sndxWildcardMatch(text + 1, pattern + 1) != 0;
		return 0;
	}
	if (p == '*') {
		if (sndxWildcardMatch(text, pattern + 1) != 0)
			return 1;
		if (*text != '\0' && sndxWildcardMatch(text + 1, pattern) != 0)
			return 1;
		return 0;
	}
	if (*pattern != '\0') {
		if (p == *text)
			return sndxWildcardMatch(text + 1, pattern + 1) != 0;
		return 0;
	}
	return *text == '\0';
}

int sndxAtoi(const char *str)
{
	int sign = 1;
	int val = 0;

	while (*str == ' ' || *str == '\t')
		str++;

	if (*str == '-') {
		sign = -1;
		str++;
	} else if (*str == '+') {
		str++;
	}

	if (*str == '$') {
		str++;
		while (*str != '\0') {
			char ch = *str;
			val <<= 4;
			if (ch >= '0' && ch <= '9')
				val += ch - '0';
			else if (ch >= 'a' && ch <= 'f')
				val += ch - 'a' + 10;
			else if (ch >= 'A' && ch <= 'F')
				val += ch - 'A' + 10;
			else
				return val * sign;
			str++;
		}
	} else {
		while (*str >= '0' && *str <= '9') {
			val = val * 10 + (*str - '0');
			str++;
		}
	}
	return val * sign;
}

int sndxFormatInt64(char *out, int base, unsigned char flags, int unused, long long value)
{
	char *p = out;
	unsigned long long uval;
	int i;

	(void)unused;
	if ((flags & 8u) != 0) {
		if (value < 0) {
			*p++ = '-';
			uval = (unsigned long long)(-value);
		} else {
			if ((flags & 4u) != 0)
				*p++ = '+';
			uval = (unsigned long long)value;
		}
	} else {
		uval = (unsigned long long)value;
	}

	if (base >= 2 && base <= 16) {
		switch (base) {
		case 2:
			for (i = 63; i >= 0; i--) {
				if (((uval >> i) & 1ULL) != 0)
					break;
			}
			for (; i >= 0; i--)
				*p++ = (char)(((uval >> i) & 1ULL) + '0');
			break;
		case 8: {
			int shift = 63;
			for (i = 21; i >= 0; i--, shift -= 3) {
				if (((uval >> shift) & 7ULL) != 0)
					break;
			}
			for (; i >= 0; i--, shift -= 3)
				*p++ = (char)(((uval >> shift) & 7ULL) + '0');
			break;
		}
		case 10: {
			char tmp[32];
			int count = 0;
			while (uval != 0) {
				tmp[count++] = (char)((uval % 10ULL) + '0');
				uval /= 10ULL;
			}
			for (i = count - 1; i >= 0; i--)
				*p++ = tmp[i];
			break;
		}
		case 16: {
			char alpha = (flags & 0x10u) != 0 ? 'A' : 'a';
			int shift = 60;
			for (i = 15; i >= 0; i--, shift -= 4) {
				if (((uval >> shift) & 0xFULL) != 0)
					break;
			}
			for (; i >= 0; i--, shift -= 4) {
				unsigned int d = (unsigned int)((uval >> shift) & 0xFULL);
				if (d < 10u)
					*p++ = (char)(d + '0');
				else
					*p++ = (char)(d + alpha - 10);
			}
			break;
		}
		default:
			break;
		}
	}

	if (p == out)
		*p++ = '0';
	*p = '\0';
	return (int)(p - out);
}
