/*
 * NGP/kermit/src/lib/libpd/vshnet.c
 *
 * TCP/IP network serial transport backend for factory jig over LAN/Wi-Fi.
 */

#include "libpd.h"

#define VSHNET_JIG_PORT 0x2710u /* 10000 */

typedef struct VshNetSockAddr {
	SceUInt8  sin_len;
	SceUInt8  sin_family;
	SceUInt16 sin_port;
	SceUInt32 sin_addr;
	SceUInt8  sin_zero[8];
} VshNetSockAddr;

static int s_listenSock = -1;
static int s_clientSock = -1;

static int vshnet_open(int param)
{
	VshNetSockAddr addr;
	int ret;
	(void)param;

	pdLibNetInit();
	s_listenSock = sceNetSyscallSocket("vshnet", 2, 1, 0);
	if (s_listenSock < 0)
		return s_listenSock;

	memset(&addr, 0, sizeof(addr));
	addr.sin_len    = sizeof(addr);
	addr.sin_family = 2;
	addr.sin_port   = (SceUInt16)((VSHNET_JIG_PORT >> 8) | ((VSHNET_JIG_PORT & 0xFFu) << 8));
	addr.sin_addr   = 0;

	ret = sceNetSyscallBind(s_listenSock, &addr, sizeof(addr));
	if (ret < 0) {
		sceNetSyscallClose(s_listenSock);
		s_listenSock = -1;
		return ret;
	}
	ret = sceNetSyscallListen(s_listenSock, 1);
	if (ret < 0) {
		sceNetSyscallClose(s_listenSock);
		s_listenSock = -1;
		return ret;
	}
	return SCE_OK;
}

static int vshnet_close(void)
{
	if (s_clientSock >= 0) { sceNetSyscallClose(s_clientSock); s_clientSock = -1; }
	if (s_listenSock >= 0) { sceNetSyscallClose(s_listenSock); s_listenSock = -1; }
	return SCE_OK;
}

static int vshnet_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	SceSize got = 0;
	(void)timeoutMs;

	if (s_clientSock < 0 && s_listenSock >= 0) {
		VshNetSockAddr peer;
		SceUInt32 plen = sizeof(peer);
		s_clientSock = sceNetSyscallAccept(s_listenSock, &peer, &plen);
	}
	if (s_clientSock < 0)
		return SCE_PD_ERROR_INVALID_ID;

	while (got < len) {
		int n = sceNetSyscallRecvfrom(s_clientSock, (SceUInt8 *)buf + got,
		                              (SceUInt32)(len - got), 0, SCE_NULL, SCE_NULL);
		if (n <= 0)
			return (n < 0) ? n : -1;
		got += (SceSize)n;
	}
	return (int)got;
}

static int vshnet_write(const void *buf, SceSize len)
{
	if (s_clientSock < 0)
		return SCE_PD_ERROR_INVALID_ID;
	return sceNetSyscallSendto(s_clientSock, buf, (SceUInt32)len, 0, SCE_NULL, 0);
}

static int vshnet_flush(void)
{
	return SCE_OK;
}

const PdSerialOps g_pdVshNetSerialOps = {
	vshnet_open,
	vshnet_close,
	vshnet_read,
	vshnet_write,
	vshnet_flush,
};
