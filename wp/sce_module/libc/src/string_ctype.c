#include "wp_libc_internal.h"

#include <stddef.h>
#include <stdint.h>

extern void *malloc(size_t size);
extern void free(void *ptr);

/* Dinkumware character classification bit masks */
#define WP_CT_BB 0x0001
#define WP_CT_CN 0x0002
#define WP_CT_DI 0x0004
#define WP_CT_LO 0x0008
#define WP_CT_PU 0x0010
#define WP_CT_SP 0x0020
#define WP_CT_UP 0x0040
#define WP_CT_XD 0x0080
#define WP_CT_XS 0x0100
#define WP_CT_XA 0x0200
#define WP_CT_XB 0x0400

static const short sCtypeTableRaw[257] = {
	0,
	WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB,
	WP_CT_BB, WP_CT_CN | WP_CT_XB, WP_CT_CN, WP_CT_CN, WP_CT_CN, WP_CT_CN, WP_CT_BB, WP_CT_BB,
	WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB,
	WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB, WP_CT_BB,
	WP_CT_SP | WP_CT_XB, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU,
	WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU,
	WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD,
	WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD,
	WP_CT_DI | WP_CT_XD, WP_CT_DI | WP_CT_XD, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU,
	WP_CT_PU,
	WP_CT_UP | WP_CT_XD, WP_CT_UP | WP_CT_XD, WP_CT_UP | WP_CT_XD, WP_CT_UP | WP_CT_XD,
	WP_CT_UP | WP_CT_XD, WP_CT_UP | WP_CT_XD, WP_CT_UP, WP_CT_UP,
	WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP,
	WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP, WP_CT_UP,
	WP_CT_UP, WP_CT_UP, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU,
	WP_CT_LO | WP_CT_XD, WP_CT_LO | WP_CT_XD, WP_CT_LO | WP_CT_XD, WP_CT_LO | WP_CT_XD,
	WP_CT_LO | WP_CT_XD, WP_CT_LO | WP_CT_XD, WP_CT_LO, WP_CT_LO,
	WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO,
	WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO, WP_CT_LO,
	WP_CT_LO, WP_CT_LO, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_PU, WP_CT_BB
};

static const short sTolowerTableRaw[257] = {
	-1,
	0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,
	16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,
	32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,
	48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,
	64,'a','b','c','d','e','f','g','h','i','j','k','l','m','n','o',
	'p','q','r','s','t','u','v','w','x','y','z',91,92,93,94,95,
	96,'a','b','c','d','e','f','g','h','i','j','k','l','m','n','o',
	'p','q','r','s','t','u','v','w','x','y','z',123,124,125,126,127
};

static const short sToupperTableRaw[257] = {
	-1,
	0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,
	16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,
	32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,
	48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,
	64,'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O',
	'P','Q','R','S','T','U','V','W','X','Y','Z',91,92,93,94,95,
	96,'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O',
	'P','Q','R','S','T','U','V','W','X','Y','Z',123,124,125,126,127
};

const short *_Ctype = &sCtypeTableRaw[1];
const short *_Tolotab = &sTolowerTableRaw[1];
const short *_Touptab = &sToupperTableRaw[1];
const char *_PJP_C_Copyright = "Copyright (c) 1992-2010 by P.J. Plauger. ALL RIGHTS RESERVED.";

/* Memory operations */
void *memcpy(void *dst, const void *src, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	for (size_t i = 0; i < n; ++i)
		d[i] = s[i];
	return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	if (d == s || n == 0)
		return dst;
	if (d < s) {
		for (size_t i = 0; i < n; ++i)
			d[i] = s[i];
	} else {
		for (size_t i = n; i > 0; --i)
			d[i - 1] = s[i - 1];
	}
	return dst;
}

void *memset(void *dst, int c, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	uint8_t b = (uint8_t)c;
	for (size_t i = 0; i < n; ++i)
		d[i] = b;
	return dst;
}

int memcmp(const void *lhs, const void *rhs, size_t n)
{
	const uint8_t *a = (const uint8_t *)lhs;
	const uint8_t *b = (const uint8_t *)rhs;
	for (size_t i = 0; i < n; ++i) {
		if (a[i] != b[i])
			return (int)a[i] - (int)b[i];
	}
	return 0;
}

