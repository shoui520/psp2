#ifndef GAIKAI_UTILS_GAIKAI_ERROR_H
#define GAIKAI_UTILS_GAIKAI_ERROR_H

#include <stdarg.h>
#include <stddef.h>

int gk_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int gk_snprintf(char *buf, size_t size, const char *fmt, ...);
int gk_strerror(int errnum, char *buf, size_t size);
void gk_handle_fatal(int fatal);
void gk_vreport_error(const char *file, int line, const char *func, const char *fmt, va_list ap);
int gk_report_error_msg(int fatal, const char *file, int line, const char *func, const char *fmt, ...);
void gk_vreport_error_errno(const char *file, int line, const char *func, int err, const char *fmt, va_list ap);
int gk_report_error(int fatal, const char *file, int line, const char *func, int err, const char *fmt, ...);
void gk_print_error(const char *file, int line, const char *func, const char *fmt, ...);
void gk_assert_fail(const char *file, int line, const char *func, const char *expr);

#endif
