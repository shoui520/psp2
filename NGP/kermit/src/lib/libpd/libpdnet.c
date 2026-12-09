/*
 * NGP/kermit/src/lib/libpd/libpdnet.c
 *
 * Factory network stack initialization, MAC formatting, and net diagnostics.
 */

#include "libpd.h"

static int s_netInitialized = 0;

int pdLibNetInit(void)
{
	int ret;
	if (s_netInitialized)
		return SCE_OK;

	ret = sceNetPrxStart();
	if (ret < 0) {
		PD_LOG_ERR("libpdnet.c", 45, "sceNetPrxStart() failed: 0x%08x\n", ret);
		return ret;
	}
	s_netInitialized = 1;
	return SCE_OK;
}

int pdLibNetTerm(void)
{
	if (!s_netInitialized)
		return SCE_OK;
	s_netInitialized = 0;
	return sceNetPrxStop();
}
