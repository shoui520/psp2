/*
 * SceDeci4pTestp (os0:kd/deci4p_testp.skprx, FW 3.650.011 reset image)
 * Source filename and symbol names verified against 1.00 unstripped deci4p_testp.
 *
 * DECI4P protocol test handler (TESTP): opens two DF manager protocol channels
 * (0x10000 v1.1 and 0x10001 v2.1) when DIPSW 194 is set, and handles ECHO (0),
 * RTT timestamp (2), and bulk TRANSFER (4) benchmark commands.
 */

#include <stddef.h>
#include <stdint.h>

typedef uint32_t SceSize;
typedef uint32_t SceUInt32;

#define SCE_KERNEL_START_SUCCESS      0
#define SCE_KERNEL_START_NO_RESIDENT  1
#define SCE_KERNEL_START_FAILED       2

#define TESTP_DIPSW_ENABLE            194
#define TESTP_CHANNEL_COUNT           2
#define TESTP_BUF_SIZE                0x11000U
#define TESTP_HEADER_SIZE             0x20U
#define TESTP_TRANSFER_HDR_SIZE       0x30U

#define TESTP_EVENT_RECV              1
#define TESTP_EVENT_READ_DONE         2
#define TESTP_EVENT_SEND              3
#define TESTP_EVENT_WRITE_DONE        4
#define TESTP_EVENT_CONNECT           5
#define TESTP_EVENT_ERROR             6

#define TESTP_CMD_ECHO_REQ            0U
#define TESTP_CMD_RTT_REQ             2U
#define TESTP_CMD_RTT_REP             3U
#define TESTP_CMD_TRANSFER_REQ        4U
#define TESTP_CMD_TRANSFER_REP        5U

typedef struct SceKernelDebugInfo {
	uint32_t    fileHash;
	uint32_t    lineHash;
	uint32_t    funcHash;
	const char *file;
	int         line;
	const char *func;
} SceKernelDebugInfo;

typedef struct SceDeci4pDfMgrOpenParam {
	uint32_t size;
	uint32_t protoId;
	uint32_t maxRecvSize;
	uint32_t maxSendSize;
	uint16_t flags;
	uint16_t version;
	char     name[32];
} SceDeci4pDfMgrOpenParam;

typedef struct TestpPacketHdr {
	uint32_t dfHdr[4];   /* +0x00..+0x0C: DECI4P framing header */
	uint32_t cmd;        /* +0x10 */
	uint32_t reserved[3];/* +0x14..+0x1C */
	uint32_t arg0;       /* +0x20: RTT offset / TRANSFER size */
	uint32_t arg1;       /* +0x24: RTT count  / TRANSFER count */
	uint32_t arg2;       /* +0x28: TRANSFER delay (recv) / seq (send) */
	uint32_t arg3;       /* +0x2C */
} TestpPacketHdr;

typedef union TestpPacketBuf {
	TestpPacketHdr hdr;
	uint8_t        raw[TESTP_BUF_SIZE];
} TestpPacketBuf;

typedef struct TestpContext {
	TestpPacketBuf sendBuf;  /* +0x00000 */
	TestpPacketBuf recvBuf;  /* +0x11000 */
	int            fd;       /* +0x22000 */
	uint32_t       pad[7];   /* +0x22004..+0x2201C -> 0x22020 */
} TestpContext;

/* Imported kernel functions */
void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);
char *strncpy(char *dst, const char *src, size_t n);

int sceKernelPrintfWithInfo(int level, const SceKernelDebugInfo *info, const char *fmt, ...);

uint32_t sceKernelGetSystemTimeLowForDriver(void);
int      sceKernelDelayThread(SceUInt32 delay);
int      sceKernelCheckDipsw(int bit);

int      sceDfMgrOpen(int (*handler)(int, int, void *),
		      const SceDeci4pDfMgrOpenParam *param, void *userCtx);
int      sceDfMgrClose(int fd);
int      sceDfMgrRecv(int fd, void *buf, size_t size);
int      sceDfMgrSend(int fd, const void *buf, size_t size);
int      sceDfMgrReqSend(int fd);
uint32_t SceDeci4pDfMgrForDebugger_CACAB5F9(const void *pkt);
void     SceDeci4pDfMgrForDebugger_6D26CC56(void *pkt, uint32_t size);