void *memchr(const void *ptr, int c, size_t n)
{
	const uint8_t *p = (const uint8_t *)ptr;
	uint8_t target = (uint8_t)c;
	for (size_t i = 0; i < n; ++i) {
		if (p[i] == target)
			return (void *)(p + i);
	}
	return NULL;
}

/* Narrow string operations */
size_t strlen(const char *s)
{
	size_t n = 0;
	while (s[n] != '\0')
		++n;
	return n;
}

char *strcpy(char *dst, const char *src)
{
	char *out = dst;
	while ((*dst++ = *src++) != '\0') {
	}
	return out;
}

char *strncpy(char *dst, const char *src, size_t n)
{
	size_t i = 0;
	for (; i < n && src[i] != '\0'; ++i)
		dst[i] = src[i];
	for (; i < n; ++i)
		dst[i] = '\0';
	return dst;
}

char *strcat(char *dst, const char *src)
{
	char *end = dst + strlen(dst);
	strcpy(end, src);
	return dst;
}

char *strncat(char *dst, const char *src, size_t n)
{
	char *end = dst + strlen(dst);
	size_t i = 0;
	for (; i < n && src[i] != '\0'; ++i)
		end[i] = src[i];
	end[i] = '\0';
	return dst;
}

int strcmp(const char *lhs, const char *rhs)
{
	while (*lhs && *lhs == *rhs) {
		++lhs;
		++rhs;
	}
	return (int)(unsigned char)*lhs - (int)(unsigned char)*rhs;
}

int strncmp(const char *lhs, const char *rhs, size_t n)
{
	for (size_t i = 0; i < n; ++i) {
		unsigned char a = (unsigned char)lhs[i];
		unsigned char b = (unsigned char)rhs[i];
		if (a != b || a == 0)
			return (int)a - (int)b;
	}
	return 0;
}

int strcoll(const char *lhs, const char *rhs)
{
	return strcmp(lhs, rhs);
}

size_t strxfrm(char *dst, const char *src, size_t n)
{
	size_t len = strlen(src);
	if (dst && n > 0) {
		size_t copyLen = len < n - 1 ? len : n - 1;
		memcpy(dst, src, copyLen);
		dst[copyLen] = '\0';
	}
	return len;
}

int tolower(int c);
int toupper(int c);

int strcasecmp(const char *lhs, const char *rhs)
{
	while (*lhs && tolower((unsigned char)*lhs) == tolower((unsigned char)*rhs)) {
		++lhs;
		++rhs;
	}
	return tolower((unsigned char)*lhs) - tolower((unsigned char)*rhs);
}

int strncasecmp(const char *lhs, const char *rhs, size_t n)
{
	for (size_t i = 0; i < n; ++i) {
		int a = tolower((unsigned char)lhs[i]);
		int b = tolower((unsigned char)rhs[i]);
		if (a != b || a == 0)
			return a - b;
	}
	return 0;
}

char *strchr(const char *s, int c)
{
	char target = (char)c;
	for (;;) {
		if (*s == target)
			return (char *)s;
		if (*s == '\0')
			return NULL;
		++s;
	}
}

char *strrchr(const char *s, int c)
{
	char target = (char)c;
	const char *last = NULL;
	for (;;) {
		if (*s == target)
			last = s;
		if (*s == '\0')
			return (char *)last;
		++s;
	}
}

size_t strspn(const char *s, const char *accept)
{
	size_t n = 0;
	while (s[n] && strchr(accept, (unsigned char)s[n]) != NULL)
		++n;
	return n;
}

size_t strcspn(const char *s, const char *reject)
{
	size_t n = 0;
	while (s[n] && strchr(reject, (unsigned char)s[n]) == NULL)
		++n;
	return n;
}

char *strpbrk(const char *s, const char *accept)
{
	while (*s) {
		if (strchr(accept, (unsigned char)*s) != NULL)
			return (char *)s;
		++s;
	}
	return NULL;
}

char *strstr(const char *haystack, const char *needle)
{
	if (*needle == '\0')
		return (char *)haystack;
	size_t nlen = strlen(needle);
	for (; *haystack; ++haystack) {
		if (*haystack == *needle && strncmp(haystack, needle, nlen) == 0)
			return (char *)haystack;
	}
	return NULL;
}

