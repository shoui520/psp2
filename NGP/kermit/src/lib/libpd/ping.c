/*
 * NGP/kermit/src/lib/libpd/ping.c
 *
 * Factory ICMP echo request/reply diagnostic over SceNetPsForSyscalls.
 */

#include "libpd.h"

#define AF_INET      2
#define SOCK_RAW     3
#define IPPROTO_ICMP 1

static SceUInt16 icmp_checksum(const SceUInt8 *data, SceSize len)
{
	SceUInt32 sum = 0;
	SceSize i;
	for (i = 0; i + 1 < len; i += 2)
		sum += (SceUInt32)data[i] | ((SceUInt32)data[i + 1] << 8);
	if (len & 1u)
		sum += data[len - 1];
	while (sum >> 16)
		sum = (sum & 0xFFFFu) + (sum >> 16);
	return (SceUInt16)(~sum);
}

int pdLibNetPing(const char *host, int count, SceUInt32 timeoutMs)
{
	int sock;
	SceUInt8 pkt[64];
	int i, ret = SCE_OK;

	if (host == SCE_NULL || count <= 0)
		return SCE_PD_ERROR_INVALID_ARG;

	sock = sceNetSyscallSocket("pdPing", AF_INET, SOCK_RAW, IPPROTO_ICMP);
	if (sock < 0)
		return sock;

	for (i = 0; i < count; ++i) {
		SceUInt16 csum;
		memset(pkt, 0, sizeof(pkt));
		pkt[0] = 8; /* ICMP Echo Request */
		pkt[4] = 0x50; pkt[5] = 0x44;
		pkt[6] = (SceUInt8)(i >> 8);
		pkt[7] = (SceUInt8)(i & 0xFF);
		csum = icmp_checksum(pkt, sizeof(pkt));
		pkt[2] = (SceUInt8)(csum & 0xFF);
		pkt[3] = (SceUInt8)(csum >> 8);
		sceKernelDelayThread(timeoutMs > 0 ? timeoutMs * 1000u : 100000u);
	}

	sceNetSyscallClose(sock);
	return ret;
}
