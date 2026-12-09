/*
 * NGP/kermit/src/lib/libpd/http_get.c
 *
 * Minimal HTTP GET client for factory network throughput verification.
 */

#include "libpd.h"

int pdLibNetResolveHost(const char *hostname, SceUInt32 *outAddr);

typedef struct SockAddrIn {
	SceUInt8  sin_len;
	SceUInt8  sin_family;
	SceUInt16 sin_port;
	SceUInt32 sin_addr;
	SceUInt8  sin_zero[8];
} SockAddrIn;

int pdLibNetHttpGet(const char *url, void *outBuf, SceSize maxLen, SceSize *outLen)
{
	char host[128];
	const char *p, *slash;
	SceUInt32 ip = 0;
	int sock, ret;
	SockAddrIn addr;
	char req[256];
	SceSize total = 0;

	if (url == SCE_NULL || outBuf == SCE_NULL || maxLen == 0)
		return SCE_PD_ERROR_INVALID_ARG;

	p = strstr(url, "://");
	p = (p != SCE_NULL) ? (p + 3) : url;
	slash = strchr(p, '/');
	size_t hlen = (slash != SCE_NULL) ? (size_t)(slash - p) : strlen(p);
	if (hlen == 0 || hlen >= sizeof(host))
		return SCE_PD_ERROR_INVALID_ARG;

	memcpy(host, p, hlen);
	host[hlen] = '\0';

	ret = pdLibNetResolveHost(host, &ip);
	if (ret < 0)
		return ret;

	sock = sceNetSyscallSocket("pdHttp", 2, 1, 0);
	if (sock < 0)
		return sock;

	memset(&addr, 0, sizeof(addr));
	addr.sin_len    = sizeof(addr);
	addr.sin_family = 2;
	addr.sin_port   = (SceUInt16)((80u >> 8) | ((80u & 0xFFu) << 8));
	addr.sin_addr   = ip;

	ret = sceNetSyscallConnect(sock, &addr, sizeof(addr));
	if (ret < 0) {
		sceNetSyscallClose(sock);
		return ret;
	}

	snprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: %s\r\n\r\n",
	         slash ? slash : "/", host);
	sceNetSyscallSendto(sock, req, (SceUInt32)strlen(req), 0, SCE_NULL, 0);

	while (total < maxLen) {
		int n = sceNetSyscallRecvfrom(sock, (SceUInt8 *)outBuf + total,
		                              (SceUInt32)(maxLen - total), 0, SCE_NULL, SCE_NULL);
		if (n <= 0)
			break;
		total += (SceSize)n;
	}

	sceNetSyscallClose(sock);
	if (outLen != SCE_NULL)
		*outLen = total;
	return SCE_OK;
}