char *strtok_r(char *str, const char *delim, char **saveptr)
{
	char *p = str ? str : *saveptr;
	if (!p)
		return NULL;
	p += strspn(p, delim);
	if (*p == '\0') {
		*saveptr = NULL;
		return NULL;
	}
	char *end = p + strcspn(p, delim);
	if (*end != '\0') {
		*end = '\0';
		*saveptr = end + 1;
	} else {
		*saveptr = NULL;
	}
	return p;
}

static char *sStrtokState = NULL;

char *strtok(char *str, const char *delim)
{
	return strtok_r(str, delim, &sStrtokState);
}

char *strdup(const char *s)
{
	size_t len = strlen(s) + 1;
	char *copy = (char *)malloc(len);
	if (copy)
		memcpy(copy, s, len);
	return copy;
}

char *strerror(int errnum)
{
	(void)errnum;
	static char msg[] = "error";
	return msg;
}

/* ctype */
int isalnum(int c)  { return (c >= 0 && c < 128) && ((sCtypeTableRaw[c + 1] & (WP_CT_DI | WP_CT_LO | WP_CT_UP)) != 0); }
int isalpha(int c)  { return (c >= 0 && c < 128) && ((sCtypeTableRaw[c + 1] & (WP_CT_LO | WP_CT_UP)) != 0); }
int isblank(int c)  { return c == ' ' || c == '\t'; }
int iscntrl(int c)  { return (c >= 0 && c < 128) && ((sCtypeTableRaw[c + 1] & (WP_CT_BB | WP_CT_CN)) != 0); }
int isdigit(int c)  { return c >= '0' && c <= '9'; }
int isgraph(int c)  { return c > 0x20 && c < 0x7F; }
int islower(int c)  { return c >= 'a' && c <= 'z'; }
int isprint(int c)  { return c >= 0x20 && c < 0x7F; }
int ispunct(int c)  { return (c >= 0 && c < 128) && ((sCtypeTableRaw[c + 1] & WP_CT_PU) != 0); }
int isspace(int c)  { return c == ' ' || (c >= '\t' && c <= '\r'); }
int isupper(int c)  { return c >= 'A' && c <= 'Z'; }
int isxdigit(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
int tolower(int c)  { return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c; }
int toupper(int c)  { return (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c; }

/* Wide ctype / wchar / multibyte */
typedef unsigned short wp_wchar_t;
typedef int wp_wint_t;
typedef size_t wp_wctype_t;
typedef size_t wp_wctrans_t;

int iswalnum(wp_wint_t wc)  { return isalnum((int)wc); }
int iswalpha(wp_wint_t wc)  { return isalpha((int)wc); }
int iswblank(wp_wint_t wc)  { return isblank((int)wc); }
int iswcntrl(wp_wint_t wc)  { return iscntrl((int)wc); }
int iswdigit(wp_wint_t wc)  { return isdigit((int)wc); }
int iswgraph(wp_wint_t wc)  { return isgraph((int)wc); }
int iswlower(wp_wint_t wc)  { return islower((int)wc); }
int iswprint(wp_wint_t wc)  { return isprint((int)wc); }
int iswpunct(wp_wint_t wc)  { return ispunct((int)wc); }
int iswspace(wp_wint_t wc)  { return isspace((int)wc); }
int iswupper(wp_wint_t wc)  { return isupper((int)wc); }
int iswxdigit(wp_wint_t wc) { return isxdigit((int)wc); }
wp_wint_t towlower(wp_wint_t wc) { return (wp_wint_t)tolower((int)wc); }
wp_wint_t towupper(wp_wint_t wc) { return (wp_wint_t)toupper((int)wc); }

wp_wctype_t wctype(const char *prop)
{
	if (!prop) return 0;
	if (strcmp(prop, "alnum") == 0) return 1;
	if (strcmp(prop, "alpha") == 0) return 2;
	if (strcmp(prop, "blank") == 0) return 3;
	if (strcmp(prop, "cntrl") == 0) return 4;
	if (strcmp(prop, "digit") == 0) return 5;
	if (strcmp(prop, "graph") == 0) return 6;
	if (strcmp(prop, "lower") == 0) return 7;
	if (strcmp(prop, "print") == 0) return 8;
	if (strcmp(prop, "punct") == 0) return 9;
	if (strcmp(prop, "space") == 0) return 10;
	if (strcmp(prop, "upper") == 0) return 11;
	if (strcmp(prop, "xdigit") == 0) return 12;
	return 0;
}

int _Iswctype(wp_wint_t wc, wp_wctype_t desc)
{
	switch (desc) {
	case 1: return iswalnum(wc);
	case 2: return iswalpha(wc);
	case 3: return iswblank(wc);
	case 4: return iswcntrl(wc);
	case 5: return iswdigit(wc);
	case 6: return iswgraph(wc);
	case 7: return iswlower(wc);
	case 8: return iswprint(wc);
	case 9: return iswpunct(wc);
	case 10: return iswspace(wc);
	case 11: return iswupper(wc);
	case 12: return iswxdigit(wc);
	default: return 0;
	}
}

int iswctype(wp_wint_t wc, wp_wctype_t desc) { return _Iswctype(wc, desc); }

wp_wctrans_t wctrans(const char *prop)
{
	if (!prop) return 0;
	if (strcmp(prop, "tolower") == 0) return 1;
	if (strcmp(prop, "toupper") == 0) return 2;
	return 0;
}

wp_wint_t _Towctrans(wp_wint_t wc, wp_wctrans_t desc)
{
	if (desc == 1) return towlower(wc);
	if (desc == 2) return towupper(wc);
	return wc;
}

wp_wint_t towctrans(wp_wint_t wc, wp_wctrans_t desc) { return _Towctrans(wc, desc); }

wp_wint_t _Btowc(int c) { return (c >= 0 && c < 128) ? (wp_wint_t)c : -1; }
wp_wint_t btowc(int c) { return _Btowc(c); }
int _Wctob(wp_wint_t wc) { return (wc >= 0 && wc < 128) ? (int)wc : -1; }
int wctob(wp_wint_t wc) { return _Wctob(wc); }

int _Mbtowc(wp_wchar_t *pwc, const char *s, size_t n, void *ps)
{
	(void)ps;
	if (!s) return 0;
	if (n == 0) return -2;
	unsigned char b = (unsigned char)*s;
	if (pwc) *pwc = (wp_wchar_t)b;
	return b == 0 ? 0 : 1;
}

int mbtowc(wp_wchar_t *pwc, const char *s, size_t n) { return _Mbtowc(pwc, s, n, NULL); }
int mblen(const char *s, size_t n) { return mbtowc(NULL, s, n); }
size_t mbrtowc(wp_wchar_t *pwc, const char *s, size_t n, void *ps) { return (size_t)_Mbtowc(pwc, s, n, ps); }
size_t mbrlen(const char *s, size_t n, void *ps) { return mbrtowc(NULL, s, n, ps); }
int mbsinit(const void *ps) { (void)ps; return 1; }

int _Wctomb(char *s, wp_wchar_t wc, void *ps)
{
	(void)ps;
	if (!s) return 0;
	*s = (char)(wc & 0xFF);
	return 1;
}

int wctomb(char *s, wp_wchar_t wc) { return _Wctomb(s, wc, NULL); }
size_t wcrtomb(char *s, wp_wchar_t wc, void *ps) { return (size_t)_Wctomb(s, wc, ps); }

size_t mbsrtowcs(wp_wchar_t *dst, const char **src, size_t len, void *ps)
{
	(void)ps;
	size_t count = 0;
	const char *p = *src;
	while (count < len) {
		unsigned char b = (unsigned char)*p;
		if (dst) dst[count] = (wp_wchar_t)b;
		if (b == 0) {
			*src = NULL;
			return count;
		}
		++p;
		++count;
	}
	*src = p;
	return count;
}

size_t mbstowcs(wp_wchar_t *dst, const char *src, size_t len)
{
	const char *p = src;
	return mbsrtowcs(dst, &p, len, NULL);
}

size_t wcsrtombs(char *dst, const wp_wchar_t **src, size_t len, void *ps)
{
	(void)ps;
	size_t count = 0;
	const wp_wchar_t *p = *src;
	while (count < len) {
		wp_wchar_t wc = *p;
		if (dst) dst[count] = (char)(wc & 0xFF);
		if (wc == 0) {
			*src = NULL;
			return count;
		}
		++p;
		++count;
	}
	*src = p;
	return count;
}

size_t wcstombs(char *dst, const wp_wchar_t *src, size_t len)
{
	const wp_wchar_t *p = src;
	return wcsrtombs(dst, &p, len, NULL);
}

/* Wide string & memory operations */
size_t wcslen(const wp_wchar_t *s) { size_t n = 0; while (s[n]) ++n; return n; }
wp_wchar_t *wcscpy(wp_wchar_t *d, const wp_wchar_t *s) { wp_wchar_t *o = d; while ((*d++ = *s++) != 0) {} return o; }
wp_wchar_t *wcsncpy(wp_wchar_t *d, const wp_wchar_t *s, size_t n) {
	size_t i = 0; for (; i < n && s[i]; ++i) d[i] = s[i]; for (; i < n; ++i) d[i] = 0; return d;
}
wp_wchar_t *wcscat(wp_wchar_t *d, const wp_wchar_t *s) { wcscpy(d + wcslen(d), s); return d; }
wp_wchar_t *wcsncat(wp_wchar_t *d, const wp_wchar_t *s, size_t n) {
	wp_wchar_t *e = d + wcslen(d); size_t i = 0; for (; i < n && s[i]; ++i) e[i] = s[i]; e[i] = 0; return d;
}
int wcscmp(const wp_wchar_t *a, const wp_wchar_t *b) { while (*a && *a == *b) { ++a; ++b; } return (int)*a - (int)*b; }
int wcsncmp(const wp_wchar_t *a, const wp_wchar_t *b, size_t n) {
	for (size_t i = 0; i < n; ++i) if (a[i] != b[i] || !a[i]) return (int)a[i] - (int)b[i];
	return 0;
}
int wcscoll(const wp_wchar_t *a, const wp_wchar_t *b) { return wcscmp(a, b); }
size_t wcsxfrm(wp_wchar_t *d, const wp_wchar_t *s, size_t n) {
	size_t l = wcslen(s); if (d && n) { size_t c = l < n - 1 ? l : n - 1; for (size_t i = 0; i < c; ++i) d[i] = s[i]; d[c] = 0; } return l;
}
wp_wchar_t *wcschr(const wp_wchar_t *s, wp_wchar_t c) {
	for (;;) { if (*s == c) return (wp_wchar_t *)s; if (!*s) return NULL; ++s; }
}
wp_wchar_t *wcsrchr(const wp_wchar_t *s, wp_wchar_t c) {
	const wp_wchar_t *last = NULL;
	for (;;) { if (*s == c) last = s; if (!*s) return (wp_wchar_t *)last; ++s; }
}
size_t wcsspn(const wp_wchar_t *s, const wp_wchar_t *acc) { size_t n = 0; while (s[n] && wcschr(acc, s[n])) ++n; return n; }
size_t wcscspn(const wp_wchar_t *s, const wp_wchar_t *rej) { size_t n = 0; while (s[n] && !wcschr(rej, s[n])) ++n; return n; }
wp_wchar_t *wcspbrk(const wp_wchar_t *s, const wp_wchar_t *acc) { while (*s) { if (wcschr(acc, *s)) return (wp_wchar_t *)s; ++s; } return NULL; }
wp_wchar_t *wcsstr(const wp_wchar_t *h, const wp_wchar_t *nd) {
	if (!*nd) return (wp_wchar_t *)h;
	size_t l = wcslen(nd);
	for (; *h; ++h) if (*h == *nd && wcsncmp(h, nd, l) == 0) return (wp_wchar_t *)h;
	return NULL;
}
wp_wchar_t *wcstok(wp_wchar_t *str, const wp_wchar_t *delim, wp_wchar_t **ptr) {
	wp_wchar_t *p = str ? str : *ptr;
	if (!p) return NULL;
	p += wcsspn(p, delim);
	if (!*p) { *ptr = NULL; return NULL; }
	wp_wchar_t *end = p + wcscspn(p, delim);
	if (*end) { *end = 0; *ptr = end + 1; } else { *ptr = NULL; }
	return p;
}
wp_wchar_t *wmemcpy(wp_wchar_t *d, const wp_wchar_t *s, size_t n) { return (wp_wchar_t *)memcpy(d, s, n * sizeof(wp_wchar_t)); }
wp_wchar_t *wmemmove(wp_wchar_t *d, const wp_wchar_t *s, size_t n) { return (wp_wchar_t *)memmove(d, s, n * sizeof(wp_wchar_t)); }
wp_wchar_t *wmemset(wp_wchar_t *d, wp_wchar_t c, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = c; return d; }
int wmemcmp(const wp_wchar_t *a, const wp_wchar_t *b, size_t n) {
	for (size_t i = 0; i < n; ++i) if (a[i] != b[i]) return (int)a[i] - (int)b[i];
	return 0;
}
wp_wchar_t *wmemchr(const wp_wchar_t *s, wp_wchar_t c, size_t n) {
	for (size_t i = 0; i < n; ++i) if (s[i] == c) return (wp_wchar_t *)(s + i);
	return NULL;
}

/* Numeric conversions */
static int digitValue(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'z') return c - 'a' + 10;
	if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
	return -1;
}

unsigned long long _Stoullx(const char *s, char **endptr, int base, int *perr)
{
	const char *p = s;
	if (perr) *perr = 0;
	while (isspace((unsigned char)*p)) ++p;
	int neg = 0;
	if (*p == '-') { neg = 1; ++p; }
	else if (*p == '+') { ++p; }
	if (base == 0) {
		if (*p == '0') {
			if (p[1] == 'x' || p[1] == 'X') { base = 16; p += 2; }
			else { base = 8; }
		} else {
			base = 10;
		}
	} else if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
		p += 2;
	}
	const char *start = p;
	unsigned long long acc = 0ULL;
	for (;;) {
		int d = digitValue((unsigned char)*p);
		if (d < 0 || d >= base) break;
		acc = acc * (unsigned long long)base + (unsigned long long)d;
		++p;
	}
	if (endptr) *endptr = (char *)(p == start ? s : p);
	return neg ? (unsigned long long)(-(long long)acc) : acc;
}

