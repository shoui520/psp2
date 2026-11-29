/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC03190..0xBFC03910)
 * C89 string routines: strcat, strncat, strcmp, strncmp, strcpy, strncpy,
 * strlen, index, rindex, strchr, strrchr, strpbrk, strspn, strcspn,
 * strtok, strstr (compiled with cc2.11 -EL -O2 -G 0).
 */

static char g_strtokBuf[256];
static char *g_strtokPtr;

char *
strcat(dst, src)
	register char *dst;
	register char *src;
{
	char *orig;

	if (dst == 0 || src == 0)
		return 0;
	orig = dst;
	while (*dst++)
		;
	dst--;
	while ((*dst++ = *src++))
		;
	return orig;
}

char *
strncat(dst, src, max_len)
	register char *dst;
	register char *src;
	register int max_len;
{
	char *orig;

	if (dst == 0 || src == 0)
		return 0;
	orig = dst;
	while (*dst++)
		;
	dst--;
	while ((*dst++ = *src++)) {
		if (--max_len < 0) {
			*--dst = 0;
			break;
		}
	}
	return orig;
}

int
strcmp(lhs, rhs)
	register char *lhs;
	register char *rhs;
{
	if (lhs == 0 || rhs == 0) {
		if (lhs == rhs)
			return 0;
		if (lhs == 0)
			return -1;
		return 1;
	}
	while (*lhs == *rhs++) {
		if (*lhs++ == 0)
			return 0;
	}
	return *lhs - *--rhs;
}

int
strncmp(lhs, rhs, max_len)
	register char *lhs;
	register char *rhs;
	register int max_len;
{
	if (lhs == 0 || rhs == 0) {
		if (lhs == rhs)
			return 0;
		if (lhs == 0)
			return -1;
		return 1;
	}
	while (--max_len >= 0 && *lhs == *rhs++) {
		if (*lhs++ == 0)
			return 0;
	}
	return (max_len < 0) ? 0 : (*lhs - *--rhs);
}

char *
strcpy(dst, src)
	register char *dst;
	register char *src;
{
	char *orig;

	if (dst == 0 || src == 0)
		return 0;
	orig = dst;
	while ((*dst++ = *src++))
		;
	return orig;
}

char *
strncpy(dst, src, max_len)
	register char *dst;
	register char *src;
	register int max_len;
{
	char *orig;
	register int count;

	if (dst == 0 || src == 0)
		return 0;
	orig = dst;
	for (count = 0; count < max_len; count++) {
		if ((*dst++ = *src++) == 0) {
			while (++count < max_len)
				*dst++ = 0;
			return orig;
		}
	}
	return orig;
}

int
strlen(str)
	register char *str;
{
	register int count = 0;

	if (str == 0)
		return 0;
	while (*str++)
		count++;
	return count;
}

char *
index(str, target)
	register char *str;
	register char target;
{
	if (str == 0)
		return 0;
	do {
		if (*str == target)
			return str;
	} while (*str++);
	return 0;
}

char *
rindex(str, target)
	register char *str;
	register char target;
{
	char *start;

	if (str == 0)
		return 0;
	start = str;
	while (*str++)
		;
	str--;
	do {
		if (*str == target)
			return str;
	} while (str-- > start);
	return 0;
}

char *
strchr(str, target)
	register char *str;
	register char target;
{
	if (str == 0)
		return 0;
	do {
		if (*str == target)
			return str;
	} while (*str++);
	return 0;
}

char *
strrchr(str, target)
	register char *str;
	register char target;
{
	char *start;

	if (str == 0)
		return 0;
	start = str;
	while (*str++)
		;
	str--;
	do {
		if (*str == target)
			return str;
	} while (str-- > start);
	return 0;
}

char *
strpbrk(str, accept)
	register char *str;
	char *accept;
{
	register char *scan;
	char *orig = str;

	while (*str) {
		for (scan = accept; *scan; scan++) {
			if (*scan == *str)
				return str;
		}
		str++;
	}
	if (orig == str)
		return 0;
}

int
strspn(str, accept)
	register char *str;
	char *accept;
{
	register char *scan;
	char *orig = str;

	while (*str) {
		for (scan = accept; *scan; scan++) {
			if (*scan == *str)
				break;
		}
		if (*scan == 0)
			break;
		str++;
	}
	return str - orig;
}

int
strcspn(str, reject)
	register char *str;
	char *reject;
{
	register char *scan;
	char *orig = str;

	while (*str) {
		for (scan = reject; *scan; scan++) {
			if (*scan == *str)
				break;
		}
		if (*scan != 0)
			break;
		str++;
	}
	return str - orig;
}

char *
strtok(str, delim)
	char *str;
	char *delim;
{
	register char *cur;
	register char *scan;
	char *tok;

	if (str == 0) {
		cur = g_strtokPtr;
	} else {
		strcpy(g_strtokBuf, str);
		cur = g_strtokBuf;
	}
	tok = cur;
	while (*cur) {
		for (scan = delim; *scan; scan++) {
			if (*scan == *cur)
				goto found_delim;
		}
		cur++;
	}
	if (tok == cur) {
		g_strtokPtr = cur;
		return 0;
	}
found_delim:
	while (*cur) {
		for (scan = delim; *scan; scan++) {
			if (*scan != *cur)
				goto end_token;
		}
		*cur++ = 0;
	}
	if (*cur == 0 && tok == cur) {
		g_strtokPtr = cur;
		return 0;
	}
end_token:
	*cur++ = 0;
	g_strtokPtr = cur;
	return tok;
}

char *
strstr(haystack, needle)
	register char *haystack;
	char *needle;
{
	register int matched = 0;
	register char *sub = needle;
	char *match_start = haystack;

	while (*haystack) {
		if (*haystack == *sub) {
			if (*++sub == 0)
				return match_start;
			if (!matched) {
				match_start = haystack;
				matched = 1;
			}
		} else {
			sub = needle;
			matched = 0;
		}
		haystack++;
	}
	return 0;
}
