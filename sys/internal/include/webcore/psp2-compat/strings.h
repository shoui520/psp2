#ifndef PSP2_COMPAT_STRINGS_H
#define PSP2_COMPAT_STRINGS_H

#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

int strcasecmp(const char *lhs, const char *rhs);
int strncasecmp(const char *lhs, const char *rhs, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_STRINGS_H */
