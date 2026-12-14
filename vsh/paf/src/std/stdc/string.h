/* C layouts of paf::basic_string<char> and paf::basic_string<wchar_t>. */
#ifndef PAF_STD_STRING_H
#define PAF_STD_STRING_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include "../stdc++/new.h"

char *sce_paf_strchr(const char *str, int ch);
char *sce_paf_strrchr(const char *str, int ch);
uint16_t *sce_paf_wcschr(const uint16_t *str, int ch);
uint16_t *sce_paf_wcsrchr(const uint16_t *str, int ch);
int sce_paf_wcscmp(const uint16_t *left, const uint16_t *right);
uint16_t *sce_paf_wcscpy(uint16_t *destination, const uint16_t *source);
uint16_t *sce_paf_wcscat(uint16_t *destination, const uint16_t *source);
uint16_t *sce_paf_wcsncpy(uint16_t *destination, const uint16_t *source,
			  size_t num);
uint16_t *sce_paf_wcsncat(uint16_t *destination, const uint16_t *source,
			  size_t num);
int sce_paf_wcsncmp(const uint16_t *left, const uint16_t *right, size_t num);
int sce_paf_wcscasecmp(const uint16_t *left, const uint16_t *right);
int sce_paf_wcsncasecmp(const uint16_t *left, const uint16_t *right,
			 size_t num);
size_t sce_paf_wcsspn(const uint16_t *str, const uint16_t *accept);
size_t sce_paf_wcscspn(const uint16_t *str, const uint16_t *reject);
size_t sce_paf_wcsnlen(const uint16_t *str, size_t limit);
uint16_t *sce_paf_wcspbrk(const uint16_t *str, const uint16_t *accept);
int sce_paf_strcmp(const char *left, const char *right);
int sce_paf_strncmp(const char *left, const char *right, size_t num);
int sce_paf_strcasecmp(const char *left, const char *right);
int sce_paf_strncasecmp(const char *left, const char *right, size_t num);
char *sce_paf_strcpy(char *destination, const char *source);
char *sce_paf_strcat(char *destination, const char *source);
char *sce_paf_strncat(char *destination, const char *source, size_t num);
size_t sce_paf_strspn(const char *str, const char *accept);
size_t sce_paf_strcspn(const char *str, const char *reject);
char *sce_paf_strpbrk(const char *str, const char *accept);
char *sce_paf_private_strtok(const char *haystack, const char *needle);
uint16_t *sce_paf_wcsstr(const uint16_t *haystack, const uint16_t *needle);
uint16_t *sce_paf_wcstok(uint16_t *str, const uint16_t *delimiters,
			       uint16_t **save);
char *sce_paf_strtok_r(char *str, const char *delimiters, char **save);
char *sce_paf_strtok(char *str, const char *delimiters);
size_t sce_paf_strlcpy(char *destination, const char *source, size_t size);
size_t sce_paf_strlcat(char *destination, const char *source, size_t size);

char *sce_paf_strncpy(char *destination, const char *source, size_t num);

typedef struct PafString {
	char *ptr;
	size_t count;
	unsigned char alloc;
} PafString;

typedef struct PafWString {
	uint16_t *ptr;
	size_t count;
	unsigned char alloc;
} PafWString;

typedef char PafStringSizeCheck[sizeof(PafString) == 12 ? 1 : -1];
typedef char PafWStringSizeCheck[sizeof(PafWString) == 12 ? 1 : -1];

extern char PafStringEmpty;
extern uint16_t PafWStringEmpty;

void *sce_paf_memset(void *dst, int ch, size_t len);
void *sce_paf_memset32(void *dst, uint32_t pattern, uint32_t count);
void *sce_paf_memchr(const void *ptr, int ch, size_t count);
void *sce_paf_memcpy(void *dst, const void *src, size_t count);
void *sce_paf_wmemcpy(void *destination, const void *source, size_t count);
void *sce_paf_wmemmove(void *destination, const void *source, size_t count);
uint16_t *sce_paf_wmemset(uint16_t *destination, int value, size_t count);
int sce_paf_wmemcmp(const uint16_t *left, const uint16_t *right, size_t count);
int sce_paf_memcmp(const void *left, const void *right, size_t count);
int sce_paf_bcmp(const void *left, const void *right, size_t count);
void *sce_paf_memmove(void *dst, const void *src, size_t count);
/* The native bcopy export takes source first. */
void *sce_paf_bcopy(const void *src, void *dst, size_t count);
void *sce_paf_bzero(void *dst, size_t count);
/* Sony: memset forwarding export. */
void *memset(void *dst, int ch, size_t count);
/* Native memcpy forwarding export. */
void *memcpy(void *dst, const void *src, size_t count);
size_t sce_paf_strlen(const char *str);
size_t sce_paf_wcslen(const uint16_t *str);
uint16_t *sce_paf_wmemchr(const uint16_t *ptr, uint16_t ch, size_t count);
int sce_paf_swprintf(uint16_t *buffer, size_t bufsz, const uint16_t *format, ...);
int sce_paf_vswprintf(uint16_t *buffer, size_t bufsz, const uint16_t *format,
		     va_list args);
