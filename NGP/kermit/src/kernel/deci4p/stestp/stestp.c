/*
 * SceDeci4pSTestp (os0:kd/deci4p_stestp.skprx, FW 3.650.011 reset image)
 * Source filename and symbol names verified against 1.00 unstripped deci4p_stestp.
 *
 * Per-CPU DECI4P Simple DF Manager protocol test handler (STESTP0..STESTP3):
 * spawns 4 CPU-pinned worker threads (CPU masks 1, 2, 4, 8) when DIPSW 193 is
 * set, handling ECHO (0) and bulk TRANSFER (4) benchmark commands via SDfMgr.
 */

#include <stddef.h>
#include <stdint.h>

typedef uint32_t SceSize;
typedef uint32_t SceUInt32;
typedef int32_t  SceUID;

#define SCE_KERNEL_START_SUCCESS      0
#define SCE_KERNEL_START_NO_RESIDENT  1

#define STESTP_DIPSW_ENABLE           193
#define STESTP_CPU_COUNT              4
#define STESTP_BUF_SIZE               0x11000U
#define STESTP_HEADER_SIZE            0x20U
#define STESTP_TRANSFER_HDR_SIZE      0x30U

#define STESTP_EVENT_RECV             1
#define STESTP_EVENT_SEND             3
#define STESTP_EVENT_WRITE_DONE       4

#define STESTP_CMD_ECHO_REQ           0U
#define STESTP_CMD_TRANSFER_REQ       4U
#define STESTP_CMD_TRANSFER_REP       5U

typedef struct SceDeci4pSDfMgrOpenParam {
	uint32_t    size;
	uint32_t    protoId;
	uint32_t    reserved;
	uint32_t    maxRecvSize;
	uint32_t    maxSendSize;
	uint16_t    flags;
	uint16_t    version;
	const char *name;
} SceDeci4pSDfMgrOpenParam;

typedef struct STestpPacketHdr {
	uint32_t dfHdr[4];   /* +0x00..+0x0C */
	uint32_t cmd;        /* +0x10 */
	uint32_t reserved[3];/* +0x14..+0x1C */
	uint32_t arg0;       /* +0x20: TRANSFER size */
	uint32_t arg1;       /* +0x24: TRANSFER count */
	uint32_t arg2;       /* +0x28: TRANSFER delay (recv) / seq (send) */
	uint32_t arg3;       /* +0x2C */
} STestpPacketHdr;

typedef union STestpPacketBuf {
	STestpPacketHdr hdr;
	uint8_t         raw[STESTP_BUF_SIZE];
} STestpPacketBuf;

typedef struct STestpContext {
	STestpPacketBuf sendBuf; /* +0x00000 */
	STestpPacketBuf recvBuf; /* +0x11000 */
	int             fd;      /* +0x22000 */
	uint32_t        pad[7];  /* +0x22004..+0x2201C -> 0x22020 */
} STestpContext;

/* Imported kernel functions */
int    sceKernelCpuId(void);
int    sceKernelCheckDipsw(int bit);
SceUID sceKernelCreateEventFlag(const char *name, SceUInt32 attr, SceUInt32 initPattern,
				const void *opt);
int    sceKernelSetEventFlag(SceUID evfid, SceUInt32 bitPattern);
int    sceKernelWaitEventFlag(SceUID evfid, SceUInt32 bitPattern, SceUInt32 waitMode,
			      SceUInt32 *outBits, SceUInt32 *timeout);
SceUID sceKernelCreateThread(const char *name, int (*entry)(SceSize, void *), int initPriority,
			     SceSize stackSize, SceUInt32 attr, int cpuAffinityMask,
			     const void *opt);
int    sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
int    sceKernelDelayThread(SceUInt32 delay);

int      sceSDfMgrOpen(int (*handler)(int, int, void *),
		       const SceDeci4pSDfMgrOpenParam *param, void *userCtx);
int      sceSDfMgrClose(int fd);
int      sceSDfMgrExRecv(int fd, void *buf, size_t size);
int      sceSDfMgrExSend(int fd, const void *buf, size_t size);
int      sceSDfMgrExReqSend(int fd);
int      _threadSignal(int fd);
void    *SceDeci4pSDfMgrForKernel_5996E2DB(void *dst, const void *src, size_t n);
uint32_t SceDeci4pSDfMgrForKernel_68903C1D(const void *pkt);
void    *SceDeci4pSDfMgrForKernel_8A3B06F2(void *dst, int c, size_t n);
void     SceDeci4pSDfMgrForKernel_FFC95B63(void *pkt, uint32_t size);

static const SceDeci4pSDfMgrOpenParam g_stestpParam[STESTP_CPU_COUNT] = {
	{ sizeof(SceDeci4pSDfMgrOpenParam), 0x10010000U, 0U, 0x01000000U, 0x00010000U, 0U, 1U, "STESTP0" },
	{ sizeof(SceDeci4pSDfMgrOpenParam), 0x10010001U, 0U, 0x01000000U, 0x00010000U, 0U, 1U, "STESTP1" },
	{ sizeof(SceDeci4pSDfMgrOpenParam), 0x10010002U, 0U, 0x01000000U, 0x00010000U, 0U, 1U, "STESTP2" },
	{ sizeof(SceDeci4pSDfMgrOpenParam), 0x10010003U, 0U, 0x01000000U, 0x00010000U, 0U, 1U, "STESTP3" },
};

