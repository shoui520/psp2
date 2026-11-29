/*
 * log.c - log: copy the console to a file, or stop (off)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *log_examples[] = {
	"log net:syslog:user.notice",
	"log off",
	NULL
};

int
shell_log(int argc, char **argv)
{
	if (argc != 2) {
		printf("usage: log [ PATH | off ]\n");
		return (-1);
	}
	if (strcmp(argv[1], "off") == 0)
		return (log_close());
	return (log_open(argv[1]));
}
