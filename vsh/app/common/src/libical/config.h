/*
 * Build configuration for Sony's libical 0.48 (SceLibical / SceLibicalss).
 * Routes standard C library calls to ScePafStdc and the module's local shims
 * while keeping contrib/sce-libical-0.48 pristine.
 */
#ifndef SCE_LIBICAL_CONFIG_H
#define SCE_LIBICAL_CONFIG_H

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>

struct lconv {
	char *decimal_point;
};

#ifdef __cplusplus
extern "C" {
#endif

/* ScePafStdc declarations */
typedef struct sce_paf_FILE {
	int32_t type;
	int32_t fd;
	uint32_t status;
	int32_t unget_char;
	int32_t seek_offset;
	int32_t buff_attr;
	int32_t buff_off;
	int32_t buff_len;
} sce_paf_FILE;

void *sce_paf_malloc(size_t size);
void *sce_paf_calloc(size_t nitems, size_t size);
void *sce_paf_realloc(void *ptr, size_t size);
void sce_paf_free(void *ptr);

void *sce_paf_memcpy(void *dst, const void *src, size_t count);
void *sce_paf_memmove(void *dst, const void *src, size_t count);
void *sce_paf_memset(void *dst, int ch, size_t count);

size_t sce_paf_strlen(const char *str);
int sce_paf_strcmp(const char *left, const char *right);
int sce_paf_strncmp(const char *left, const char *right, size_t num);
int sce_paf_strcasecmp(const char *left, const char *right);
int sce_paf_strncasecmp(const char *left, const char *right, size_t num);
char *sce_paf_strcpy(char *dst, const char *src);
char *sce_paf_strncpy(char *dst, const char *src, size_t num);
char *sce_paf_strncat(char *dst, const char *src, size_t num);
char *sce_paf_strchr(const char *str, int ch);
char *sce_paf_strrchr(const char *str, int ch);
char *sce_paf_strpbrk(const char *str, const char *accept);

int sce_paf_sprintf(char *buffer, const char *format, ...);
int sce_paf_snprintf(char *buffer, size_t size, const char *format, ...);
int sce_paf_printf_dummy(void);

sce_paf_FILE *sce_paf_fopen(const char *filename, const char *mode);
int sce_paf_fclose(sce_paf_FILE *stream);
size_t sce_paf_fread(void *ptr, size_t size, size_t count, sce_paf_FILE *stream);
int sce_paf_fgetc(sce_paf_FILE *stream);
int sce_paf_fseek(sce_paf_FILE *stream, long offset, int origin);
int sce_paf_ferror(sce_paf_FILE *stream);

int sce_paf_abs(int value);
int sce_paf_atoi(const char *str);
double sce_paf_atof(const char *str);
long sce_paf_strtol(const char *str, char **endptr, int base);
void sce_paf_qsort(void *base, size_t nmemb, size_t size,
		   int (*compar)(const void *, const void *));
int sce_paf_look_ctype_table(int ch);
void abort(void);

/* Local libc shims in libical_libc.c */
extern sce_paf_FILE *sce_ical_stderr;
int sce_ical_fprintf(sce_paf_FILE *stream, const char *fmt, ...);
char *sce_ical_strdup(const char *s);
int sce_ical_sscanf(const char *s, const char *fmt, ...);
time_t sce_ical_time(time_t *t);
int *sce_ical_errno(const char *dummy, ...);
int sce_ical_access(const char *path, int mode);
struct lconv *sce_ical_localeconv(void);
char *sce_ical_setlocale(const char *category, const char *locale);

#ifdef __cplusplus
}
#endif

#ifndef SCE_LIBICAL_LIBC_IMPL
#undef FILE
#define FILE		sce_paf_FILE
#undef stderr
#define stderr		sce_ical_stderr

#undef malloc
#define malloc		sce_paf_malloc
#undef calloc
#define calloc		sce_paf_calloc
#undef realloc
#define realloc		sce_paf_realloc
#undef free
#define free		sce_paf_free

