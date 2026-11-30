/*
 * nblconfig.c - nblconfig: set NBL's boot state to BOOT_DONE, choose the kernel NBL boots,
 * or show the boot config
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nblconfig.h"

static void
usage(void)
{
	printf("nblconfig %s\n", nblconfig_version);
	printf("usage: nblconfig\n");
	printf("  -bootdone             set boot state to BOOT_DONE\n");
	printf("  -ksel name            set kernel select to value('normal' or 'recovery')\n");
	printf("  -show                 show NBL Boot Config\n");
}

int
main(int argc, char **argv)
{
	struct nblconfig info;
	int ksel;

	if (argc == 1) {
		usage();
		exit(1);
	}
	if (argc == 2 && strncmp(argv[1], "-bootdone", 9) == 0) {
		if (nblconfig_bootdone() != 0) {
			fprintf(stderr, "-bootdone error\n");
			exit(2);
		}
	} else if (argc == 3 && strncmp(argv[1], "-ksel", 5) == 0) {
		if (strncmp(argv[2], "normal", 4) == 0)
			ksel = NBLCONFIG_KSEL_NORMAL;
		else if (strncmp(argv[2], "recovery", 4) == 0)
			ksel = NBLCONFIG_KSEL_RECOVERY;
		else {
			fprintf(stderr, "-ksel %s is invalid\n", argv[2]);
			exit(3);
		}
		if (nblconfig_ksel(ksel) != 0) {
			fprintf(stderr, "-ksel %s is invalid\n", argv[2]);
			exit(3);
		}
	} else if (strncmp(argv[1], "-show", 5) == 0) {
		if (nblconfig_show(&info) != 0) {
			fprintf(stderr, "-show error\n");
			exit(5);
		}
		printf("NBL boot config:\n");
		printf("    bootstat     : %s\n",
		       info.bootstat == NBLCONFIG_BOOTSTAT_BOOTING ? "BOOTING" :
		       info.bootstat == NBLCONFIG_BOOTSTAT_BOOTDONE ? "BOOTDONE" : "UNKNOWN");
		printf("    kernel select: %s\n",
		       info.ksel == NBLCONFIG_KSEL_RECOVERY ? "Recovery" :
		       info.ksel == NBLCONFIG_KSEL_NORMAL ? "Normal" : "UNKNOWN");
		printf("    retry count  : %d\n", info.retry_count);
	} else {
		usage();
		exit(1);
	}
	exit(0);
}

const char *const nblconfig_version = "2.0";
