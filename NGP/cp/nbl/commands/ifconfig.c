/*
 * ifconfig.c - ifconfig: show a network interface's addresses (-u: from the environment first)
 */
#include <sys/param.h>
#include <sys/socket.h>
#include <lib/libkern/libkern.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>

#include "stand.h"
#include "net.h"
#include "netif.h"
#include "cmd.h"

int
shell_ifconfig(int argc, char **argv)
{
	char path[16];
	char *name;
	int i, unit, update, fd;

	unit = 0;
	update = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-u") == 0) {
			update = 1;
		} else if (strcmp(argv[i], "-i") == 0 && ++i < argc) {
			/* "net", or "net<unit>" */
			name = argv[i];
			if (strncmp(name, "net", 3) == 0) {
				if (isdigit(name[3])) {
					unit = atoi(name + 3);
					if (unit >= 0 && unit < n_netif_drivers)
						continue;
				} else if (name[3] == '\0') {
					unit = 0;
					continue;
				}
			}
#line 69
			NBL_ERR("Invalid argument: -i %s\n", argv[i]);
			return (1);
		} else {
			printf("usage: ifconfig [ -u ] [ -i interface ]\n");
			return (1);
		}
	}
	if (update)
		env_getnetparams();

	snprintf(path, sizeof(path), "net%d::", unit);
	fd = open(path, F_READ | F_NOINFLATE);
	if (fd < 0) {
#line 89
		NBL_ERR("cannot open net device(errno = %d)\n", errno);
		return (errno);
	}
	close(fd);
	printf("hostname : %s\n", hostname);
	printf("myip     : %s\n", intoa(myip[unit].s_addr));
	printf("netmask  : %s\n", intoa(netmask[unit]));
	printf("servip   : %s\n", intoa(servip[unit].s_addr));
	printf("gateip   : %s\n", intoa(gateip[unit].s_addr));
	return (0);
}
