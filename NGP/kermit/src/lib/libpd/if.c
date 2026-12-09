/*
 * NGP/kermit/src/lib/libpd/if.c
 *
 * Network interface enumeration and control helpers over SceNetPsForSyscalls.
 */

#include "libpd.h"

int pdLibNetGetIfList(void *outBuf, int maxEntries)
{
	if (outBuf == SCE_NULL || maxEntries <= 0)
		return SCE_PD_ERROR_INVALID_ARG;
	return sceNetSyscallGetIfList(outBuf, maxEntries);
}

int pdLibNetIfControl(int ifIndex, int code, void *ptr, int len)
{
	return sceNetSyscallControl(ifIndex, code, ptr, len);
}
