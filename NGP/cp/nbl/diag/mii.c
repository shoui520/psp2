/*
 * mii.c - diag mii: dump or reset the registers of an ethernet interface's PHY
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>

#include "stand.h"
#include "net.h"
#include "netif.h"
#include "cmd.h"
#include "nbl_mach.h"
#include "diag.h"

#define MII_NPHY	32		/* PHY addresses */
#define MII_NREGS	32		/* registers of a PHY */
#define MII_REGS_LINE	8		/* registers dumped on a line */

#define MII_BMCR	0		/* basic mode control */
#define BMCR_RESET	0x8000
#define MII_PHYIDR1	2		/* the PHY's identifier */
#define MII_PHYIDR2	3

#define MII_RESET_TRIES	1000		/* of 1 ms */

/* dump the registers of the PHY at addr, or (verbose) of every PHY that answers */
int
diag_mii_dump(struct netif *nif, int addr, int verbose)
{
	struct netif_driver *drv;
	u_char phy, first, last;
	u_short id;
	int reg;

	if (verbose) {
		first = 0;
		last = MII_NPHY - 1;
	} else
		first = last = addr;
	drv = nif->nif_driver;
	for (phy = first; phy <= last; phy++) {
		id = drv->netif_phy_read(nif, phy, MII_PHYIDR1);
		if (verbose && (id == 0 || id == 0xffff))
			continue;
		id = drv->netif_phy_read(nif, phy, MII_PHYIDR2);
		if (verbose && (id == 0 || id == 0xffff))
			continue;
		for (reg = 0; reg < MII_NREGS; reg++) {
			if ((reg % MII_REGS_LINE) == 0)
				printf("%2u: %2u:", phy, reg);
			printf(" %04x", (u_short)drv->netif_phy_read(nif, phy, reg));
			if (((reg + 1) % MII_REGS_LINE) == 0)
				printf("\n");
		}
	}
	return (0);
}

/* reset the PHY at addr and wait for it */
int
diag_mii_reset(struct netif *nif, int addr)
{
	int (*phy_read) __P((struct netif *, int, int));
	int (*phy_write) __P((struct netif *, int, int, int));
	int i;

	phy_read = nif->nif_driver->netif_phy_read;
	phy_write = nif->nif_driver->netif_phy_write;
	phy_write(nif, addr, MII_BMCR, phy_read(nif, addr, MII_BMCR) | BMCR_RESET);
	for (i = 0; i < MII_RESET_TRIES; i++) {
		if ((phy_read(nif, addr, MII_BMCR) & BMCR_RESET) == 0)
			return (0);
		udelay(1000);
	}
#line 103
	NBL_ERR("PHY Reset Timeout\n");
	return (-1);
}

/* on net<unit>: reset the PHY at addr, or dump its registers; addr -1 is the first PHY found */
int
diag_mii(int unit, int addr, int reset, int verbose)
{
	struct netif *nif;
	struct netif_driver *drv;
	char name[16];
	int id, i;

	snprintf(name, sizeof(name), "%d", unit);
	netif_init();
	nif = netif_select(name);
	drv = nif->nif_driver;
	if (drv->netif_phy_read == NULL || drv->netif_phy_write == NULL) {
#line 131
		NBL_ERR("%s driver cannot read nor write mii\n", drv->netif_bname);
		return (-1);
	}
	if (addr == -1) {
		for (i = 0; i < MII_NPHY; i++) {
			id = drv->netif_phy_read(nif, i, MII_PHYIDR1);
			if (id == 0 || id == 0xffff)
				continue;
			id = drv->netif_phy_read(nif, i, MII_PHYIDR2);
			if (id == 0 || id == 0xffff)
				continue;
			addr = i;
			break;
		}
		if (addr == -1) {
#line 148
			NBL_ERR("no valid addr found\n");
			return (-1);
		}
	}
	if (reset)
		return (diag_mii_reset(nif, addr));
	return (diag_mii_dump(nif, addr, verbose));
}

int
diag_mii_cmd(int argc, char **argv)
{
	char *arg;
	u_int addr;
	int i, unit, reset, verbose;

	unit = 0;
	verbose = 0;
	reset = 0;
	addr = -1;
	for (i = 1; i < argc; i++) {
		arg = argv[i];
		if (strcmp(arg, "-i") == 0 && i + 1 < argc) {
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
#line 185
			NBL_ERR("Invalid argument: -i %s\n", argv[i]);
			return (1);
		} else if (strcmp(arg, "-R") == 0)
			reset = 1;
		else if (strcmp(arg, "-v") == 0)
			verbose = 1;
		else {
			if (addr != -1 || *arg == '-')
				break;
			addr = strtoul(arg, NULL, 0);
			if (addr > MII_NPHY - 1)
				break;
		}
	}
	if (i >= argc)
		return (diag_mii(unit, addr, reset, verbose));
	printf("usage: diag mii [-i <interface>] [-R] [-v] [<address>]\n");
	return (1);
}
