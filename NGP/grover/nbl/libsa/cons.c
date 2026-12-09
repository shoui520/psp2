#include "stand.h"

#define	CONS_BUFSIZE	4096	/* the output kept until the console is up */
#define	LOG_LINESIZE	512	/* a line written to the log file */

static int conswrapped;		/* consbuf[] filled up at least once */
static char consbuf[CONS_BUFSIZE];

static int logfd = -1;
static char *consp = consbuf;
static int consbuffering = 1;
static char *lineend = consbuf;	/* the furthest a line written to the log reached */
static char *const consend;	/* the end of consbuf[] */

/*
 * Whether the output goes to the console, not to consbuf[].
 */
int
cons_direct(void)
{
	return (!consbuffering);
}

int
log_close(void)
{
	int error = 0;

	if (logfd >= 0) {
		error = close(logfd);
		logfd = -1;
	}
	return (error);
}

/*
 * Copy the console's output to `path' from now on.
 */
int
log_open(const char *path)
{
	int error;

	if (logfd >= 0) {
		error = close(logfd);
		logfd = -1;
		if (error)
			return (error);
	}
	logfd = open(path, F_WRITE);
	return (logfd < 0 ? -1 : 0);
}

/*
 * Print what consbuf[] kept, the oldest first.
 */
void
cons_flush(void)
{
	char *p;

	if (conswrapped)
		for (p = consp; p < consend; p++)
			cnputc(*p);
	for (p = consbuf; p < consp; p++)
		cnputc(*p);
	consp = consbuf;
	conswrapped = 0;
}

int
ischar(void)
{
	return (cnischar());
}

int
getchar(void)
{
	return (cngetc());
}

void
putchar(int c)
{
	char *p;
	int fd;

	if (consbuffering) {
		*consp++ = c;
		if (consp >= consend) {
			consp = consbuf;
			conswrapped = 1;
		}
		return;
	}

	cnputc(c);
	fd = logfd;
	if (fd < 0)
		return;
	if (c == '\b') {
		if (consp == consbuf)
			return;
		if (lineend < consp)
			lineend = consp;
		consp--;
		return;
	}
	if (c == '\n') {
		p = consp;
		if (p < lineend)
			p = lineend;
		*p++ = c;
		consp = p;
	} else {
		p = consp;
		*p++ = c;
		consp = p;
		if (p != consbuf + LOG_LINESIZE)
			return;
	}
	write(fd, consbuf, p - consbuf);
	lineend = consbuf;
	consp = consbuf;
}

/*
 * Send the output to the console from now on.
 */
void
cons_release(void)
{
	consbuffering = 0;
	putchar('\n');
}

static char *const consend = consbuf + sizeof(consbuf);
