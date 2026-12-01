/*
 * Clib wrappers for compiler-emitted memcpy/memset calls in SceSasUser.
 */
#include <stddef.h>

extern void *sceClibMemcpy_safe(void *dst, const void *src, size_t len);
extern void *sceClibMemset(void *dst, int c, size_t len);

void *memcpy(void *dst, const void *src, size_t len)
{
	return sceClibMemcpy_safe(dst, src, len);
}

void *memset(void *dst, int c, size_t len)
{
	return sceClibMemset(dst, c, len);
}