long long _Stollx(const char *s, char **endptr, int base, int *perr)
{
	return (long long)_Stoullx(s, endptr, base, perr);
}

unsigned long _Stoulx(const char *s, char **endptr, int base, int *perr)
{
	return (unsigned long)_Stoullx(s, endptr, base, perr);
}

long _Stolx(const char *s, char **endptr, int base, int *perr)
{
	return (long)_Stollx(s, endptr, base, perr);
}

unsigned long _Stoul(const char *s, char **endptr, int base) { return _Stoulx(s, endptr, base, NULL); }
unsigned long long _Stoull(const char *s, char **endptr, int base) { return _Stoullx(s, endptr, base, NULL); }
long long _Stoll(const char *s, char **endptr, int base) { return _Stollx(s, endptr, base, NULL); }

long strtol(const char *s, char **endptr, int base) { return _Stolx(s, endptr, base, NULL); }
unsigned long strtoul(const char *s, char **endptr, int base) { return _Stoulx(s, endptr, base, NULL); }
long long strtoll(const char *s, char **endptr, int base) { return _Stollx(s, endptr, base, NULL); }
unsigned long long strtoull(const char *s, char **endptr, int base) { return _Stoullx(s, endptr, base, NULL); }
intmax_t strtoimax(const char *s, char **endptr, int base) { return (intmax_t)strtoll(s, endptr, base); }
uintmax_t strtoumax(const char *s, char **endptr, int base) { return (uintmax_t)strtoull(s, endptr, base); }

