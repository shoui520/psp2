/*
 * Local C library shims for Sony's libical and libicalss PRXs.
 * Sony routes missing standard C functions (fprintf, sscanf, time, errno,
 * getenv, localeconv, setlocale) through sce_paf_printf_dummy, and provides
 * strdup over sce_paf_malloc / sce_paf_strcpy.
 */
#define SCE_LIBICAL_LIBC_IMPL 1
#include "config.h"

sce_paf_FILE *sce_ical_stderr;

int sce_ical_fprintf(sce_paf_FILE *stream, const char *fmt, ...)
{
	(void)stream;
	(void)fmt;
	return sce_paf_printf_dummy();
}

char *sce_ical_strdup(const char *s)
{
	size_t len = sce_paf_strlen(s);
	char *dup = (char *)sce_paf_malloc(len + 1);
	if (dup != NULL)
		sce_paf_strcpy(dup, s);
	return dup;
}

int sce_ical_sscanf(const char *s, const char *fmt, ...)
{
	(void)s;
	(void)fmt;
	sce_paf_printf_dummy();
	return 0;
}

time_t sce_ical_time(time_t *t)
{
	(void)t;
	sce_paf_printf_dummy();
	return 0;
}

int *sce_ical_errno(const char *dummy, ...)
{
	(void)dummy;
	return (int *)sce_paf_printf_dummy();
}

int sce_ical_access(const char *path, int mode)
{
	(void)path;
	(void)mode;
	sce_paf_printf_dummy();
	return 0;
}

struct lconv *sce_ical_localeconv(void)
{
	return (struct lconv *)sce_paf_printf_dummy();
}

char *sce_ical_setlocale(const char *category, const char *locale)
{
	(void)category;
	(void)locale;
	return (char *)sce_paf_printf_dummy();
}
