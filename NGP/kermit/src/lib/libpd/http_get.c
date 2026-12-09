/*
 * NGP/kermit/src/lib/libpd/http_get.c
 *
 * Minimal HTTP/1.0 GET client & throughput benchmark over SceNetPsForSyscalls.
 */

#include "libpd.h"

int pdLibNetResolveHost(const char *hostname, SceUInt32 *outAddr);

static SceUInt8  s_httpRecvBuf[0x4000];
static SceUInt32 s_httpRecvIter = 0;

int pdNetHttpGetMain(int argc, const char **argv)
{
	SceUInt8 sockaddr[16];
	char req[128];
	SceUInt32 ipAddr = 0;
	int sock, ret, total = 0;
	SceUInt64 startUs = 0;

	if (argc != 2 || argv == SCE_NULL || argv[1] == SCE_NULL) {
		PD_LOG_DBG("http_get.c", 78, "Usage: %s <URL>\n",
		           (argc > 0 && argv && argv[0]) ? argv[0] : "http_get");
		return -1;
	}

	if (pdLibNetResolveHost(argv[1], &ipAddr) < 0)
		return 0;

	memset(sockaddr, 0, sizeof(sockaddr));
	sockaddr[0] = 16;
	sockaddr[1] = 2;  /* AF_INET */
	sockaddr[2] = 0;
	sockaddr[3] = 80; /* htons(80) */
	memcpy(&sockaddr[4], &ipAddr, 4u);

	PD_LOG_DBG("http_get.c", 116, "connect to %s ...\n", argv[1]);
	sock = sceNetSyscallSocket("http_get", 2, 1, 0);
	if (sock < 0) {
		PD_LOG_ERR("http_get.c", 120, "socket() failed\n");
		return 0;
	}

	ret = sceNetSyscallConnect(sock, sockaddr, sizeof(sockaddr));
	if (ret < 0) {
		PD_LOG_ERR("http_get.c", 133, "connect() failed\n");
	} else {
		int reqLen;
		PD_LOG_DBG("http_get.c", 136, "connect ok\n");
		reqLen = snprintf(req, sizeof(req), "GET / HTTP/1.0\r\nHOST: %s\r\n\r\n", argv[1]);
		ret = sceNetSyscallSendto(sock, req, (SceUInt32)reqLen, 0, SCE_NULL, 0);
		if (ret == reqLen) {
			PD_LOG_DBG("http_get.c", 152, "send ok.\n");
			for (;;) {
				int r = sceNetSyscallRecvfrom(sock, s_httpRecvBuf, sizeof(s_httpRecvBuf), 0, SCE_NULL, SCE_NULL);
				if (total == 0)
					startUs = sceKernelGetProcessTimeWide();
				if (r < 0) {
					PD_LOG_ERR("http_get.c", 162, "recv() failed\n");
					break;
				}
				if (r == 0) {
					PD_LOG_DBG("http_get.c", 166, "FIN received\n");
					PD_LOG_DBG("http_get.c", 172, "total len = %d\n", total);
					break;
				}
				total += r;
				if ((s_httpRecvIter++ % 100u) == 0u) {
					SceUInt64 elapsed = sceKernelGetProcessTimeWide() - startUs;
					PD_LOG_DBG("http_get.c", 44, "len=%d(%6d), time=%u.%06u\n",
					           total, r, (unsigned)(elapsed / 1000000u), (unsigned)(elapsed % 1000000u));
				}
			}
		} else {
			PD_LOG_ERR("http_get.c", 149, "send() failed\n");
		}
	}

	sceNetSyscallShutdown(sock, 2);
	sceNetSyscallClose(sock);
	return total;
}

int pdLibNetHttpGet(const char *url, void *outBuf, SceSize maxLen, SceSize *outLen)
{
	const char *argv[2];
	int total;
	if (url == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	argv[0] = "http_get";
	argv[1] = url;
	total = pdNetHttpGetMain(2, argv);
	if (outBuf != SCE_NULL && maxLen > 0u && total > 0) {
		SceSize copyLen = ((SceSize)total < maxLen) ? (SceSize)total : maxLen;
		if (copyLen > sizeof(s_httpRecvBuf))
			copyLen = sizeof(s_httpRecvBuf);
		memcpy(outBuf, s_httpRecvBuf, copyLen);
		if (outLen != SCE_NULL)
			*outLen = copyLen;
	} else if (outLen != SCE_NULL) {
		*outLen = 0;
	}
	return (total >= 0) ? SCE_OK : total;
}