double _Stodx(const char *s, char **endptr, long pten, int *perr)
{
	if (perr) *perr = 0;
	const char *p = s;
	while (isspace((unsigned char)*p)) ++p;
	int neg = 0;
	if (*p == '-') { neg = 1; ++p; }
	else if (*p == '+') { ++p; }
	const char *start = p;
	double val = 0.0;
	int any = 0;
	while (isdigit((unsigned char)*p)) {
		val = val * 10.0 + (double)(*p - '0');
		++p;
		any = 1;
	}
	if (*p == '.') {
		++p;
		double frac = 0.1;
		while (isdigit((unsigned char)*p)) {
			val += (double)(*p - '0') * frac;
			frac *= 0.1;
			++p;
			any = 1;
		}
	}
	long expVal = pten;
	if (any && (*p == 'e' || *p == 'E')) {
		const char *ep = p + 1;
		int eneg = 0;
		if (*ep == '-') { eneg = 1; ++ep; }
		else if (*ep == '+') { ++ep; }
		if (isdigit((unsigned char)*ep)) {
			long e = 0;
			while (isdigit((unsigned char)*ep)) {
				if (e < 10000) e = e * 10 + (*ep - '0');
				++ep;
			}
			expVal += eneg ? -e : e;
			p = ep;
		}
	}
	if (endptr) *endptr = (char *)(any ? p : s);
	if (!any) return 0.0;
	while (expVal > 0) { val *= 10.0; --expVal; }
	while (expVal < 0) { val *= 0.1; ++expVal; }
	return neg ? -val : val;
}

