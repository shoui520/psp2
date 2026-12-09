/*
 * boot.c - boot: load an image and execute it
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

const char *boot_examples[] = {
	"boot net:tftp:sample.srec",
	NULL
};

int
shell_boot(int argc, char **argv)
{

	if (argc <= 1 || shell_load(argc, argv) != 0)
		return (-1);
	return (exec_linux());
}
