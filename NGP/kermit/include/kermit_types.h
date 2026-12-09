#ifndef NGP_KERMIT_TYPES_H
#define NGP_KERMIT_TYPES_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int8_t    SceInt8;
typedef uint8_t   SceUInt8;
typedef int16_t   SceInt16;
typedef uint16_t  SceUInt16;
typedef int32_t   SceInt32;
typedef uint32_t  SceUInt32;
typedef int64_t   SceInt64;
typedef uint64_t  SceUInt64;
typedef int32_t   SceInt;
typedef uint32_t  SceUInt;
typedef int16_t   SceShort16;
typedef uint16_t  SceUShort16;
typedef char      SceChar8;
typedef uint8_t   SceUChar8;
typedef int32_t   SceLong32;
typedef uint32_t  SceULong32;
typedef int64_t   SceLong64;
typedef uint64_t  SceULong64;
typedef float     SceFloat;
typedef float     SceFloat32;
typedef double    SceDouble;
typedef double    SceDouble64;
typedef int32_t   SceBool;
typedef uint32_t  SceSize;
typedef int32_t   SceSSize;
typedef int32_t   SceUID;
typedef int64_t   SceOff;
typedef int32_t   SceMode;
typedef void      SceVoid;
typedef void     *ScePVoid;

typedef uint8_t   u8;
typedef uint16_t  u16;
typedef uint32_t  u32;
typedef uint64_t  u64;
typedef int8_t    s8;
typedef int16_t   s16;
typedef int32_t   s32;
typedef int64_t   s64;

#define SCE_OK    0
#define SCE_TRUE  1
#define SCE_FALSE 0
#ifndef SCE_NULL
#ifdef __cplusplus
#define SCE_NULL  0
#else
#define SCE_NULL  ((void *)0)
#endif
#endif

typedef struct SceFVector2 {
	float x;
	float y;
} SceFVector2;

typedef struct SceFVector3 {
	float x;
	float y;
	float z;
} SceFVector3;

typedef struct SceFVector4 {
	float x;
	float y;
	float z;
	float w;
} SceFVector4;

typedef struct SceFQuaternion {
	float x;
	float y;
	float z;
	float w;
} SceFQuaternion;

typedef struct SceFMatrix4 {
	SceFVector4 x;
	SceFVector4 y;
	SceFVector4 z;
	SceFVector4 w;
} SceFMatrix4;

/* SceLibc / SceLibm dynamic imports used by factTest */
void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void *realloc(void *ptr, size_t size);
void  free(void *ptr);
void *memalign(size_t align, size_t size);
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int   memcmp(const void *a, const void *b, size_t n);
void *memchr(const void *s, int c, size_t n);

size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strcpy(char *dst, const char *src);
char  *strncpy(char *dst, const char *src, size_t n);
char  *strcat(char *dst, const char *src);
char  *strncat(char *dst, const char *src, size_t n);
char  *strchr(const char *s, int c);
char  *strrchr(const char *s, int c);
char  *strstr(const char *haystack, const char *needle);
char  *strtok(char *s, const char *delim);
char  *strtok_r(char *s, const char *delim, char **saveptr);
long   strtol(const char *nptr, char **endptr, int base);
unsigned long strtoul(const char *nptr, char **endptr, int base);
unsigned long _Stoul(const char *nptr, char **endptr, int base);
double strtod(const char *nptr, char **endptr);
int    atoi(const char *s);
double atof(const char *s);
int    abs(int x);
void   qsort(void *base, size_t nmemb, size_t size, int (*cmp)(const void *, const void *));
int    rand(void);
void   srand(unsigned int seed);

int printf(const char *fmt, ...);
int sceClibPrintf(const char *fmt, ...);
int sprintf(char *buf, const char *fmt, ...);
int snprintf(char *buf, size_t size, const char *fmt, ...);
int vsprintf(char *buf, const char *fmt, va_list ap);
int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int sscanf(const char *s, const char *fmt, ...);
int puts(const char *s);
int putchar(int c);
int fputs(const char *s, void *stream);
size_t fwrite(const void *ptr, size_t size, size_t nmemb, void *stream);
void exit(int status);
void abort(void);
int __cxa_atexit(void (*func)(void *), void *arg, void *dso);
int __at_quick_exit(void (*func)(void *), void *arg, void *dso);
void __cxa_set_dso_handle_main(void *dso);
int _sceLdTlsRegisterModuleInfo(void *dso, void *tls, int flags);
void __sce_aeabi_idiv0(void);
void __sce_aeabi_ldiv0(void);

float  sinf(float x);
float  cosf(float x);
float  tanf(float x);
float  asinf(float x);
float  acosf(float x);
float  atanf(float x);
float  atan2f(float y, float x);
float  sqrtf(float x);
float  fabsf(float x);
float  floorf(float x);
float  ceilf(float x);
float  powf(float x, float y);
float  log10f(float x);
double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);
double sqrt(double x);
double fabs(double x);
double floor(double x);
double ceil(double x);
double pow(double x, double y);
double log10(double x);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_TYPES_H */