double _Stod(const char *s, char **endptr, long pten) { return _Stodx(s, endptr, pten, NULL); }
float _Stofx(const char *s, char **endptr, long pten, int *perr) { return (float)_Stodx(s, endptr, pten, perr); }
float _Stof(const char *s, char **endptr, long pten) { return _Stofx(s, endptr, pten, NULL); }
long double _Stoldx(const char *s, char **endptr, long pten, int *perr) { return (long double)_Stodx(s, endptr, pten, perr); }
long double _Stold(const char *s, char **endptr, long pten) { return _Stoldx(s, endptr, pten, NULL); }

double strtod(const char *s, char **endptr) { return _Stodx(s, endptr, 0, NULL); }
float strtof(const char *s, char **endptr) { return _Stofx(s, endptr, 0, NULL); }
long double strtold(const char *s, char **endptr) { return _Stoldx(s, endptr, 0, NULL); }

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
long long atoll(const char *s) { return strtoll(s, NULL, 10); }
double atof(const char *s) { return strtod(s, NULL); }

/* Wide string numeric conversions */
static void wideToNarrow(const wp_wchar_t *ws, char *buf, size_t maxLen)
{
	size_t i = 0;
	for (; i + 1 < maxLen && ws[i]; ++i)
		buf[i] = (ws[i] < 128) ? (char)ws[i] : ' ';
	buf[i] = '\0';
}

