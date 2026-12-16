#include "GaikaiError.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gk_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
	return vsnprintf(buf, size, fmt, ap);
}

int gk_snprintf(char *buf, size_t size, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vsnprintf(buf, size, fmt, ap);
	va_end(ap);
	return ret;
}

int gk_strerror(int errnum, char *buf, size_t size)
{
	const char *msg = strerror(errnum);
	strncpy(buf, msg, size);
	buf[size - 1] = '\0';
	return 0;
}

void gk_handle_fatal(int fatal)
{
	if (fatal == 1)
		abort();
}

void gk_vreport_error(const char *file, int line, const char *func, const char *fmt, va_list ap)
{
	char msg[512];
	gk_vsnprintf(msg, sizeof(msg), fmt, ap);
	fprintf(stderr, "ERROR: %s:%d (%s) - %s\n", file, line, func, msg);
	fflush(stderr);
}

int gk_report_error_msg(int fatal, const char *file, int line, const char *func, const char *fmt, ...)
{
	if (fmt != NULL) {
		char msg[512];
		va_list ap;
		va_start(ap, fmt);
		gk_vsnprintf(msg, sizeof(msg), fmt, ap);
		va_end(ap);
		fprintf(stderr, "ERROR: %s:%d (%s) - %s\n", file, line, func, msg);
		fflush(stderr);
	}
	if (fatal == 1)
		abort();
	return 0;
}

void gk_vreport_error_errno(const char *file, int line, const char *func, int err, const char *fmt, va_list ap)
{
	char errbuf[128];
	char msg[512];
	gk_vsnprintf(msg, sizeof(msg), fmt, ap);
	errbuf[0] = '\0';
	memset(errbuf + 1, 0, sizeof(errbuf) - 1);
	gk_strerror(err, errbuf, sizeof(errbuf));
	fprintf(stderr, "ERROR: %s:%d (%s) - %s - %s (%d)\n", file, line, func, msg, errbuf, err);
	fflush(stderr);
}

int gk_report_error(int fatal, const char *file, int line, const char *func, int err, const char *fmt, ...)
{
	if (fmt != NULL) {
		char msg[512];
		char errbuf[128];
		va_list ap;

		va_start(ap, fmt);
		gk_vsnprintf(msg, sizeof(msg), fmt, ap);
		va_end(ap);

		errbuf[0] = '\0';
		memset(errbuf + 1, 0, sizeof(errbuf) - 1);
		gk_strerror(err, errbuf, sizeof(errbuf));
		fprintf(stderr, "ERROR: %s:%d (%s) - %s - %s (%d)\n", file, line, func, msg, errbuf, err);
		fflush(stderr);
	}
	if (fatal == 1) {
		abort();
	}
	return 0;
}

void gk_print_error(const char *file, int line, const char *func, const char *fmt, ...)
{
	char msg[512];
	va_list ap;
	va_start(ap, fmt);
	gk_vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	fprintf(stderr, "ERROR: %s:%d (%s) - %s\n", file, line, func, msg);
	fflush(stderr);
}

void gk_assert_fail(const char *file, int line, const char *func, const char *expr)
{
	gk_print_error(file, line, func, "Assertion failed (%s)", expr);
	abort();
}
