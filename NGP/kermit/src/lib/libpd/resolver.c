/*
 * NGP/kermit/src/lib/libpd/resolver.c
 *
 * Hostname / IPv4 dotted-quad resolution helper for factory net tests.
 */

#include "libpd.h"

int pdLibNetResolveHost(const char *hostname, SceUInt32 *outAddr)
{
	unsigned int a = 0, b = 0, c = 0, d = 0;

	if (hostname == SCE_NULL || outAddr == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	if (sscanf(hostname, "%u.%u.%u.%u", &a, &b, &c, &d) == 4 &&
	    a <= 255 && b <= 255 && c <= 255 && d <= 255) {
		*outAddr = (a) | (b << 8) | (c << 16) | (d << 24);
		return SCE_OK;
	}

	*outAddr = 0;
	return SCE_PD_ERROR_INVALID_ARG;
}