unsigned long _WStoul(const wp_wchar_t *s, wp_wchar_t **endptr, int base)
{
	char tmp[128];
	wideToNarrow(s, tmp, sizeof(tmp));
	char *ep = NULL;
	unsigned long v = strtoul(tmp, &ep, base);
	if (endptr) *endptr = (wp_wchar_t *)(s + (ep - tmp));
	return v;
}

double _WStod(const wp_wchar_t *s, wp_wchar_t **endptr, long pten)
{
	char tmp[128];
	wideToNarrow(s, tmp, sizeof(tmp));
	char *ep = NULL;
	double v = _Stodx(tmp, &ep, pten, NULL);
	if (endptr) *endptr = (wp_wchar_t *)(s + (ep - tmp));
	return v;
}

float _WStof(const wp_wchar_t *s, wp_wchar_t **endptr, long pten) { return (float)_WStod(s, endptr, pten); }
long double _WStold(const wp_wchar_t *s, wp_wchar_t **endptr, long pten) { return (long double)_WStod(s, endptr, pten); }
long wcstol(const wp_wchar_t *s, wp_wchar_t **endptr, int base) { return (long)_WStoul(s, endptr, base); }
unsigned long wcstoul(const wp_wchar_t *s, wp_wchar_t **endptr, int base) { return _WStoul(s, endptr, base); }
long long wcstoll(const wp_wchar_t *s, wp_wchar_t **endptr, int base) {
	char tmp[128]; wideToNarrow(s, tmp, sizeof(tmp)); char *ep = NULL;
	long long v = strtoll(tmp, &ep, base); if (endptr) *endptr = (wp_wchar_t *)(s + (ep - tmp)); return v;
}
unsigned long long wcstoull(const wp_wchar_t *s, wp_wchar_t **endptr, int base) {
	char tmp[128]; wideToNarrow(s, tmp, sizeof(tmp)); char *ep = NULL;
	unsigned long long v = strtoull(tmp, &ep, base); if (endptr) *endptr = (wp_wchar_t *)(s + (ep - tmp)); return v;
}
intmax_t wcstoimax(const wp_wchar_t *s, wp_wchar_t **endptr, int base) { return (intmax_t)wcstoll(s, endptr, base); }
uintmax_t wcstoumax(const wp_wchar_t *s, wp_wchar_t **endptr, int base) { return (uintmax_t)wcstoull(s, endptr, base); }
double wcstod(const wp_wchar_t *s, wp_wchar_t **endptr) { return _WStod(s, endptr, 0); }
float wcstof(const wp_wchar_t *s, wp_wchar_t **endptr) { return _WStof(s, endptr, 0); }
long double wcstold(const wp_wchar_t *s, wp_wchar_t **endptr) { return _WStold(s, endptr, 0); }

