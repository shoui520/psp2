/*
 * ln.c - ln: make a link
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

const char *ln_examples[] = {
	"ln name1 name2",
	NULL
};

int
shell_ln(int argc, char **argv)
{
	int ret;

	if (argc != 3) {
		printf("usage: ln name1 name2\n");
		return (-1);
	}
	ret = link(argv[1], argv[2]);
	if (ret < 0) {
#line 45
		NBL_ERR("link() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
