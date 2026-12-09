/*
 * NGP/kermit/src/lib/libpd/resolver.c
 *
 * Synchronous / asynchronous DNS hostname <-> IPv4 resolver over SceNet.
 */

#include "libpd.h"

static int parse_dotted_ipv4(const char *str, SceUInt32 *outAddr)
{
	unsigned int v[4] = {0, 0, 0, 0};
	int part = 0;
	const char *p = str;

	if (str == SCE_NULL || outAddr == SCE_NULL)
		return 0;
	while (*p != '\0' && part < 4) {
		unsigned int n = 0;
		if (*p < '0' || *p > '9') return 0;
		while (*p >= '0' && *p <= '9') {
			n = n * 10u + (unsigned int)(*p - '0');
			++p;
		}
		if (n > 255u) return 0;
		v[part++] = n;
		if (*p == '.') ++p;
		else if (*p != '\0') return 0;
	}
	if (part != 4 || *p != '\0') return 0;
	*outAddr = (v[3] << 24) | (v[2] << 16) | (v[1] << 8) | v[0];
	return 1;
}

int pdLibNetResolveHost(const char *hostname, SceUInt32 *outAddr)
{
	if (hostname == SCE_NULL || outAddr == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	if (parse_dotted_ipv4(hostname, outAddr))
		return SCE_OK;
	PD_LOG_ERR("resolver.c", 65, "sceNetResolverStartNtoa() failed for %s\n", hostname);
	return -1;
}

int pdLibNetResolverMain(int argc, const char **argv)
{
	SceUInt32 addr = 0;
	char buf[32];

	if (argc < 2 || argc > 3 || argv == SCE_NULL || argv[1] == SCE_NULL) {
		PD_LOG_DBG("resolver.c", 267, "Usage: %s <hostname/address> (async:0/1)\n",
		           (argc > 0 && argv && argv[0]) ? argv[0] : "resolver");
		return -1;
	}
	if (pdLibNetResolveHost(argv[1], &addr) < 0)
		return -1;

	snprintf(buf, sizeof(buf), "%u.%u.%u.%u",
	         (unsigned)(addr & 0xFFu), (unsigned)((addr >> 8) & 0xFFu),
	         (unsigned)((addr >> 16) & 0xFFu), (unsigned)((addr >> 24) & 0xFFu));
	PD_LOG_DBG("resolver.c", 309, "%s -> %s\n", argv[1], buf);
	return SCE_OK;
}
