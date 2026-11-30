/*
 * macaddr.c - the board's ethernet address (diag/macaddr.c's): interface `unit' is the
 * LAN9118's, its address in the EEPROM (dev/if_lan9118.c)
 */
#include <sys/types.h>

#include "stand.h"
#include "nbl_mach.h"
#include "dev/if_lan9118.h"

int
verify_macaddr(macaddr, unit)
	u_char *macaddr;
	int unit;
{

	return (lan9118_verify_macaddr(macaddr));
}

int
write_macaddr(macaddr, unit)
	u_char *macaddr;
	int unit;
{

	return (lan9118_write_macaddr(macaddr));
}

int
read_macaddr(macaddr, unit)
	u_char *macaddr;
	int unit;
{

	return (lan9118_read_macaddr(macaddr));
}
