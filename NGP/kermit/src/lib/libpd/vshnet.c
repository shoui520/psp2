/*
 * NGP/kermit/src/lib/libpd/vshnet.c
 *
 * TCP/IP network serial transport backends (Ether, WLAN, VSHNet) for factory jig.
 */

#include "libpd.h"

#define PD_SER_ERR_PARAM    ((int)0x80EE6E01)
#define PD_SER_ERR_TIMEOUT  ((int)0x80EE6E03)
#define PD_SER_ERR_OPENED   ((int)0x80EE6E04)
#define PD_SER_ERR_EOF      ((int)0x80EE6E05)
#define PD_SER_ERR_NOT_OPEN ((int)0x80010009)
#define NET_ERR_TIMEOUT     ((int)0x80410163)

typedef struct VshNetSockAddr {
	SceUInt8  sin_len;
	SceUInt8  sin_family;
	SceUInt16 sin_port;
	SceUInt32 sin_addr;
	SceUInt8  sin_zero[8];
} VshNetSockAddr;

static int            s_netSock  = -1;
static int            s_netState = 0;
static PdJigNetConfig s_netCfg;
static int            s_hasNetCfg = 0;

void pdLibVshNetSetConfig(const PdJigNetConfig *cfg)
{
	if (cfg != SCE_NULL) {
		memcpy(&s_netCfg, cfg, sizeof(s_netCfg));
		s_hasNetCfg = 1;
	} else {
		s_hasNetCfg = 0;
	}
}

int pdLibVshNetGetSockFd(void)
{
	return s_netSock;
}

SceUInt32 pdLibVshNetGetClientIp(void)
{
	return s_hasNetCfg ? s_netCfg.clientIp : 0u;
}

static SceUInt16 net_htons(SceUInt16 v)
{
	return (SceUInt16)((v << 8) | (v >> 8));
}

static SceUInt32 net_htonl(SceUInt32 v)
{
	return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
	       ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}

static int vshnet_open(int param)
{
	VshNetSockAddr addr;
	SceUInt32 timeo;
	int ret;

	if (s_netState == 6) {
		PD_LOG_ERR("vshnet.c", 96, "already opened\n");
		return PD_SER_ERR_OPENED;
	}

	if (param == 2 || param == 3)
		pdLibNetInit();

	s_netSock = sceNetSyscallSocket("pdLibSerial", 2, 1, 0);
	if (s_netSock < 0) {
		PD_LOG_ERR("vshnet.c", 117, "sceNetSocket() failed: %08x\n", s_netSock);
		return s_netSock;
	}
	s_netState = 4;

	memset(&addr, 0, sizeof(addr));
	addr.sin_len    = sizeof(addr);
	addr.sin_family = 2;
	addr.sin_port   = net_htons(s_hasNetCfg ? s_netCfg.serverPort : 0xCF8Fu);
	addr.sin_addr   = net_htonl(s_hasNetCfg ? s_netCfg.serverIp   : 0xC0A8000Au);

	timeo = 1000000u;
	sceNetSyscallSetsockopt(s_netSock, 0xFFFF, 4101, &timeo, sizeof(timeo));

	ret = sceNetSyscallConnect(s_netSock, &addr, sizeof(addr));
	if (ret < 0) {
		PD_LOG_ERR("vshnet.c", 145, "sceNetConnect() failed: %08x\n", ret);
		sceNetSyscallClose(s_netSock);
		s_netSock = -1;
		s_netState = 0;
		return (ret == NET_ERR_TIMEOUT) ? PD_SER_ERR_TIMEOUT : ret;
	}

	s_netState = 5;
	timeo = 30000000u;
	sceNetSyscallSetsockopt(s_netSock, 0xFFFF, 4101, &timeo, sizeof(timeo));
	timeo = 90000000u;
	ret = sceNetSyscallSetsockopt(s_netSock, 0xFFFF, 4102, &timeo, sizeof(timeo));
	s_netState = 6;
	PD_LOG_DBG("vshnet.c", 165, "Serial communication start ...\n");
	return ret;
}

static int vshnet_close(void)
{
	int ret = SCE_OK;
	if (s_netSock >= 0) {
		ret = sceNetSyscallClose(s_netSock);
		s_netSock = -1;
		if (ret < 0) {
			PD_LOG_ERR("vshnet.c", 197, "sceNetSocketClose() failed: %08x\n", ret);
			s_netState = 7;
			return ret;
		}
	}
	s_netState = 0;
	return ret;
}

static int vshnet_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	SceUInt8 *dst = (SceUInt8 *)buf;
	SceSize rem = len;
	(void)timeoutMs;

	if (s_netState != 6)
		return PD_SER_ERR_NOT_OPEN;
	if (dst == SCE_NULL || len > 0x20018u)
		return SCE_PD_ERROR_INVALID_ARG;

	while (rem > 0u) {
		int n = sceNetSyscallRecvfrom(s_netSock, dst, (SceUInt32)rem, 0, SCE_NULL, SCE_NULL);
		if (n < 0) {
			if (n == NET_ERR_TIMEOUT)
				return PD_SER_ERR_TIMEOUT;
			PD_LOG_ERR("vshnet.c", 243, "sceNetRecv() ret = %08x\n", n);
			return n;
		}
		if (n == 0)
			return PD_SER_ERR_EOF;
		dst += n;
		rem -= (SceSize)n;
	}
	return (int)len;
}

static int vshnet_write(const void *buf, SceSize len)
{
	const SceUInt8 *src = (const SceUInt8 *)buf;
	SceSize sent = 0;

	if (s_netState != 6)
		return PD_SER_ERR_NOT_OPEN;
	if (src == SCE_NULL)
		return PD_SER_ERR_PARAM;

	while (sent < len) {
		int n = sceNetSyscallSendto(s_netSock, src + sent, (SceUInt32)(len - sent), 0, SCE_NULL, 0);
		if (n < 0)
			return n;
		if (n == 0) {
			PD_LOG_DBG("vshnet.c", 285, "sceNetSend() EOF\n");
			return (int)sent;
		}
		sent += (SceSize)n;
	}
	return (int)sent;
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
