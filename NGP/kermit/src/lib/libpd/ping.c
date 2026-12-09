/*
 * NGP/kermit/src/lib/libpd/ping.c
 *
 * Dual-thread ICMP Echo Request / Reply test client (sample_ping_entry1/2)
 * with RFC 1071 checksum and RTT timing.
 */

#include "libpd.h"

#define PD_PING_ERR_BASE  0x80EE7400u
#define PD_PING_MAX_WAIT  0x20C49Bu

typedef struct PingContext {
	SceUInt8   txBuf[0x1FF0];
	SceUInt8   rxBuf[0x1FF0];
	SceUInt64  sendTimeUs[256];
	SceUInt16  sendSeq[256];
	SceUInt32  dupCnt[256];
	int        sock;
	int        payloadSize;
	int        count;
	SceUInt32  intervalUs;
	int        fillPct;
	SceUInt16  icmpId;
	SceUInt16  seq;
	const char *host;
} PingContext;

static int s_pingRecvCount = 0;

static SceUInt16 ping_htons(SceUInt16 v)
{
	return (SceUInt16)((v << 8) | (v >> 8));
}

static SceUInt16 icmp_checksum(const void *buf, int len)
{
	const SceUInt16 *p = (const SceUInt16 *)buf;
	SceUInt32 sum = 0;
	while (len > 1) {
		sum += *p++;
		len -= 2;
	}
	if (len == 1)
		sum += *(const SceUInt8 *)p;
	while (sum >> 16)
		sum = (sum & 0xFFFFu) + (sum >> 16);
	return (SceUInt16)(~sum);
}

static int parse_ipv4_addr(const char *host, SceUInt8 out[4])
{
	unsigned int vals[4] = {0, 0, 0, 0};
	int idx = 0;
	const char *p = host;
	if (host == SCE_NULL) return 0;
	while (*p != '\0' && idx < 4) {
		unsigned int v = 0;
		if (*p < '0' || *p > '9') return 0;
		while (*p >= '0' && *p <= '9') {
			v = v * 10u + (unsigned int)(*p - '0');
			++p;
		}
		if (v > 255u) return 0;
		vals[idx++] = v;
		if (*p == '.') ++p;
		else if (*p != '\0') return 0;
	}
	if (idx != 4 || *p != '\0') return 0;
	out[0] = (SceUInt8)vals[0];
	out[1] = (SceUInt8)vals[1];
	out[2] = (SceUInt8)vals[2];
	out[3] = (SceUInt8)vals[3];
	return 1;
}

static int ping_recv_thread(SceSize args, void *argp)
{
	PingContext *ctx = *(PingContext **)argp;
	(void)args;

	for (;;) {
		int len = sceNetSyscallRecvfrom(ctx->sock, ctx->rxBuf, sizeof(ctx->rxBuf), 0, SCE_NULL, SCE_NULL);
		if (len < 0)
			break;
		int ihl = (int)(ctx->rxBuf[0] & 0x0Fu);
		if (len >= (ihl + 2) * 4) {
			SceUInt8 *icmp = &ctx->rxBuf[ihl * 4];
			SceUInt16 id  = ping_htons((SceUInt16)((SceUInt16)icmp[4] | ((SceUInt16)icmp[5] << 8)));
			SceUInt16 seq = ping_htons((SceUInt16)((SceUInt16)icmp[6] | ((SceUInt16)icmp[7] << 8)));
			if (id == ctx->icmpId && icmp[0] == 0u) {
				SceUInt64 now = sceKernelGetProcessTimeWide();
				SceUInt8 slot = (SceUInt8)(seq & 0xFFu);
				PD_LOG_DBG("ping.c", 183, "%d bytes icmp_seq=%d ttl=%d\n",
				           len - ihl * 4, (int)seq, (int)ctx->rxBuf[8]);
				if (ctx->sendSeq[slot] == seq) {
					SceUInt64 rtt = now - ctx->sendTimeUs[slot];
					PD_LOG_DBG("ping.c", 195, "time=%u.%06u s\n",
					           (unsigned)(rtt / 1000000u), (unsigned)(rtt % 1000000u));
					if (ctx->dupCnt[slot]++ > 0u)
						PD_LOG_DBG("ping.c", 197, " (DUP!)\n");
				}
				++s_pingRecvCount;
			}
		}
	}
	sceKernelExitThread(0);
	return 0;
}

