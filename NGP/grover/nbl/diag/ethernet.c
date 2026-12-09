/*
 * ethernet.c - diag ether: open an ethernet interface and get an address by BOOTP
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>

#include "stand.h"
#include "net.h"
#include "netif.h"
#include "bootp.h"
#include "cmd.h"
#include "diag.h"

/* open net<unit> and ask BOOTP for its address */
int
diag_ethernet(int unit)
{
	struct iodesc *d;
	char name[16];
	int sock, ret;

	snprintf(name, sizeof(name), "%d", unit);
	sock = netif_open(name);
	if (sock < 0) {
#line 57
		NBL_ERR("netif_open() failed\n");
		return (-1);
	}
	bootp(sock);
	d = socktodesc(sock);
	if (d == NULL) {
#line 63
		NBL_ERR("bad socket. %d\n", sock);
		ret = -1;
	} else if (d->myip.s_addr == 0) {
#line 69
		NBL_ERR("cannot get IP address by bootp\n");
		ret = -1;
	} else
		ret = 0;
	netif_close(sock);
	return (ret);
}

int
diag_ether_cmd(int argc, char **argv)
{
	char *arg;
	int i, unit;

	unit = 0;
	for (i = 1; i < argc; i += 2) {
		if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
			/* "net", or "net<unit>" */
			arg = argv[i + 1];
			if (strncmp(arg, "net", 3) == 0) {
				if (isdigit(arg[3])) {
					unit = atoi(arg + 3);
					if (unit >= 0 && unit < n_netif_drivers)
						continue;
				} else if (arg[3] == '\0') {
					unit = 0;
					continue;
				}
			}
#line 100
			NBL_ERR("Invalid argument: -i %s\n", argv[i + 1]);
			return (1);
		}
		printf("usage: diag ether [ -i interface ]\n");
		return (1);
	}
	return (diag_ethernet(unit));
}
