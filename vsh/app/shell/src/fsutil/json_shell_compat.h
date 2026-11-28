/*
 * json_shell_compat.h: inline ScePaf-backed string/number helpers for
 * statically linked libSceJson inside SceShell (matches Sony SceShell calling
 * sce_paf_atof / sce_paf_memcpy / sce_paf_strlen directly).
 */
#ifndef SHELL_FSUTIL_JSON_SHELL_COMPAT_H
#define SHELL_FSUTIL_JSON_SHELL_COMPAT_H

#include <stddef.h>
#include <stdint.h>

extern "C" {
double sce_paf_atof(const char *str);
void *sce_paf_memcpy(void *dst, const void *src, size_t size);
size_t sce_paf_strlen(const char *str);
}

namespace sce {
namespace Json {

int jsonDebugHook(void);

inline __attribute__((always_inline)) double jsonStrtod(const char *str)
{
	return (str != NULL) ? sce_paf_atof(str) : 0.0;
}

inline __attribute__((always_inline)) void *jsonMemcpy(void *dst, const void *src, size_t size)
{
	return sce_paf_memcpy(dst, src, size);
}

inline __attribute__((always_inline)) size_t jsonStrlen(const char *str)
{
	if (str == NULL)
		jsonDebugHook();
	return sce_paf_strlen(str);
}

inline __attribute__((always_inline)) int jsonStrcmp(const char *lhs, const char *rhs)
{
	if (lhs == NULL || rhs == NULL) {
		if (lhs == rhs)
			return 0;
		return (lhs == NULL) ? -1 : 1;
	}
	while (*lhs == *rhs++) {
		if (*lhs++ == '\0')
			return 0;
	}
	return static_cast<unsigned char>(*lhs) - static_cast<unsigned char>(rhs[-1]);
}

inline __attribute__((always_inline)) int jsonStrncmp(const char *lhs, const char *rhs, int limit)
{
	if (lhs == NULL || rhs == NULL) {
		if (lhs == rhs)
			return 0;
		return (lhs == NULL) ? -1 : 1;
	}
	while (limit > 0) {
		if (*lhs != *rhs)
			return static_cast<unsigned char>(*lhs) - static_cast<unsigned char>(*rhs);
		if (*lhs == '\0')
			return 0;
		++lhs;
		++rhs;
		--limit;
	}
	return 0;
}

inline __attribute__((always_inline)) const char *jsonStrchr(const char *str, int ch)
{
	do {
		if (*str == ch)
			return str;
	} while (*str++ != '\0');
	return NULL;
}

inline __attribute__((always_inline)) int jsonCtype(int ch)
{
	if (static_cast<unsigned int>(ch) > 0x7FU)
		return 0;
	if (ch >= '0' && ch <= '9')
		return 0x04 | 0x40;
	if (ch >= 'A' && ch <= 'Z')
		return 0x01 | ((ch <= 'F') ? 0x40 : 0);
	if (ch >= 'a' && ch <= 'z')
		return 0x02 | ((ch <= 'f') ? 0x40 : 0);
	if (ch == ' ' || (ch >= '\t' && ch <= '\r'))
		return 0x08 | ((ch != ' ') ? 0x20 : 0);
	if (ch < 0x20 || ch == 0x7F)
		return 0x20;
	return 0x10;
}

inline __attribute__((always_inline)) int jsonOutOfRange(void)
{
	jsonDebugHook();
#ifdef __SNC__
	__breakpoint(0);
#else
	__asm__ volatile("bkpt #0");
#endif
	return -1;
}

} /* namespace Json */
} /* namespace sce */

#endif /* SHELL_FSUTIL_JSON_SHELL_COMPAT_H */
