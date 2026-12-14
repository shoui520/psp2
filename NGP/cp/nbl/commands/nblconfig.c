/*
 * nblconfig.c - nblconfig: show the boot configuration, or set its boot state (-b), kernel
 * (-k) and retry count (-r)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"

int
shell_nblconfig(int argc, char **argv)
{
	int i, boot, kernel, retry, bootstat, select, count;

	boot = 0;
	kernel = 0;
	retry = -1;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-b") == 0) {
			if (++i < argc) {
				if (strcmp(argv[i], "bootdone") == 0) {
					boot = NBLCFG_BOOTDONE;
					continue;
				}
				if (strcmp(argv[i], "booting") == 0) {
					boot = NBLCFG_BOOTING;
					continue;
				}
			}
#line 67
			NBL_ERR("invalid argument -b\n");
			return (-1);
		} else if (strcmp(argv[i], "-k") == 0) {
			if (++i < argc) {
				if (argv[i][0] == 'n') {
					kernel = NBLCFG_NORMAL;
					continue;
				}
				if (argv[i][0] == 'r') {
					kernel = NBLCFG_RECOVERY;
					continue;
				}
			}
#line 81
			NBL_ERR("invalid argument -k\n");
			return (-1);
		} else if (strcmp(argv[i], "-r") == 0) {
			if (++i < argc) {
				retry = strtoul(argv[i], NULL, 0);
				if (retry < 0 || retry > 0xff)
					retry = -1;
				continue;
			}
#line 92
			NBL_ERR("invalid argument -r\n");
			return (-1);
		}
	}
	if (boot != 0)
		nblcfg_set(NBLCFG_BOOT, boot);
	if (kernel != 0)
		nblcfg_set(NBLCFG_KERNEL, kernel);
	if (retry != -1)
		nblcfg_set(NBLCFG_RETRY, retry);

	bootstat = nblcfg_get(NBLCFG_BOOT);
	select = nblcfg_get(NBLCFG_KERNEL);
	count = nblcfg_get(NBLCFG_RETRY);
	printf("NBL boot config:\n");
	printf("    bootstat     : %s\n", bootstat == NBLCFG_BOOTING ? "BOOTING" :
	    bootstat == NBLCFG_BOOTDONE ? "BOOTDONE" : "UNKNOWN");
	printf("    kernel select: %s\n", select == NBLCFG_RECOVERY ? "Recovery" :
	    select == NBLCFG_NORMAL ? "Normal" : "UNKNOWN");
	printf("    retry count  : %d\n", count);
	return (0);
}
