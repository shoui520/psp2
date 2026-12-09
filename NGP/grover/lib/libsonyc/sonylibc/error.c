/*
 * error(): the GNU error report, "program: message: reason" on the standard error
 * stream, whole even when the thread is cancelled, then exit() for a status that is not 0.
 */

#include <sys/types.h>

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void error(int, int, const char *, ...);

void
error(int status, int errnum, const char *format, ...)
{
	va_list ap;
	int oldstate = 0;

	__libc_thr_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldstate);
	fflush(stdout);
	flockfile(stderr);
	fprintf(stderr, "%s: ", getprogname());
	va_start(ap, format);
	vfprintf(stderr, format, ap);
	va_end(ap);
	if (errnum != 0)
		fprintf(stderr, ": %s", strerror(errnum));
	putc('\n', stderr);
	fflush(stderr);
	funlockfile(stderr);
	__libc_thr_setcancelstate(oldstate, NULL);
	if (status != 0)
		exit(status);
}
