/*
 * go.c - go: run a NUP, a program loaded into memory (by "load", or by go -f)
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "nbl_mach.h"
#include "cmd.h"
#include "nbl.h"

#define GO_FILE_ARGS	2	/* "-f <file>" */

/* call the loaded program's entry point with the arguments */
int
exec_nup(int argc, char **argv)
{
	int (*nup) __P((int, char **));

	if (!exec_enabled())
		return (-1);
	if (marks[MARK_ENTRY] == (u_long)-1)
		marks[MARK_ENTRY] = nbl_mach.ram_start;
	nup = (int (*) __P((int, char **)))marks[MARK_ENTRY];
	if (nup == (int (*) __P((int, char **)))-1) {
#line 77
		NBL_ERR("NUP entry point is invalid.\n");
		return (-1);
	}
	printf("nup = %p\n", nup);
	dcache_wbinv_range(marks[MARK_START], marks[MARK_END] - marks[MARK_START]);
	icache_sync_range(marks[MARK_START], marks[MARK_END] - marks[MARK_START]);
	return (nup(argc, argv));
}

int
shell_go(int argc, char **argv)
{
	char comment[24];
	char *save[MAXARGS];
	int ret, i;

	if (argc > 2 && strcmp(argv[1], "-f") == 0) {
		snprintf(comment, sizeof(comment), "NBL: go %s", basename(argv[2]));
		boot_time_add(comment);
		ret = load(argv[2], 0, marks);
		if (ret < 0)
			return (ret);
		/*
		 * The program's arguments are the rest: "-f <file>" moves to the end, which
		 * keeps every argument buffer in argv.
		 */
		for (i = 0; i < GO_FILE_ARGS; i++)
			save[i] = argv[i];
		for (i = GO_FILE_ARGS; i < MAXARGS; i++)
			argv[i - GO_FILE_ARGS] = argv[i];
		for (i = 0; i < GO_FILE_ARGS; i++)
			argv[MAXARGS - GO_FILE_ARGS + i] = save[i];
		argc -= GO_FILE_ARGS;
	}
	boot_time_add("NBL: exec_nup() start");
	ret = exec_nup(argc, argv);
	boot_time_add("NBL: exec_nup() end");
	return (ret);
}

int
shell_halt(int argc, char **argv)
{
	nbl_halt();
}
