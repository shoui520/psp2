/*
 * repeat.c - repeat: run a command count times (0: until ^C), -i: waiting interval seconds
 * (and taking ^C) before each run after the first
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "cmd.h"

#define	CTRL_C		0x03

int
shell_repeat(int argc, char **argv)
{
	static char line[256];
	char *p;
	int i, n, count, interval, wait, ret;

	count = -1;
	interval = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-c") == 0) {
			if (i + 1 < argc) {
				count = atoi(argv[++i]);
				continue;
			}
#line 44
			NBL_ERR("invalid argument -c\n");
			return (-1);
		} else if (strcmp(argv[i], "-i") == 0) {
			if (i + 1 < argc) {
				interval = atoi(argv[++i]);
				continue;
			}
#line 51
			NBL_ERR("invalid argument -i\n");
			return (-1);
		} else
			break;
	}
	if (count == -1) {
#line 59
		NBL_ERR("count is not specified\n");
		return (-1);
	}

	/* the command line, from its words */
	line[0] = '\0';
	p = line;
	for (n = 0; n < argc - i; n++) {
		if (n > 0)
			*p++ = ' ';
		strcpy(p, argv[i + n]);
		p += strlen(argv[i + n]);
	}
	*p = '\0';

	wait = interval * 1000;
	for (n = 0; ; ) {
		if (n != 0) {
			if (interval != 0) {
				printf("\n-- enter ^C to abort(Timeout %dsec): ", interval);
				for (i = 0; i < wait; i++) {
					udelay(1000);
					if (ischar() == CTRL_C) {
						printf("** Aborted **\n");
						return (-1);
					}
				}
				printf("\n");
			} else if (ischar() == CTRL_C) {
				printf("** Aborted **\n");
				return (-1);
			}
		}
		printf("\n[%d: %s]\n", n, line);
		ret = cmd_exec(line);
		if (ret != 0)
			return (ret);
		n++;
		if (count == 0)
			continue;	/* until ^C */
		if (n >= count)
			break;
	}
	return (0);
}
