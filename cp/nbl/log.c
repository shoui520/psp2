/*
 * log.c - NBL's messages to the SDM log
 *
 * A message is printed on the console as well, and goes to the log without its last
 * newline.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <machine/stdarg.h>

#include "stand.h"
#include "sdmlog.h"
#include "nbl.h"

#define NBL_SDMLOG_MSG_MAX	1024	/* a message to the SDM log, printed */

int
nbl_sdmlog_open(void)
{

	return (sdmlog_open());
}

int
nbl_sdmlog_add_async(const char *fmt, ...)
{
	char msg[NBL_SDMLOG_MSG_MAX];
	va_list ap;
	int len;

	va_start(ap, fmt);
	len = vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	printf(msg);
	if (msg[len - 1] == '\n')
		msg[len - 1] = '\0';
	return (sdmlog_add_async(msg));
}

int
nbl_sdmlog_add_intr(const char *fmt, ...)
{
	char msg[NBL_SDMLOG_MSG_MAX];
	va_list ap;
	int len;

	va_start(ap, fmt);
	len = vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	printf(msg);
	if (msg[len - 1] == '\n')
		msg[len - 1] = '\0';
	return (sdmlog_add_intr(msg));
}

int
nbl_sdmlog_sync(void)
{

	return (sdmlog_sync());
}
