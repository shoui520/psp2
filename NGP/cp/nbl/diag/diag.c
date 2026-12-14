/*
 * diag.c - diag: run one of the hardware tests and settings of diagtab[]
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "diag.h"

static struct cmd diagtab[] = {
	{ "memtest", diag_memtest_cmd,
	    "[-b <address>] [-l <length>] [-s <speedup>] [-v] [-V]", "Memory test", NULL },
	{ "memtestf", diag_memtestf_cmd,
	    "[-b <address>] [-l <length>] [-a] [-s] [-i] [-v]", "Fast SDRAM Test", NULL },
	{ "ethaddr", diag_ethaddr_cmd,
	    "[-i <interface>] [<ethernet_address>]", "Set ethernet MAC address", NULL },
	{ "ether", diag_ether_cmd, "[-i <interface>]", "Ethernet diag", NULL },
	{ "mii", diag_mii_cmd, "[-i <interface>] [-R] [-v] [<address>]", "MII diag", NULL },
	{ "mmc", diag_mmc_cmd, "<command> <device>", "MMC diag", NULL }
};
#define	NDIAGS	(sizeof(diagtab) / sizeof(diagtab[0]))

int
shell_diag(int argc, char **argv)
{
	struct cmd *c;

	if (argc < 2) {
		printf("usage: diag <command> [arg...]\n");
		for (c = diagtab; c != &diagtab[NDIAGS]; c++) {
			printf("  diag %s %s\n", c->c_name, c->c_usage);
			printf("      %s\n", c->c_help);
		}
		return (1);
	}
	for (c = diagtab; c != &diagtab[NDIAGS]; c++) {
		if (strcmp(argv[1], c->c_name) == 0)
			return ((*c->c_handler)(argc - 1, argv + 1));
	}
#line 406
	NBL_ERR("Unknown command <%s>\n", argv[1]);
	return (2);
}
