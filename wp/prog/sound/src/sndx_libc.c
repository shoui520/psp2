#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

void *sndxMemMove(void *dst, const void *src, unsigned int size)
{
	if (dst != src) {
		uintptr_t d = (uintptr_t)dst;
		uintptr_t s = (uintptr_t)src;
		unsigned int mask = d | s | size;

		if (s < d && d < s + size) {
			if ((mask & 3u) == 0) {
				uint32_t *dp = (uint32_t *)(d + size - 4);
				const uint32_t *sp = (const uint32_t *)(s + size - 4);
				unsigned int count = size >> 2;
				for (; count != 0; count--)
					*dp-- = *sp--;
			} else if ((mask & 1u) == 0) {
				uint16_t *dp = (uint16_t *)(d + size - 2);
				const uint16_t *sp = (const uint16_t *)(s + size - 2);
				unsigned int count = size >> 1;
				for (; count != 0; count--)
					*dp-- = *sp--;
			} else {
				uint8_t *dp = (uint8_t *)(d + size - 1);
				const uint8_t *sp = (const uint8_t *)(s + size - 1);
				for (; size != 0; size--)
					*dp-- = *sp--;
			}
		} else {
			if ((mask & 3u) == 0) {
				uint32_t *dp = (uint32_t *)dst;
				const uint32_t *sp = (const uint32_t *)src;
				unsigned int count = size >> 2;
				for (; count != 0; count--)
					*dp++ = *sp++;
			} else if ((mask & 1u) == 0) {
				uint16_t *dp = (uint16_t *)dst;
				const uint16_t *sp = (const uint16_t *)src;
				unsigned int count = size >> 1;
				for (; count != 0; count--)
					*dp++ = *sp++;
			} else {
				uint8_t *dp = (uint8_t *)dst;
				const uint8_t *sp = (const uint8_t *)src;
				for (; size != 0; size--)
					*dp++ = *sp++;
			}
		}
	}
	return dst;
}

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
	for (;;) {
		if (*src == '\0')
			break;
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

static unsigned int sndxAppendStr(char *dst, unsigned int pos, unsigned int maxSize,
				  const char *src)
{
	if (src == NULL)
		return sndxAppendStr(dst, pos, maxSize, "(null)");
	while (*src != '\0') {
		if (pos < maxSize)
			dst[pos] = *src;
		pos++;
		src++;
	}
	return pos;
}

static unsigned int sndxAppendPadded(char *dst, unsigned int pos, unsigned int maxSize,
				     unsigned char flags, unsigned int width, const char *str)
{
	unsigned int len;
	unsigned int padCount;
	char padChar;

	if (str == NULL)
		return sndxAppendStr(dst, pos, maxSize, "(null)");
	len = (unsigned int)sndxStrLen(str);
	if (len >= width)
		return sndxAppendStr(dst, pos, maxSize, str);

	padCount = width - len;
	if ((flags & 1u) != 0) {
		pos = sndxAppendStr(dst, pos, maxSize, str);
		while (padCount-- > 0) {
			if (pos < maxSize)
				dst[pos] = ' ';
			pos++;
		}
		return pos;
	}

	padChar = (flags & 2u) != 0 ? '0' : ' ';
	while (padCount-- > 0) {
		if (pos < maxSize)
			dst[pos] = padChar;
		pos++;
	}
	return sndxAppendStr(dst, pos, maxSize, str);
}

unsigned int sndxVsnprintf(char *dst, unsigned int dstSize, const char *fmt, va_list args)
{
	const uint8_t *argPtr = (const uint8_t *)args;
	unsigned int pos = 0;
	const char *p = fmt;
	char numBuf[64];

	if (dst != NULL && dstSize != 0)
		dst[dstSize - 1] = '\0';

	while (*p != '\0') {
		unsigned char flags = 0;
		unsigned int width = 0;
		unsigned int precision = 6;
		int bitWidth = 32;
		long long intArg = 0;
		double dblArg = 0.0;
		const char *strArg = NULL;
		char spec;

		if (*p != '%') {
			if (pos < dstSize)
				dst[pos] = *p;
			pos++;
			p++;
			continue;
		}
		p++;
		if (*p == '-') {
			flags |= 1u;
			p++;
		}
		if (*p == '+') {
			flags |= 4u;
			p++;
		}
		if (*p == '0') {
			flags |= 2u;
			p++;
		}
		while (*p >= '0' && *p <= '9') {
			width = width * 10u + (unsigned int)(*p - '0');
			p++;
		}
		if (*p == '.') {
			precision = 0;
			p++;
			while (*p >= '0' && *p <= '9') {
				precision = precision * 10u + (unsigned int)(*p - '0');
				p++;
			}
		}
		if (*p == 'l') {
			p++;
			if (*p == 'l') {
				bitWidth = 64;
				p++;
			}
		}

		spec = *p++;
		switch (spec) {
		case 'X':
		case 'b':
		case 'c':
		case 'o':
		case 'u':
		case 'x':
			if (bitWidth == 32) {
				intArg = (long long)*(const unsigned int *)argPtr;
				argPtr += 4;
			} else {
				argPtr += ((uintptr_t)argPtr & 7u);
				intArg = *(const long long *)argPtr;
				argPtr += 8;
			}
			break;
		case 'd':
		case 'i':
			if (bitWidth == 32) {
				intArg = (long long)*(const int *)argPtr;
				argPtr += 4;
			} else {
				argPtr += ((uintptr_t)argPtr & 7u);
				intArg = *(const long long *)argPtr;
				argPtr += 8;
			}
			break;
		case 'f':
			argPtr += ((uintptr_t)argPtr & 7u);
			dblArg = *(const double *)argPtr;
			argPtr += 8;
			break;
		case 'p':
		case 's':
			strArg = *(const char *const *)argPtr;
			argPtr += 4;
			break;
		default:
			break;
		}

		switch (spec) {
		case 'b':
			sndxFormatInt64(numBuf, 2, flags, 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'c':
			if (pos < dstSize)
				dst[pos] = (char)intArg;
			pos++;
			break;
		case 'd':
			sndxFormatInt64(numBuf, 10, (unsigned char)(flags | 8u), 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'i':
			sndxFormatInt64(numBuf, 8, (unsigned char)(flags | 8u), 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'o':
			sndxFormatInt64(numBuf, 8, flags, 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'u':
			sndxFormatInt64(numBuf, 10, flags, 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'x':
			sndxFormatInt64(numBuf, 16, flags, 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'X':
			sndxFormatInt64(numBuf, 16, (unsigned char)(flags | 0x10u), 0, intArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 'p':
		case 'P':
			sndxFormatInt64(numBuf, 16, flags, 0,
					(long long)(unsigned long long)(uintptr_t)strArg);
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		case 's':
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, strArg);
			break;
		case 'f': {
			char *out = numBuf;
			double absVal = dblArg;
			long long whole;
			double frac;
			unsigned int idx;

			if (dblArg < 0.0) {
				*out++ = '-';
				absVal = -dblArg;
			}
			whole = (long long)absVal;
			out += sndxFormatInt64(out, 10, (unsigned char)(flags | 8u), 0, whole);
			*out++ = '.';
			frac = absVal - (double)whole;
			for (idx = 0; idx < precision; idx++) {
				long long digit;
				frac *= 10.0;
				digit = (long long)frac;
				*out++ = (char)(digit + '0');
				frac -= (double)digit;
			}
			*out = '\0';
			pos = sndxAppendPadded(dst, pos, dstSize, flags, width, numBuf);
			break;
		}
		case '%':
			if (pos < dstSize)
				dst[pos] = '%';
			pos++;
			break;
		default:
			break;
		}
	}

	if (pos < dstSize)
		dst[pos] = '\0';
	return pos;
}

unsigned int sndxSnprintf(char *dst, unsigned int dstSize, const char *fmt, ...)
{
	va_list args;
	unsigned int ret;

	va_start(args, fmt);
	ret = sndxVsnprintf(dst, dstSize, fmt, args);
	va_end(args);
	return ret;
}

unsigned int sndxVsnprintfCat(char *dst, unsigned int dstSize, const char *fmt, va_list args)
{
	unsigned int curLen = (unsigned int)sndxStrLen(dst);
	unsigned int written;

	if (dstSize <= curLen)
		written = sndxVsnprintf(NULL, 0, fmt, args);
	else
		written = sndxVsnprintf(dst + curLen, dstSize - curLen, fmt, args);
	return curLen + written;
}

unsigned int sndxSnprintfCat(char *dst, unsigned int dstSize, const char *fmt, ...)
{
	va_list args;
	unsigned int curLen = (unsigned int)sndxStrLen(dst);
	unsigned int written;

	va_start(args, fmt);
	if (dstSize <= curLen)
		written = sndxVsnprintf(NULL, 0, fmt, args);
	else
		written = sndxVsnprintf(dst + curLen, dstSize - curLen, fmt, args);
	va_end(args);
	return curLen + written;
}

static int sndxContainsChar(const char *set, char ch)
{
	while (*set != '\0') {
		if (*set == ch)
			return 1;
		set++;
	}
	return 0;
}

void sndxQuickSort(void *base, unsigned int elemSize,
		   int (*cmp)(const void *, const void *), int left, int right)
{
	uint8_t *bytes = (uint8_t *)base;

	while (1) {
		uint8_t pivot[elemSize];
		uint8_t temp[elemSize];
		int i = left;
		int j = right;
		int mid = (left + right) / 2;
		uint8_t *pi;
		uint8_t *pj;

		sndxMemMove(pivot, bytes + (unsigned int)mid * elemSize, elemSize);
		pi = bytes + (unsigned int)i * elemSize;
		pj = bytes + (unsigned int)j * elemSize;
		do {
			while (cmp(pi, pivot) < 0) {
				i++;
				pi += elemSize;
			}
			while (cmp(pivot, pj) < 0) {
				j--;
				pj -= elemSize;
			}
			if (i <= j) {
				sndxMemMove(temp, pi, elemSize);
				sndxMemMove(pi, pj, elemSize);
				sndxMemMove(pj, temp, elemSize);
				i++;
				pi += elemSize;
				j--;
				pj -= elemSize;
			}
		} while (i <= j);

		if (j > left)
			sndxQuickSort(bytes, elemSize, cmp, left, j);
		if (i >= right)
			break;
		left = i;
	}
}

void sndxSortArray(void *base, unsigned int count, unsigned int elemSize,
		   int (*cmp)(const void *, const void *))
{
	if (base != NULL && count != 0u && elemSize != 0u && cmp != NULL)
		sndxQuickSort(base, elemSize, cmp, 0, (int)(count - 1u));
}

const char *sndxParseToken(const char *src, char *dst, unsigned int size,
			   const char *delims, const char *trim)
{
	char *out = dst;
	const char *delimSet = (delims != NULL) ? delims : ",";
	const char *trimSet = (trim != NULL) ? trim : " \t";

	while (*src != '\0' && sndxContainsChar(trimSet, *src) != 0)
		src++;

	if (dst != NULL) {
		while (*src != '\0' && sndxContainsChar(delimSet, *src) == 0 && size >= 2u) {
			*out++ = *src++;
			size--;
		}
	}

	while (*src != '\0' && sndxContainsChar(delimSet, *src) == 0)
		src++;

	if (out != NULL) {
		while (out != dst && sndxContainsChar(trimSet, out[-1]) != 0)
			out--;
		*out = '\0';
	}

	if (*src != '\0' && sndxContainsChar(delimSet, *src) != 0)
		src++;

	while (*src != '\0' && sndxContainsChar(trimSet, *src) != 0)
		src++;

	return src;
}
