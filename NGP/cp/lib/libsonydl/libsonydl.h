/*
 * libsonydl: what the library's files share, and the dynamic linker's entries behind
 * <dlfcn.h>'s functions (sonyld).
 */

#ifndef _LIBSONYDL_H_
#define _LIBSONYDL_H_

#include <dlfcn.h>

#include "reentrant.h"

/* the dynamic linker's own functions; __dlsym() takes its caller's caller */
void *__dlopen(const char *, int);
int __dlclose(void *);
void *__dlsym(void *, const char *, void *);
int __dladdr(const void *, Dl_info *);
/* the text of the dynamic linker's last error, NULL after a call that had none */
const char *rtld_dlerror(void);

extern mutex_t __dl_mutex;

char *__dlerror(void);
void _dlerror_record(const char *);

#endif /* !_LIBSONYDL_H_ */