/* Sony's basic_string members (their C++ definitions are in vsh/paf/include/std/string), called
   from C by their symbols, which these macros give C names */
#define PafStringConstruct _ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1ERKS4_
PafString *PafStringConstruct(PafString *self, const void *allocator);
#define PafStringDestruct _ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEED1Ev
PafString *PafStringDestruct(PafString *self);
#define PafWStringConstruct _ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEEC1ERKS4_
PafWString *PafWStringConstruct(PafWString *self, const void *allocator);
#define PafWStringDestruct _ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEED1Ev
PafWString *PafWStringDestruct(PafWString *self);

#define PafWStringErase _ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE5eraseEjj
PafWString *PafWStringErase(PafWString *self, size_t pos, size_t len);
#define PafWStringAppend _ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE6appendEjw
PafWString *PafWStringAppend(PafWString *self, size_t len, uint16_t value);
#define PafWStringAssign _ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE6assignEPKwj
PafWString *PafWStringAssign(PafWString *self, const uint16_t *src, size_t len);
#define PafWStringCopy _ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE6assignERKS5_
PafWString *PafWStringCopy(PafWString *self, const PafWString *src);
#define PafStringErase _ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE5eraseEjj
PafString *PafStringErase(PafString *self, size_t pos, size_t len);
#define PafStringAppend _ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendEjc
PafString *PafStringAppend(PafString *self, size_t len, char value);
#define PafStringAssign _ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignEPKcj
PafString *PafStringAssign(PafString *self, const char *src, size_t len);
#define PafStringCopy _ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignERKS5_
PafString *PafStringCopy(PafString *self, const PafString *src);
#define PafStringSubstring _ZNK3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6substrEjj
PafString *PafStringSubstring(PafString *result, const PafString *src,
			      size_t pos, size_t len);
#define PafStringRfind _ZNK3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE5rfindEPKcjj
size_t PafStringRfind(const PafString *self, const char *str,
		      size_t pos, size_t len);

extern int ScePafStdc_D608246A(void);

static inline __attribute__((always_inline)) void PafStringInitialize(PafString *self)
{
	self->ptr = &PafStringEmpty;
	self->count = 0;
}

static inline __attribute__((always_inline)) void PafStringDestroy(PafString *self)
{
	if (self->ptr != &PafStringEmpty)
		PafDelete(self->ptr);
	self->ptr = (char *)-1;
	self->count = (size_t)-1;
}

static inline __attribute__((always_inline)) void PafWStringInitialize(PafWString *self)
{
	self->ptr = &PafWStringEmpty;
	self->count = 0;
}

static inline __attribute__((always_inline)) void PafWStringDestroy(PafWString *self)
{
	if (self->ptr != &PafWStringEmpty)
		PafDelete(self->ptr);
	self->ptr = (uint16_t *)-1;
	self->count = (size_t)-1;
}

/* The byte-span append overload is inlined at the queue-name call sites. */
static inline __attribute__((always_inline))
void PafStringAppendBytes(PafString *self, const char *src, size_t len)
{
	char *dest = PafNew(self->count + len + 1);

	if (dest) {
		size_t total = self->count + len;

		sce_paf_memcpy(dest, self->ptr, self->count);
		sce_paf_memcpy(dest + self->count, src, len);
		dest[self->count + len] = 0;
		if (self->ptr != &PafStringEmpty)
			PafDelete(self->ptr);
		self->ptr = dest;
		self->count = total;
	} else {
#ifndef PAF_BUILD_2014
		ScePafStdc_D608246A();
#endif
	}
}

#endif