#undef memcpy
#define memcpy		sce_paf_memcpy
#undef memmove
#define memmove		sce_paf_memmove
#undef memset
#define memset		sce_paf_memset

#undef strlen
#define strlen		sce_paf_strlen
#undef strcmp
#define strcmp		sce_paf_strcmp
#undef strncmp
#define strncmp		sce_paf_strncmp
#undef strcasecmp
#define strcasecmp	sce_paf_strcasecmp
#undef strncasecmp
#define strncasecmp	sce_paf_strncasecmp
#undef strcpy
#define strcpy		sce_paf_strcpy
#undef strncpy
#define strncpy		sce_paf_strncpy
#undef strncat
#define strncat		sce_paf_strncat
#undef strchr
#define strchr		sce_paf_strchr
#undef strrchr
#define strrchr		sce_paf_strrchr
#undef strpbrk
#define strpbrk		sce_paf_strpbrk

#undef sprintf
#define sprintf		sce_paf_sprintf
#undef snprintf
#define snprintf	sce_paf_snprintf
#undef printf
#define printf(...)	sce_paf_printf_dummy()
#undef fprintf
#define fprintf		sce_ical_fprintf
#undef sscanf
#define sscanf		sce_ical_sscanf

#undef fopen
#define fopen		sce_paf_fopen
#undef fclose
#define fclose		sce_paf_fclose
#undef fread
#define fread		sce_paf_fread
#undef fgetc
#define fgetc		sce_paf_fgetc
#undef getc
#define getc		sce_paf_fgetc
#undef fseek
#define fseek		sce_paf_fseek
#undef ferror
#define ferror		sce_paf_ferror

#undef abs
#define abs		sce_paf_abs
#undef atoi
#define atoi		sce_paf_atoi
#undef atof
#define atof		sce_paf_atof
#undef strtol
#define strtol		sce_paf_strtol
#undef qsort
#define qsort		sce_paf_qsort

#undef strdup
#define strdup		sce_ical_strdup
#undef time
#define time		sce_ical_time
#undef access
#define access		sce_ical_access
#undef localeconv
#define localeconv	sce_ical_localeconv
#undef setlocale
#define setlocale	sce_ical_setlocale
#undef errno
#define errno		(*((int *(*)(void))sce_ical_errno)())

#undef isupper
#define isupper(c)	((sce_paf_look_ctype_table((int)(c)) & 0x01) != 0)
#undef islower
#define islower(c)	((sce_paf_look_ctype_table((int)(c)) & 0x02) != 0)
#undef isalpha
#define isalpha(c)	((sce_paf_look_ctype_table((int)(c)) & 0x03) != 0)
#undef isdigit
#define isdigit(c)	((sce_paf_look_ctype_table((int)(c)) & 0x04) != 0)
#undef isalnum
#define isalnum(c)	((sce_paf_look_ctype_table((int)(c)) & 0x07) != 0)
#undef isspace
#define isspace(c)	((sce_paf_look_ctype_table((int)(c)) & 0x08) != 0)
#undef ispunct
#define ispunct(c)	((sce_paf_look_ctype_table((int)(c)) & 0x10) != 0)
#undef iscntrl
#define iscntrl(c)	((sce_paf_look_ctype_table((int)(c)) & 0x20) != 0)
#undef isxdigit
#define isxdigit(c)	((sce_paf_look_ctype_table((int)(c)) & 0x44) != 0)
#undef isgraph
#define isgraph(c)	((sce_paf_look_ctype_table((int)(c)) & 0x17) != 0)
#undef isprint
#define isprint(c)	((sce_paf_look_ctype_table((int)(c)) & 0x1f) != 0)
#endif

#define HAVE_SNPRINTF		1
#define HAVE_STDINT_H		1
#define HAVE_INTTYPES_H		1
#define HAVE_TIME_H		1
#define HAVE_STRDUP		1
#define PACKAGE_DATA_DIR	""
#define VERSION			"0.48"

#endif
