#ifndef GAIKAI_UTILS_GAIKAI_ERROR_H
#define GAIKAI_UTILS_GAIKAI_ERROR_H

#include <stdarg.h>
#include <stddef.h>

int gk_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int gk_snprintf(char *buf, size_t size, const char *fmt, ...);
int gk_strerror(int errnum, char *buf, size_t size);
int gk_report_error(int fatal, const char *file, int line, const char *func, int err, const char *fmt, ...);

#endif
