/*
 * cat.c - cat: show a file (one file: no concatenation)
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

const char *cat_examples[] = {
	"cat null:proc:dev",
	"cat null:proc:fs",
	NULL
};

int
shell_cat(int argc, char **argv)
{
	char buf[512];
	int fd, len, i;

	if (argc <= 1)
		return (-1);
	fd = open(argv[1], F_READ | F_NOINFLATE);
	if (fd < 0)
		return (-1);
	while ((len = read(fd, buf, sizeof(buf))) > 0)
		for (i = 0; i < len; i++)
			putchar(buf[i]);
	close(fd);
	return (0);
}
