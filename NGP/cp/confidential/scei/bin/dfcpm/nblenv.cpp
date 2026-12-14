/*
 * The boot loader's variables.
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "nblenv.h"
#include "os.h"

/*
 * A program run to its end, what it prints kept without its last new line: the status
 * it ends with. The arguments are taken apart in place.
 */
int
nblenv_exec(char *program, char *arguments, char *output, int size, int *length)
{
	int status;
	int argc;
	char **argv;
	int fds[2];
	pid_t pid;
	ssize_t count;
	int fd;

	pipe(fds);
	pid = fork();
	if (pid == 0) {
		os_split_arguments(&argc, &argv, arguments, program);
		close(fds[0]);
		dup2(fds[1], STDOUT_FILENO);
		close(fds[1]);
		fd = open("/dev/null", O_RDWR);
		dup2(fd, STDERR_FILENO);
		close(fd);
		if (execvp(argv[0], argv) < 0)
			exit(1);
	} else {
		close(fds[1]);
	}
	if (output != NULL && length != NULL) {
		count = 0;
		*length = 0;
		do {
			*length += count;
			count = read(fds[0], output + count, size - count);
		} while (count > 0);
		output[*length] = '\0';
		if (*length > 0 && output[*length - 1] == '\n')
			output[*length - 1] = '\0';
	}
	waitpid(pid, &status, 0);
	close(fds[0]);
	return status;
}

/* a variable set, or with no value removed */
int
nblenv_set(const char *name, const char *value)
{
	int length = 0;
	char line[NBLENV_LINE_SIZE];
	char output[NBLENV_LINE_SIZE];

	if (value != NULL)
		snprintf(line, sizeof(line), "set %s %s", name, value);
	else
		snprintf(line, sizeof(line), "set %s", name);
	if (nblenv_exec(NBLENV_PROGRAM, line, output, sizeof(output), &length) < 0)
		return -1;
	return 0;
}

/*
 * A variable's value, as much of it as fits (it is not ended): what nblenv printed in
 * all, "name=value", is counted. Without a place for it, 1 when the variable has a value.
 */
int
nblenv_get(const char *name, char *value, int size)
{
	int length = 0;
	char line[NBLENV_LINE_SIZE];
	char output[NBLENV_LINE_SIZE];
	int name_length = strlen(name);

	if (name_length <= 0)
		return -1;
	snprintf(line, sizeof(line), "get %s", name);
	if (nblenv_exec(NBLENV_PROGRAM, line, output, sizeof(output), &length) < 0)
		return -1;
	if (value == NULL) {
		if (name_length + 2 > length)
			return -1;
		return 1;
	}
	if (length > size)
		length = size;
	if (name_length + 2 > length)
		return -1;
	memcpy(value, &output[name_length + 1], length - name_length - 1);
	return length;
}

/* a variable's value read as a hexadecimal number: -1 without the variable */
int
nblenv_get_hex(const char *name)
{
	char text[NBLENV_LINE_SIZE];
	const char *digit;
	int value;

	if (nblenv_get(name, text, sizeof(text)) < 0)
		return -1;
	value = 0;
	for (digit = text; *digit != '\0'; digit++) {
		if ((unsigned int)*digit - '0' <= 9)
			value = value * 16 + *digit - '0';
		else if ((unsigned int)*digit - 'a' <= 5)
			value = value * 16 + *digit - 'a' + 10;
		else
			break;
	}
	return value;
}

/* a variable set to a number, eight hexadecimal digits */
int
nblenv_set_hex(const char *name, unsigned int value)
{
	char text[NBLENV_LINE_SIZE];

	snprintf(text, sizeof(text), "%08x", value);
	return nblenv_set(name, text);
}