static int ping_send_thread(SceSize args, void *argp)
{
	PingContext *ctx = *(PingContext **)argp;
	SceUInt8 sockaddr[16];
	int i;
	(void)args;

	memset(sockaddr, 0, sizeof(sockaddr));
	sockaddr[0] = 16;
	sockaddr[1] = 2; /* AF_INET */
	if (!parse_ipv4_addr(ctx->host, &sockaddr[4])) {
		sceKernelExitThread(-1);
		return -1;
	}

	PD_LOG_DBG("ping.c", 242, "PING %s: %d data bytes\n", ctx->host, ctx->payloadSize);

	for (i = 0; i < ctx->count; ++i) {
		int pktLen = ctx->payloadSize + 8;
		int fillLen = (ctx->fillPct * ctx->payloadSize) / 100;
		SceUInt8 slot = (SceUInt8)(ctx->seq & 0xFFu);

		memset(ctx->txBuf, 0, sizeof(ctx->txBuf));
		ctx->txBuf[0] = 8; /* ICMP Echo Request */
		ctx->txBuf[1] = 0;
		SceUInt16 netId  = ping_htons(ctx->icmpId);
		SceUInt16 netSeq = ping_htons(ctx->seq);
		memcpy(&ctx->txBuf[4], &netId, 2u);
		memcpy(&ctx->txBuf[6], &netSeq, 2u);
		if (fillLen > 0)
			memset(&ctx->txBuf[8], 0xA5, (size_t)fillLen);

		SceUInt16 csum = icmp_checksum(ctx->txBuf, pktLen);
		memcpy(&ctx->txBuf[2], &csum, 2u);

		ctx->sendSeq[slot]    = ctx->seq;
		ctx->dupCnt[slot]     = 0;
		ctx->sendTimeUs[slot] = sceKernelGetProcessTimeWide();

		int ret = sceNetSyscallSendto(ctx->sock, ctx->txBuf, (SceUInt32)pktLen, 0, sockaddr, 16u);
		if (ret < 0)
			PD_LOG_ERR("ping.c", 146, "sceNetSendto() failed ret = 0x%x\n", ret);
		else
			++ctx->seq;

		sceKernelDelayThread(ctx->intervalUs + 250u);
	}
	sceKernelExitThread(0);
	return 0;
}

int pdNetPingRun(const char *host, int payloadSize, int count, SceUInt32 waitMs, int fillPct)
{
	PingContext *ctx;
	int sock;
	SceUID thRecv, thSend;

	s_pingRecvCount = 0;
	if (host == SCE_NULL || waitMs > PD_PING_MAX_WAIT) {
		PD_LOG_ERR("ping.c", 432, "ping: illegal wait time.\n");
		return SCE_PD_ERROR_INVALID_ARG;
	}

	sock = sceNetSyscallSocket("ping", 2, 3, 1); /* AF_INET, SOCK_RAW, IPPROTO_ICMP */
	if (sock < 0) {
		PD_LOG_ERR("ping.c", 441, "sceNetSocket() failed\n");
		return (int)(PD_PING_ERR_BASE | (SceUInt32)(sock & 0xFF));
	}

	ctx = (PingContext *)malloc(sizeof(PingContext));
	if (ctx == SCE_NULL) {
		PD_LOG_DBG("ping.c", 264, "[PING] no memory\n");
		sceNetSyscallClose(sock);
		return SCE_OK;
	}

	memset(ctx, 0, sizeof(*ctx));
	ctx->sock        = sock;
	ctx->host        = host;
	ctx->payloadSize = (payloadSize > 0 && payloadSize <= 8000) ? payloadSize : 56;
	ctx->count       = (count > 0) ? count : 1;
	ctx->intervalUs  = waitMs * 1000u;
	ctx->fillPct     = fillPct;
	ctx->icmpId      = (SceUInt16)(sceKernelGetThreadId() * sceKernelGetProcessId());
	ctx->seq         = 1;

	thRecv = sceKernelCreateThread("sample_ping_entry1", ping_recv_thread, 0x100000E0, 0x4000u, 0, 0x70000, SCE_NULL);
	if (thRecv >= 0)
		sceKernelStartThread(thRecv, sizeof(ctx), &ctx);

	thSend = sceKernelCreateThread("sample_ping_entry2", ping_send_thread, 0x100000E0, 0x4000u, 0, 0x70000, SCE_NULL);
	if (thSend >= 0) {
		sceKernelStartThread(thSend, sizeof(ctx), &ctx);
		sceKernelWaitThreadEnd(thSend, SCE_NULL, SCE_NULL);
		sceKernelDeleteThread(thSend);
	}

	sceNetSyscallSocketAbort(sock, 0);
	if (thRecv >= 0) {
		sceKernelWaitThreadEnd(thRecv, SCE_NULL, SCE_NULL);
		sceKernelDeleteThread(thRecv);
	}

	free(ctx);
	sceNetSyscallClose(sock);
	return (s_pingRecvCount > 0) ? s_pingRecvCount : (int)PD_PING_ERR_BASE;
}

int pdLibPingMain(int argc, char **argv)
{
	if (argc < 2 || argv == SCE_NULL || argv[1] == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	return pdNetPingRun(argv[1], 56, 3, 1000u, 0);
}
