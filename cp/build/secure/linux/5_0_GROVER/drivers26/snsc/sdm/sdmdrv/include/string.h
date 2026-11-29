/*
 * the SDM driver's build of OpenSSL's AES, and platform.c: the kernel's memcpy() and
 * memset(), as functions; not <linux/string.h>, whose integer typedefs clash with
 * aes_locl.h's
 */
#ifndef SDMDRV_STRING_H
#define SDMDRV_STRING_H

#include <linux/stddef.h>
#include <asm/posix_types.h>

void *memcpy(void *dest, const void *src, __kernel_size_t n);
void *memset(void *s, int c, __kernel_size_t n);

#endif
