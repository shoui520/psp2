#ifndef WEBKIT_CONFIG_STDLIB_H
#define WEBKIT_CONFIG_STDLIB_H

#include <include/stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

char *getenv(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* WEBKIT_CONFIG_STDLIB_H */