static TestpContext            g_testpCtx[TESTP_CHANNEL_COUNT];
static SceDeci4pDfMgrOpenParam g_testpParam[TESTP_CHANNEL_COUNT];

#define TESTP_LOG(fn, ln, fmt, ...) do {                                        \
	static const SceKernelDebugInfo dbgInfo = { 0, 0, 0, "testp.c", ln, fn }; \
	sceKernelPrintfWithInfo(15, &dbgInfo, fmt, ##__VA_ARGS__);              \
} while (0)

static int testpHandler(int event, int arg, void *userCtx)
{
	TestpContext *ctx = (TestpContext *)userCtx;
	int ret;

	switch (event) {
	case TESTP_EVENT_RECV:
		ret = sceDfMgrRecv(ctx->fd, &ctx->recvBuf, TESTP_HEADER_SIZE);
		if (ret < 0) {
			TESTP_LOG("_testpRecv", 0, "sceDfMgrRecv() failed (0x%08x)\n", ret);
			return 0;
		}
		ret = sceDfMgrRecv(ctx->fd, ctx->recvBuf.raw + TESTP_HEADER_SIZE,
				   (size_t)(arg - (int)TESTP_HEADER_SIZE));
		if (ret < 0) {
			TESTP_LOG("_testpRecv", 0, "sceDfMgrRecv() failed (0x%08x)\n", ret);
			return 0;
		}

		if (ctx->recvBuf.hdr.cmd == TESTP_CMD_ECHO_REQ) {
			memcpy(&ctx->sendBuf, &ctx->recvBuf, TESTP_HEADER_SIZE);
			ctx->sendBuf.hdr.cmd = ctx->recvBuf.hdr.cmd + 1U;
			ret = sceDfMgrReqSend(ctx->fd);
			if (ret < 0)
				TESTP_LOG("_testpEchoCmdHandler", 0,
					  "sceDfMgrReqSend() failed (0x%08x)\n", ret);
		} else if (ctx->recvBuf.hdr.cmd == TESTP_CMD_RTT_REQ) {
			uint32_t pktSize = SceDeci4pDfMgrForDebugger_CACAB5F9(&ctx->recvBuf);
			uint32_t outSize;
			uint32_t off;

			memcpy(&ctx->sendBuf, &ctx->recvBuf, pktSize);
			ctx->sendBuf.hdr.cmd = ctx->recvBuf.hdr.cmd + 1U;

			outSize = SceDeci4pDfMgrForDebugger_CACAB5F9(&ctx->sendBuf);
			off = ctx->sendBuf.hdr.arg0;
			if (off <= outSize - 8U) {
				uint32_t *slot = (uint32_t *)(void *)(ctx->sendBuf.raw + off);
				slot[0] = 0x80000000U;
				slot[1] = sceKernelGetSystemTimeLowForDriver();
				ctx->sendBuf.hdr.arg0 = off + 8U;
				ctx->sendBuf.hdr.arg1 += 1U;
			}

			ret = sceDfMgrReqSend(ctx->fd);
			if (ret < 0)
				TESTP_LOG("_testpRttCmdHandler", 0,
					  "sceDfMgrReqSend() failed (0x%08x)\n", ret);
		} else if (ctx->recvBuf.hdr.cmd == TESTP_CMD_TRANSFER_REQ) {
			uint32_t totalSize;

			TESTP_LOG("_testpTransferCmdHandler", 0, "size = 0x%x\n",
				  ctx->recvBuf.hdr.arg0);
			TESTP_LOG("_testpTransferCmdHandler", 0, "count = %d\n",
				  ctx->recvBuf.hdr.arg1);
			TESTP_LOG("_testpTransferCmdHandler", 0, "delay = %d\n",
				  ctx->recvBuf.hdr.arg2);

			totalSize = ctx->recvBuf.hdr.arg0 + TESTP_TRANSFER_HDR_SIZE;
			memcpy(&ctx->sendBuf, &ctx->recvBuf, totalSize);
			SceDeci4pDfMgrForDebugger_6D26CC56(&ctx->sendBuf, totalSize);
			ctx->sendBuf.hdr.arg2 = 1U;
			ctx->sendBuf.hdr.cmd = ctx->recvBuf.hdr.cmd + 1U;

			ret = sceDfMgrReqSend(ctx->fd);
			if (ret < 0)
				TESTP_LOG("_testpTransferCmdHandler", 0,
					  "sceDfMgrReqSend() failed (0x%08x)\n", ret);
		} else {
			TESTP_LOG("_testpRecv", 0, "TESTP unknown CMD 0x%08x\n",
				  ctx->recvBuf.hdr.cmd);
		}
		return 0;

	case TESTP_EVENT_READ_DONE:
	case TESTP_EVENT_CONNECT:
		return 0;

	case TESTP_EVENT_SEND: {
		uint32_t pktSize = SceDeci4pDfMgrForDebugger_CACAB5F9(&ctx->sendBuf);

		if (ctx->sendBuf.hdr.cmd == TESTP_CMD_RTT_REP) {
			uint32_t off = ctx->sendBuf.hdr.arg0;
			if (off <= pktSize - 8U) {
				uint32_t *slot = (uint32_t *)(void *)(ctx->sendBuf.raw + off);
				slot[0] = 0x800000FFU;
				slot[1] = sceKernelGetSystemTimeLowForDriver();
				ctx->sendBuf.hdr.arg0 = off + 8U;
				ctx->sendBuf.hdr.arg1 += 1U;
				pktSize = SceDeci4pDfMgrForDebugger_CACAB5F9(&ctx->sendBuf);
			}
		}

		ret = sceDfMgrSend(ctx->fd, &ctx->sendBuf, pktSize);
		if (ret < 0)
			TESTP_LOG("_testpSend", 0, "sceDfMgrSend() failed (0x%08x)\n", ret);
		return 0;
	}

	case TESTP_EVENT_WRITE_DONE:
		if (ctx->sendBuf.hdr.cmd != TESTP_CMD_TRANSFER_REP)
			return 0;
		if (ctx->sendBuf.hdr.arg1 != 0U &&
		    ctx->sendBuf.hdr.arg1 <= ctx->sendBuf.hdr.arg2) {
			return 0;
		}
		ctx->sendBuf.hdr.arg2 += 1U;
		if (ctx->recvBuf.hdr.arg2 != 0U)
			sceKernelDelayThread(ctx->recvBuf.hdr.arg2);
		ret = sceDfMgrReqSend(ctx->fd);
		if (ret < 0)
			TESTP_LOG("_testpWriteDone", 0, "sceDfMgrReqSend() failed (0x%08x)\n", ret);
		return 0;

	case TESTP_EVENT_ERROR:
		TESTP_LOG("testpHandler", 0, "error event 0x%x.\n", TESTP_EVENT_ERROR);
		return 0;

	default:
		TESTP_LOG("testpHandler", 0, "unknown event 0x%x.\n", event);
		return 0;
	}
}

