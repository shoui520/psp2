/*
 * save.c - save: save a memory image to a file
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

#define	SAVE_BUFSIZE	512	/* the bytes written at a time; the default length */

const char *save_examples[] = {
	"save -b 0x0 -l 0x200 net:tftp:/memdump",
	NULL
};

int
shell_save(int argc, char **argv)
{
	char buf[SAVE_BUFSIZE];
	int fd, error, i;
	char *base;
	u_long len, n;

	if (argc != 6) {
		printf("usage: save -b <address> -l <size> <file>\n");
		return (-1);
	}
	base = (char *)-1;
	len = SAVE_BUFSIZE;
	for (i = 1; i <= 4; i++) {
		if (strcmp("-b", argv[i]) == 0 && ++i <= 4)
			base = (char *)strtoul(argv[i], NULL, 0);
		else if (strcmp("-l", argv[i]) == 0 && ++i <= 4)
			len = strtoul(argv[i], NULL, 0);
	}
	if (base == (char *)-1)
		return (-1);

	printf("save: base=%p, len=0x%x\n", base, len);
	fd = open(argv[5], F_WRITE);
	if (fd < 0) {
#line 60
		NBL_ERR("open() failed: errno = %d\n", errno);
		return (-1);
	}
	error = 0;
	for (; len != 0; base += n, len -= n) {
		n = len < SAVE_BUFSIZE ? len : SAVE_BUFSIZE;
		bcopy(base, buf, n);
		if (write(fd, buf, n) < 0) {
#line 68
			NBL_ERR("write() failed: errno = %d\n", errno);
			error = -1;
			break;
		}
	}
	close(fd);
	return (error);
}
