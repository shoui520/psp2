/*
 * echo.c - echo: write the arguments, separated by spaces, with a newline unless -n
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *echo_examples[] = {
	"echo foo",
	"echo -n bar",
	NULL
};

int
shell_echo(int argc, char **argv)
{
	char line[256];
	int newline, i;

	if (argc == 2 && strcmp(argv[1], "-h") == 0) {
		printf("usage: echo [ -n | -h ] ...\n");
		return (0);
	}
	newline = 1;
	i = 1;
	if (argc > 1 && strcmp(argv[1], "-n") == 0) {
		newline = 0;
		i = 2;
	}
	line[0] = '\0';
	for (; i < argc; i++) {
		strcat(line, argv[i]);
		if (i != argc - 1)
			strcat(line, " ");
	}
	if (newline == 1)
		strcat(line, "\n");
	printf(line);
	return (0);
}