/* stdlib utilities */
int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
long long llabs(long long x) { return x < 0 ? -x : x; }
intmax_t imaxabs(intmax_t x) { return x < 0 ? -x : x; }

typedef struct { int quot; int rem; } wp_div_t;
typedef struct { long quot; long rem; } wp_ldiv_t;
typedef struct { long long quot; long long rem; } wp_lldiv_t;
typedef struct { intmax_t quot; intmax_t rem; } wp_imaxdiv_t;

wp_div_t div(int num, int den) { wp_div_t r = { num / den, num % den }; return r; }
wp_ldiv_t ldiv(long num, long den) { wp_ldiv_t r = { num / den, num % den }; return r; }
wp_lldiv_t lldiv(long long num, long long den) { wp_lldiv_t r = { num / den, num % den }; return r; }
wp_imaxdiv_t imaxdiv(intmax_t num, intmax_t den) { wp_imaxdiv_t r = { num / den, num % den }; return r; }

static unsigned int sRandSeed = 1U;

int rand_r(unsigned int *seed)
{
	unsigned int next = *seed * 1103515245U + 12345U;
	*seed = next;
	return (int)((next >> 16) & 0x7FFFU);
}

int rand(void)
{
	return rand_r(&sRandSeed);
}

void srand(unsigned int seed)
{
	sRandSeed = seed;
}

void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
	int (*compar)(const void *, const void *))
{
	const uint8_t *bytes = (const uint8_t *)base;
	size_t lo = 0;
	size_t hi = nmemb;
	while (lo < hi) {
		size_t mid = lo + (hi - lo) / 2U;
		const void *elem = bytes + mid * size;
		int cmp = compar(key, elem);
		if (cmp == 0) return (void *)elem;
		if (cmp < 0) hi = mid;
		else lo = mid + 1U;
	}
	return NULL;
}

static void swapBytes(uint8_t *lhs, uint8_t *rhs, size_t size)
{
	if (lhs == rhs) return;
	for (size_t i = 0; i < size; ++i) {
		uint8_t t = lhs[i];
		lhs[i] = rhs[i];
		rhs[i] = t;
	}
}

static void qsortRange(uint8_t *base, size_t lo, size_t hi, size_t size,
	int (*compar)(const void *, const void *))
{
	if (hi <= lo + 1U)
		return;
	size_t pivotIdx = lo + (hi - lo) / 2U;
	swapBytes(base + pivotIdx * size, base + (hi - 1U) * size, size);
	size_t store = lo;
	for (size_t i = lo; i < hi - 1U; ++i) {
		if (compar(base + i * size, base + (hi - 1U) * size) < 0) {
			swapBytes(base + i * size, base + store * size, size);
			++store;
		}
	}
	swapBytes(base + store * size, base + (hi - 1U) * size, size);
	qsortRange(base, lo, store, size, compar);
	qsortRange(base, store + 1U, hi, size, compar);
}

void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *))
{
	if (base && nmemb > 1U && size > 0U && compar)
		qsortRange((uint8_t *)base, 0U, nmemb, size, compar);
}
