#pragma once

#include <stddef.h>

#ifdef __cplusplus
namespace paf { namespace memory { class HeapAllocator; } }

extern "C" {
void emailSetAllocator(paf::memory::HeapAllocator *allocator);
#endif
void emailFree(void *ptr);
void *emailMalloc(size_t size);
void *emailRealloc(void *ptr, size_t size);
void *emailMemalign(size_t alignment, size_t size);
int email_atoi(const char *text);
void *email_memcpy(void *dst, const void *src, size_t size);
int email_memcmp(const void *left, const void *right, size_t size);
void *email_memmove(void *dst, const void *src, size_t size);
void *email_memset(void *dst, int value, size_t size);
int email_strcmp(const char *left, const char *right);
int email_strncmp(const char *left, const char *right, size_t size);
int email_strcasecmp(const char *left, const char *right);
int email_strncasecmp(const char *left, const char *right, size_t size);
char *email_strncpy(char *dst, const char *src, size_t size);
size_t email_strlen(const char *text);
char *email_strtok_r(char *text, const char *delimiters, char **save);
int emailToLower(int ch);
int emailToUpper(int ch);
#ifdef __cplusplus
}
#endif
