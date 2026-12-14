/*
 * time.c - time: run a command and show how long it took
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"
#include "nbl_mach.h"

int
shell_time(int argc, char **argv)
{
	struct cmd *c;
	int start, elapsed, ret, i;

	if (argc < 2) {
#line 41
		NBL_ERR("invalid argument\n");
		return (-1);
	}
	argc--;
	for (i = 0; i < argc; i++)
		argv[i] = argv[i + 1];

	c = cmd_lookup(argv[0]);
	if (c == NULL) {
#line 51
		NBL_ERR("Unknown command <%s>\n", argv[0]);
		return (-2);
	}
	start = get_msec();
	ret = (*c->c_handler)(argc, argv);
	elapsed = get_msec() - start;

	printf("\nElapsed time: (%s", argv[0]);
	for (i = 1; i < argc; i++)
		printf(" %s", argv[i]);
	printf(")\n");
	printf("%7u.%03u sec\n", elapsed / 1000, elapsed % 1000);
	return (ret);
}
