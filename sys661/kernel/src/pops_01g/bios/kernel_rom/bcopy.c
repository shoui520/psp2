/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC01A90..0xBFC01B80)
 * BSD memory utilities: bcopy, bzero, bcmp (compiled with cc2.11 -EL -O2 -G 0).
 */

unsigned char *
bcopy(src, dst, len)
	register unsigned char *src;
	register unsigned char *dst;
	register int len;
{
	unsigned char *orig;

	if (src == 0)
		return 0;
	orig = src;
	while (len > 0) {
		*dst++ = *src++;
		len--;
	}
	return orig;
}

unsigned char *
bzero(dst, len)
	register unsigned char *dst;
	register int len;
{
	unsigned char *orig;

	if (dst == 0 || len <= 0)
		return 0;
	orig = dst;
	while (len > 0) {
		*dst++ = 0;
		len--;
	}
	return orig;
}

int
bcmp(lhs, rhs, len)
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
