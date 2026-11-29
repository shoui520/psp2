/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC02B50..0xBFC02D20)
 * C89 memory utilities: memcpy, memset, memmove, memcmp, memchr
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

unsigned char *
memcpy(dst, src, len)
	register unsigned char *dst;
	register unsigned char *src;
	register int len;
{
	unsigned char *orig;

	if (dst == 0)
		return 0;
	orig = dst;
	while (len > 0) {
		*dst++ = *src++;
		len--;
	}
	return orig;
}

unsigned char *
memset(dst, fill, len)
	register unsigned char *dst;
	register unsigned char fill;
	register int len;
{
	unsigned char *orig;

	if (dst == 0 || len <= 0)
		return 0;
	orig = dst;
	while (len > 0) {
		*dst++ = fill;
		len--;
	}
	return orig;
}

unsigned char *
memmove(dst, src, len)
	register unsigned char *dst;
	register unsigned char *src;
	register int len;
{
	unsigned char *orig;

	if (dst == 0)
		return 0;
	if (dst > src && dst < src + len) {
		orig = dst;
		dst += len;
		src += len;
		while (len >= 0) {
			*dst-- = *src--;
			len--;
		}
	} else {
		orig = dst;
		while (len > 0) {
			*dst++ = *src++;
			len--;
		}
	}
	return orig;
}

int
memcmp(lhs, rhs, len)
	register unsigned char *lhs;
	register unsigned char *rhs;
	register int len;
{
	if (lhs == 0 || rhs == 0)
		return 0;
	while (--len >= 0) {
		if (*lhs++ != *rhs++)
			break;
	}
	return (len < 0) ? 0 : (*lhs - *rhs);
}

unsigned char *
memchr(buf, target, len)
	register unsigned char *buf;
	register unsigned char target;
	register int len;
{
	if (buf == 0 || len <= 0)
		return 0;
	while (--len >= 0) {
		if (*buf++ == target)
			return buf - 1;
	}
	return 0;
}
