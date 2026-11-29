/*
 * macaddr.c - diag ethaddr: show an interface's ethernet address, or (in diag mode) set it
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <netinet/in.h>

#include "stand.h"
#include "netif.h"
#include "nbl_mach.h"
#include "cmd.h"
#include "nbl.h"
#include "diag.h"

#define	ETHER_ADDR_LEN		6
#define	ETHER_ADDR_STRLEN	17	/* "xx:xx:xx:xx:xx:xx" */
#define	TARGET_DIAG_MODE	4	/* target_info()'s: 1 in diag mode */

/* the value of the hex digit `c' */
static __inline int
hexval(u_char c)
{
	if (c >= '0' && c <= '9')
		return (c - '0');
	if (c >= 'a' && c <= 'f')
		return (c - 'a' + 10);
	if (c >= 'A' && c <= 'F')
		return (c - 'A' + 10);
	return (0);
}

int
diag_ethaddr_cmd(int argc, char **argv)
{
	char str[ETHER_ADDR_LEN * 3];
	u_char current[ETHER_ADDR_LEN], macaddr[ETHER_ADDR_LEN];
	char *arg, *addr, *p, *s;
	u_char byte;
	int i, unit, n;

	addr = NULL;
	unit = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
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
#line 121
			NBL_ERR("Invalid argument: -i %s\n", argv[i]);
			return (1);
		}
		if (argv[i][0] == '-') {
#line 126
			NBL_ERR("unknown option %s\n", argv[i]);
			return (1);
		}
		if (addr == NULL) {
			addr = argv[i];
			continue;
		}
#line 130
		NBL_ERR("address is already specified: %s\n", addr);
		return (1);
	}

	if (addr != NULL) {
		if (target_info(TARGET_DIAG_MODE) != 1) {
#line 139
			NBL_ERR("not DIAG MODE\n");
			return (-1);
		}
		if (strlen(addr) != ETHER_ADDR_STRLEN) {
#line 144
			NBL_ERR("Invalid length of parameter: %s\n", addr);
			return (1);
		}
		p = addr;
		for (n = 0; n < ETHER_ADDR_LEN; n++) {
			byte = 0;
			for (i = 0; i < 2; i++) {
				if (!isxdigit(*p)) {
#line 152
					NBL_ERR("Invalid parameter: %s('%c' is not hex)\n",
					    addr, *p);
					return (1);
				}
				byte = (byte << 4) + hexval(*p++);
			}
			if (n != ETHER_ADDR_LEN - 1 && *p != ':') {
#line 160
				NBL_ERR("Invalid parameter: %s('%c' is not ':')\n", addr, *p);
				return (1);
			}
			macaddr[n] = byte;
			p++;
		}
		if (write_macaddr(macaddr, unit) != 0)
			return (-1);
		if (verify_macaddr(macaddr, unit) != 0)
			return (-1);
		return (0);
	}

	if (read_macaddr(current, unit) != 0)
		return (-1);
	s = str;
	for (i = 0; i < ETHER_ADDR_LEN; i++)
		s += sprintf(s, "%02x:", current[i]);
	s[-1] = '\0';
	printf("Ethernet Address = %s\n", str);
	return (0);
}
