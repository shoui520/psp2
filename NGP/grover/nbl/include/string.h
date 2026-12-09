/*
 * string.h - NBL's string functions, from NetBSD's libkern (lib/libkern/libkern.h), for the
 * open-source code it builds (zlib, OpenSSL)
 */
#ifndef NBL_STRING_H
#define NBL_STRING_H

#include <stddef.h>

void *memcpy(void *dst, const void *src, size_t len);
void *memmove(void *dst, const void *src, size_t len);
void *memset(void *dst, int c, size_t len);
void *memchr(const void *ptr, int c, size_t len);
int memcmp(const void *left, const void *right, size_t len);
size_t strlen(const char *str);
char *strcpy(char *dst, const char *src);
int strcmp(const char *left, const char *right);

#endif /* NBL_STRING_H */