int module_start(SceSize arglen, const void *argp)
{
	int i;

	if (sceKernelCheckDipsw(TESTP_DIPSW_ENABLE) == 0)
		return SCE_KERNEL_START_NO_RESIDENT;

	for (i = 0; i < TESTP_CHANNEL_COUNT; i++) {
		int fd;

		memset(&g_testpCtx[i], 0, sizeof(g_testpCtx[i]));
		memset(&g_testpParam[i], 0, sizeof(g_testpParam[i]));

		g_testpParam[i].size = sizeof(SceDeci4pDfMgrOpenParam);
		g_testpParam[i].protoId = 0x10000U + (uint32_t)i;
		g_testpParam[i].maxRecvSize = 0x01000000U;
		g_testpParam[i].maxSendSize = 0x00010000U;
		g_testpParam[i].flags = 0U;
		g_testpParam[i].version = (i == 0) ? 0x0101U : 0x0201U;
		strncpy(g_testpParam[i].name, "TESTP", sizeof(g_testpParam[i].name));

		fd = sceDfMgrOpen(testpHandler, &g_testpParam[i], &g_testpCtx[i]);
		if (fd < 0) {
			TESTP_LOG("_testpInit", 0, "sceDfMgrOpen() failed (0x%08x)\n", fd);
			return SCE_KERNEL_START_FAILED;
		}
		g_testpCtx[i].fd = fd;
	}

	return SCE_KERNEL_START_SUCCESS;
}
