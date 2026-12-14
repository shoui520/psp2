/*
 * ping.c - ping: send ICMP echo requests to a host (the interface's server by default), one
 * a second, and show the replies and their statistics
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
#include "nbl_mach.h"
#include "cmd.h"

const char *ping_examples[] = {
	"ping",
	"ping -c 1 10.0.0.1",
	NULL
};

#define	PING_COUNT	16	/* the requests sent by default */
#define	PING_SIZE	56	/* their data by default */
#define	PING_MINSIZE	18
#define	PING_INTERVAL	1000	/* ms from one request to the next */
#define	CTRL_C		0x03

/* wait for the rest of the interval from start: 1 when ^C is typed meanwhile */
static int
ping_wait(u_int start)
{
	while (get_msec() - start < PING_INTERVAL) {
		udelay(PING_INTERVAL);
		if (ischar() == CTRL_C)
			return (1);
	}
	return (0);
}

int
shell_ping(int argc, char **argv)
{
	static int ident;
	struct open_file f;
	struct iodesc *d;
	char name[16];
	char *arg;
	n_long addr;
	size_t size;
	u_int count, sent, received, start, t, min, max, total;
	int i, unit, rlen, error, ret;

	count = PING_COUNT;
	size = PING_SIZE;
	addr = 0;
	unit = 0;
	rlen = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp("-c", argv[i]) == 0 && i + 1 < argc) {
			count = atoi(argv[++i]);
		} else if (strcmp("-s", argv[i]) == 0 && i + 1 < argc) {
			size = atoi(argv[++i]);
			if (size < PING_MINSIZE) {
#line 68
				NBL_ERR("packet size %d is too small. minimum is 18\n", size);
				return (-1);
			}
		} else if (strcmp("-i", argv[i]) == 0 && i + 1 < argc) {
			/* "net", or "net<unit>" */
			arg = argv[++i];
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
#line 85
			NBL_ERR("invalid argument: -i %s\n", argv[i]);
			return (-1);
		} else if (i == argc - 1) {
			addr = inet_addr(argv[i]);
		} else {
			printf("usage: ping [ -c count ] [ -s packetsize ] [ -i interface ] "
			    "[ host ]\n");
			return (-1);
		}
	}

	snprintf(name, sizeof(name), "net%d", unit);
	error = devopen(&f, name);
	if (error != 0) {
		errno = error;
		return (-1);
	}
	d = socktodesc(*(int *)f.f_devdata);
	memcpy(&d->myip, &myip[d->io_netif->nif_index], sizeof(d->myip));
	if (addr != 0)
		d->destip.s_addr = addr;
	else
		memcpy(&d->destip, &servip[d->io_netif->nif_index], sizeof(d->destip));

	max = 0;
	sent = 0;
	received = 0;
	min = 0x7fffffff;
	total = 0;
	while (sent != count) {
		start = get_msec();
		ret = ping(d, ident, sent, size, &rlen);
		if (ret == -1) {
			f.f_dev->dv_close(&f);
			ident++;
			return (ret);
		}
		sent++;
		if (ret != -2) {
			t = get_msec() - start;
			received++;
			if (t <= min)
				min = t;
			total += t;
			if (t > max)
				max = t;
			printf("%u bytes from %s: icmp_seq=%d, time=%u ms\n", rlen,
			    intoa(d->destip.s_addr), sent - 1, t);
		} else if (ischar() == CTRL_C) {
			printf("^C\n");
			break;
		}
		if (ping_wait(start)) {
			printf("^C\n");
			break;
		}
	}
	ret = received == 0;
	printf("--- %s ping statistics ---\n", intoa(d->destip.s_addr));
	printf("%d packets transmitted, %d packets received, %d%% packet loss\n", sent,
	    received, (sent - received) * 100 / sent);
	if (received != 0)
		printf("round-trip min/avg/max = %d/%d/%d ms\n", min, total / received, max);
	f.f_dev->dv_close(&f);
	ident++;
	return (ret);
}
