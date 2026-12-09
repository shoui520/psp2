/*
 * load.c - load: load an S-record, raw binary or ELF image
 */
#include <sys/types.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "cmd.h"

const char *load_examples[] = {
	NULL
};

int
shell_load(int argc, char **argv)
{
	int i;

	if (argc <= 1)
		return (-1);
	i = get_boot_option(&argc, argv);
	if (i >= argc)
		return (-1);
	return (load(argv[i], load_type, marks));
}
