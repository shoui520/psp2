/*
 * nsh.c - nsh: run the commands of a file, a line at a time ('#' to the end of a line is
 * a comment); -i: go on after a command fails
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *nsh_examples[] = {
	"nsh FILE",
	NULL
};

#define	NSH_BUFSIZE	512	/* the file is read this much at a time */
#define	NSH_LINESIZE	256

/* append src to dst, of size bytes in all */
static void
nsh_strcat(char *dst, const char *src, size_t size)
{
	size_t len;
	char *p;

	len = strlen(dst);
	if (size == 0 || len >= size - 1)
		return;
	p = dst + len;
	do {
		if (*src == '\0')
			break;
		*p++ = *src++;
	} while (++len < size - 1);
	*p = '\0';
}

int
nsh(char *file, int ignore)
{
	char buf[NSH_BUFSIZE + 1];
	char line[NSH_LINESIZE];
	int64_t offset;
	char *start;
	size_t n, i;
	int fd, comment, lineno, error, ret;

	comment = 0;
	offset = 0;
	ret = 0;
	lineno = 1;
	line[0] = '\0';
	for (;;) {
		fd = open(file, F_READ | F_NOINFLATE);
		if (fd < 0) {
#line 80
			NBL_ERR("open(\"%s\") failed: %d : errno = %d\n", file, fd, errno);
			return (-1);
		}
		lseek(fd, offset, SEEK_SET);
		n = read(fd, buf, NSH_BUFSIZE);
		error = close(fd);
		if (error != 0) {
#line 88
			NBL_ERR("close(\"%s\") failed: %d : errno = %d\n", file, fd, errno);
			return (error);
		}
		buf[n] = '\0';
		/* a comment the last read ended in goes on to the first newline */
		if (comment == 1 && buf[0] != '\n')
			buf[0] = '#';

		start = buf;
		for (i = 0; i < n; i++) {
			if (buf[i] == '#') {
				buf[i] = '\0';
				comment = 1;
			} else if (buf[i] == '\n') {
				buf[i] = '\0';
				nsh_strcat(line, start, sizeof(line));
				if (line[0] != '\0') {
					ret = cmd_exec(line);
					if (ret != 0) {
#line 114
						NBL_ERR("%s(%d) command \"%s\" failed: "
						    "%d, errno = %d\n", file, lineno,
						    line, ret, errno);
						if (ignore == 0)
							return (ret);
					}
				}
				comment = 0;
				start = &buf[i + 1];
				lineno++;
				line[0] = '\0';
			}
		}
		nsh_strcat(line, start, sizeof(line));
		if (n < NSH_BUFSIZE)
			break;
		offset += NSH_BUFSIZE;
	}
	if (line[0] == '\0')
		return (ret);
	error = cmd_exec(line);
	if (error != 0) {
#line 137
		NBL_ERR("%s(%d) command \"%s\" failed: %d, errno = %d\n", file, lineno, line,
		    error, errno);
	}
	return (error);
}

int
shell_nsh(int argc, char **argv)
{
	char file[256];
	int ignore;

	if (argc == 2) {
		strcpy(file, argv[1]);
		ignore = 0;
	} else if (argc == 3 && strcmp(argv[1], "-i") == 0) {
		strcpy(file, argv[2]);
		ignore = 1;
	} else {
		printf("usage: nsh [-i] FILE\n");
		return (-1);
	}
	return (nsh(file, ignore));
}
