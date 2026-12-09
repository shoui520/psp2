/*
 * NGP/kermit/src/lib/net/libnet.c
 *
 * Self-contained SceNet static library lifecycle (sceNetPrxStart / sceNetPrxStop)
 * over SceNetPsForSyscalls.
 */

#include "libpd.h"

static int s_netPrxStarted = 0;

int sceNetPrxStart(void)
{
	if (s_netPrxStarted)
		return 0;
	s_netPrxStarted = 1;
	return 0;
}

int sceNetPrxStop(void)
{
	if (!s_netPrxStarted)
		return 0;
	s_netPrxStarted = 0;
	return 0;
}
