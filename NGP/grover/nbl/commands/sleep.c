/*
 * sleep.c - sleep: wait some seconds, or until ^C
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "nbl_mach.h"

#define	SLEEP_MAX	60	/* seconds */
#define	CTRL_C		0x03
#define	SLEEP_USAGE	"Usage: sleep [-v] <time>\n"

int
shell_sleep(int argc, char **argv)
{
	char *p;
	int verbose, sec, i;

	verbose = 0;
	while (--argc > 0) {
		p = *++argv;
		if (*p != '-')
			break;
		while (*++p != '\0') {
			if (*p >= '0' && *p <= '9')
				break;
			if (*p != 'v') {
#line 59
				NBL_ERR("Unknown option: %c\n", *p);
				printf(SLEEP_USAGE);
				return (-1);
			}
			verbose = 1;
		}
		if (*p != '\0')
			break;
	}
	if (argc != 1) {
		printf(SLEEP_USAGE);
		return (-1);
	}

	sec = atoi(argv[0]);
	if (sec <= 0) {
#line 73
		NBL_ERR("Invalid parameter: %s\n", argv[0]);
		printf(SLEEP_USAGE);
		return (-1);
	}
	if (sec > SLEEP_MAX) {
#line 77
		NBL_ERR("Too long sleep time (Max. %d): %d\n", SLEEP_MAX, sec);
		return (-1);
	}

	printf("Waiting %d seconds (Enter ^C to abort) ", sec);
	while (sec-- != 0) {
		if (verbose)
			printf(".");
		for (i = 0; i < 1000; i++) {
			udelay(1000);
			if (ischar() == CTRL_C) {
				printf("^C Aborted.\n");
				return (-1);
			}
		}
	}
	printf(" Done.\n");
	return (0);
}
