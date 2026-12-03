/* Mspace-backed memory and string helpers for SceVideoSearchEmpr. */

#include "video_search_empr.h"

extern void *sceClibMspaceMalloc(SceClibMspace mspace, SceSize size);
extern void *sceClibMspaceRealloc(SceClibMspace mspace, void *ptr, SceSize size);
extern void sceClibMspaceFree(SceClibMspace mspace, void *ptr);

void *vseMemcpy(void *dst, const void *src, size_t len)
{
	uint8_t *out = (uint8_t *)dst;
	const uint8_t *in = (const uint8_t *)src;
	for (int i = 0; i < (int)len; i++)
		out[i] = in[i];
	return dst;
}

void *memset(void *dst, int val, size_t len)
{
	uint8_t *out = (uint8_t *)dst;
	for (int i = 0; i < (int)len; i++)
		out[i] = (uint8_t)val;
	return dst;
}

void *vseMemset(void *dst, int val, size_t len)
{
	uint8_t *out = (uint8_t *)dst;
	for (int i = 0; i < (int)len; i++)
		out[i] = (uint8_t)val;
	return dst;
}

int vseMemcmp(const void *lhs, const void *rhs, size_t len)
{
	const signed char *left = (const signed char *)lhs;
	const signed char *right = (const signed char *)rhs;
	for (int i = 0; i < (int)len; i++) {
		if (left[i] != right[i])
			return (int)left[i] - (int)right[i];
	}
	return 0;
}

int vseStrcmp(const char *lhs, const char *rhs)
{
	const signed char *left = (const signed char *)lhs;
	const signed char *right = (const signed char *)rhs;
	while (*left != '\0' && *right != '\0') {
		if (*left != *right)
			return (int)*left - (int)*right;
		left++;
		right++;
	}
	return 0;
}

int vseStrncmp(const char *lhs, const char *rhs, size_t len)
{
	const signed char *left = (const signed char *)lhs;
	const signed char *right = (const signed char *)rhs;
	for (int i = 0; *left != '\0' && *right != '\0' && i < (int)len; i++) {
		if (*left != *right)
			return (int)*left - (int)*right;
		left++;
		right++;
	}
	return 0;
}

size_t vseStrlen(const char *str)
{
	size_t len = 0;
	while (str[len] != '\0')
		len++;
	return len;
}

int vseAtoi(const char *str)
{
	int acc = 0;
	while (*str != '\0') {
		if (*str < '0' || *str > '9')
			break;
		acc = acc * 10 + *str - '0';
		str++;
	}
	return acc;
}

long vseAtol(const char *str)
{
	long acc = 0;
	while (*str != '\0') {
		if (*str < '0' || *str > '9')
			break;
		acc = acc * 10 + (*str - '0');
		str++;
	}
	return acc;
}

void *vseMalloc(size_t size)
{
	return sceClibMspaceMalloc(g_vseMspace, (SceSize)size);
}

void *vseRealloc(void *ptr, size_t size)
{
	return sceClibMspaceRealloc(g_vseMspace, ptr, (SceSize)size);
}

void vseFree(void *ptr)
{
	sceClibMspaceFree(g_vseMspace, ptr);
}