static SceUID        g_stestpEvf[STESTP_CPU_COUNT];
static STestpContext g_stestpCtx[STESTP_CPU_COUNT];
static SceUID        g_stestpThid[STESTP_CPU_COUNT];

static int stestpHandler(int event, int arg, void *userCtx)
{
	STestpContext *ctx = (STestpContext *)userCtx;
	int ret;

	switch (event) {
	case STESTP_EVENT_RECV:
		ret = sceSDfMgrExRecv(ctx->fd, &ctx->recvBuf, STESTP_HEADER_SIZE);
		if (ret < 0)
			return ret;
		ret = sceSDfMgrExRecv(ctx->fd, ctx->recvBuf.raw + STESTP_HEADER_SIZE,
				      (size_t)(arg - (int)STESTP_HEADER_SIZE));
		if (ret < 0)
			return ret;

		if (ctx->recvBuf.hdr.cmd == STESTP_CMD_ECHO_REQ) {
			SceDeci4pSDfMgrForKernel_5996E2DB(&ctx->sendBuf, &ctx->recvBuf,
							  STESTP_HEADER_SIZE);
			ctx->sendBuf.hdr.cmd = ctx->recvBuf.hdr.cmd + 1U;
			return sceSDfMgrExReqSend(ctx->fd);
		}
		if (ctx->recvBuf.hdr.cmd == STESTP_CMD_TRANSFER_REQ) {
			uint32_t totalSize = ctx->recvBuf.hdr.arg0 + STESTP_TRANSFER_HDR_SIZE;
			SceDeci4pSDfMgrForKernel_5996E2DB(&ctx->sendBuf, &ctx->recvBuf, totalSize);
			SceDeci4pSDfMgrForKernel_FFC95B63(&ctx->sendBuf, totalSize);
			ctx->sendBuf.hdr.arg2 = 1U;
			ctx->sendBuf.hdr.cmd = ctx->recvBuf.hdr.cmd + 1U;
			return sceSDfMgrExReqSend(ctx->fd);
		}
		return ret;

	case STESTP_EVENT_SEND: {
		uint32_t pktSize = SceDeci4pSDfMgrForKernel_68903C1D(&ctx->sendBuf);
		return sceSDfMgrExSend(ctx->fd, &ctx->sendBuf, pktSize);
	}

	case STESTP_EVENT_WRITE_DONE:
		if (ctx->sendBuf.hdr.cmd == STESTP_CMD_TRANSFER_REP) {
			int cpu = sceKernelCpuId();
			return sceKernelSetEventFlag(g_stestpEvf[cpu], 1U);
		}
		return event;

	default:
		return event;
	}
}

static int STestpInitThread(SceSize arglen, void *argp)
{
	int cpu = sceKernelCpuId();
	STestpContext *ctx = &g_stestpCtx[sceKernelCpuId()];
	int fd;

	SceDeci4pSDfMgrForKernel_8A3B06F2(ctx, 0, sizeof(*ctx));
	fd = sceSDfMgrOpen(stestpHandler, &g_stestpParam[cpu], ctx);
	if (fd < 0)
		return fd;

	ctx->fd = fd;
	for (;;) {
		int ret = sceKernelWaitEventFlag(g_stestpEvf[cpu], 1U, 5U, NULL, NULL);
		if (ret != 0)
			return (ret < 0) ? ret : 0;

		if (ctx->sendBuf.hdr.arg1 != 0U &&
		    ctx->sendBuf.hdr.arg1 <= ctx->sendBuf.hdr.arg2) {
			continue;
		}
		ctx->sendBuf.hdr.arg2 += 1U;
		if (ctx->recvBuf.hdr.arg2 != 0U)
			sceKernelDelayThread(ctx->recvBuf.hdr.arg2);
		_threadSignal(ctx->fd);
	}
}

int module_start(SceSize arglen, const void *argp)
{
	const int cpuMask[STESTP_CPU_COUNT] = { 1, 2, 4, 8 };
	int i;

	if (sceKernelCheckDipsw(STESTP_DIPSW_ENABLE) == 0)
		return SCE_KERNEL_START_NO_RESIDENT;

	for (i = 0; i < STESTP_CPU_COUNT; i++) {
		SceUID evf = sceKernelCreateEventFlag("SceDeci4pStestp", 0U, 0U, NULL);
		SceUID thid;

		if (evf < 0)
			return SCE_KERNEL_START_NO_RESIDENT;
		g_stestpEvf[i] = evf;

		thid = sceKernelCreateThread("SceDeci4pStestp", STestpInitThread,
					     31, 0x4000U, 0U, cpuMask[i], NULL);
		if (thid < 0)
			return SCE_KERNEL_START_NO_RESIDENT;
		g_stestpThid[i] = thid;

		if (sceKernelStartThread(thid, 0U, NULL) < 0)
			return SCE_KERNEL_START_NO_RESIDENT;
	}

	return SCE_KERNEL_START_SUCCESS;
}
