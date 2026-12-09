/*
 * ScePdWlanBtLab (3.65 factory reset image)
 *
 * Self-contained Marvell 8787 ("Robin") WLAN/Bluetooth manufacturing RF-lab
 * SDIO kernel driver for NGP/kermit.
 */

#include "pd_common.h"

/* Module-specific error codes */
#define SCE_PD_WLANBTLAB_ERROR_INVALID_ARG  ((int)0x80EF1001U)
#define SCE_WLANBT_ERROR_BUSY               ((int)0x80418002U)
#define SCE_WLANBT_ERROR_IO_TIMEOUT         ((int)0x80418004U)
#define SCE_WLANBT_ERROR_NO_MEMORY          ((int)0x80418005U)
#define SCE_WLANBT_ERROR_NO_DEVICE          ((int)0x80418007U)
#define SCE_KERNEL_ERROR_WAIT_TIMEOUT       ((int)0x80028005U)

/* SDIO / Marvell 8787 (Robin) constants */
#define MARVELL_SDIO_VENDOR_ID              0x02DFU
#define MARVELL_SDIO_FUNC_WLAN              0x9119U
#define MARVELL_SDIO_FUNC_BT                0x911AU
#define ROBIN_SDIO_SUBINTR_BASE             222
#define ROBIN_HOSTCMD_MFG                   0x0040U
#define ROBIN_SDIO_TYPE_DATA                0U
#define ROBIN_SDIO_TYPE_CMD                 1U
#define ROBIN_FW_READY_MAGIC                ((SceInt16)0xFEDCU)
#define ROBIN_OTP_MAGIC                     0xC5C01688U
#define ROBIN_MAC_REG_BASE                  0x8000A000U

/* External Robin FP57_MFG firmware images (provided by payloads.S) */
extern const SceUInt8 g_wlanbtMfgAxFw[];
extern const SceUInt8 g_wlanbtMfgAxFwEnd[];
extern const SceUInt8 g_wlanbtMfgWxFw[];
extern const SceUInt8 g_wlanbtMfgWxFwEnd[];

/* Kernel fast-mutex & heap option structs */
typedef struct SceKernelFastMutex {
	SceUInt32 data[16];
} SceKernelFastMutex;

typedef struct SceKernelHeapCreateOpt {
	SceSize size;
	SceUInt32 attr;
	SceUInt32 field[5];
} SceKernelHeapCreateOpt;

typedef struct SceKernelHeapAllocOpt {
	SceSize size;
	SceUInt32 attr;
	SceUInt32 align;
	SceUInt32 reserved[2];
} SceKernelHeapAllocOpt;

/* SceSdifForDriver structures */
typedef struct SceSdifSdioMatchId {
	SceInt32 vendorId;
	SceInt32 deviceId;
	SceInt32 funcClass;
} SceSdifSdioMatchId;

typedef struct SceSdifHostCtx {
	SceUInt8 hostState[0xD34];
	SceUInt8 isWxChip;
} SceSdifHostCtx;

typedef struct SceSdifFuncCtx {
	SceUInt32 header[3];
	SceInt32 funcNum;
} SceSdifFuncCtx;

/* Marvell SDIO Host Command / Response packet header (24 bytes) */
typedef struct ScePdWlanBtLabCmdPkt {
	SceUInt16 sdioLen;
	SceUInt16 sdioType;
	SceUInt16 hostCmdCode;
	SceUInt16 hostCmdSize;
	SceUInt16 seqNum;
	SceUInt16 result;
	SceUInt32 mfgCmd;
	SceUInt32 action;
	SceUInt32 mfgError;
	SceUInt8 payload[4];
} ScePdWlanBtLabCmdPkt;

/* Forward declarations for internal driver state */
struct ScePdWlanBtLabDevice;
struct ScePdWlanBtLabSdioCtx;

typedef void (*ScePdWlanBtLabRxCallback)(struct ScePdWlanBtLabDevice *dev,
					 SceUInt32 arg1, SceUInt32 arg2,
					 SceUInt32 arg3, SceUInt32 arg4,
					 SceUInt32 arg5);

typedef struct ScePdWlanBtLabDevice {
	SceUInt32 header[9];
	ScePdWlanBtLabRxCallback rxCallback;
	SceUInt32 body[34];
	SceUInt32 state;
	SceUInt32 tail[2];
	struct ScePdWlanBtLabDevice *self;
	struct ScePdWlanBtLabSdioCtx *sdio;
} ScePdWlanBtLabDevice;

typedef struct ScePdWlanBtLabSdioCtx {
	ScePdWlanBtLabDevice *dev;
	SceUInt16 cmdSeq;
	SceUInt16 cmdSeqPad;
	SceKernelFastMutex cmdMutex;
	SceUID cmdEventFlag;
	SceUID intrThreadId;
	SceUID intrEventFlag;
	SceSdifHostCtx *sdioHost;
	SceSdifFuncCtx *wlanFunc;
	SceInt32 subIntrId;
	SceUInt32 ioPort;
	SceUInt8 *cmdBuf;
	void *respBuf;
	SceSize respSize;
	SceUID heapUid;
	void *txBuf;
	SceUInt8 *rxBuf;
	SceUInt16 rdPortIdx;
	SceUInt16 wrPortIdx;
	SceUInt16 rdBitmap;
	SceUInt16 wrBitmap;
	SceUInt32 mpaReserved0[2];
	SceUInt32 mpaRxLen;
	SceUInt32 mpaRxPktCount;
	SceUInt16 mpaRxPorts;
	SceUInt16 mpaRxStartPort;
	SceUInt32 mpaReserved1[9];
	SceUInt32 mpaRxBufSize;
	SceUInt32 mpaReserved2;
} ScePdWlanBtLabSdioCtx;

typedef struct ScePdWlanBtLabDriver {
	ScePdWlanBtLabDevice dev;
	ScePdWlanBtLabSdioCtx sdio;
} ScePdWlanBtLabDriver;

/* User-space parameter structs for ScePdWlanBtLab syscalls */
typedef struct ScePdBtRegParam {
	SceUInt32 addr;
	SceUInt32 val;
} ScePdBtRegParam;

typedef struct ScePdBtPcmParam {
	SceUInt32 param0;
	SceUInt32 param1;
	SceUInt32 param2;
} ScePdBtPcmParam;

typedef struct ScePdBtRxStats {
	SceUInt32 totalRxCount;
	SceUInt32 totalPackets;
	SceUInt32 headerErr;
	SceUInt32 crcErr;
	SceUInt32 goodPackets;
	SceUInt32 syncErr;
	SceUInt32 rssiAvg;
	SceUInt32 payloadOk;
	SceUInt32 payloadErr;
	SceUInt32 totalBits;
	SceUInt32 errorBits;
	float per;
	float ber;
} ScePdBtRxStats;

typedef struct ScePdBtRxUserParam {
	SceUInt32 rxChannel;
	SceUInt32 pktSpec;
	SceUInt32 pattern;
	SceInt32 payloadLen;
	SceUInt32 whitening;
	SceUInt8 bdAddr[6];
	SceUInt8 pad[2];
} ScePdBtRxUserParam;

typedef struct ScePdBtRxCmd {
	SceUInt32 rxChannel;
	SceUInt32 pktType;
	SceUInt32 pattern;
	SceUInt32 payloadLen;
	SceUInt32 whitening;
	SceUInt8 bdAddr[6];
	SceUInt8 pad[2];
} ScePdBtRxCmd;

typedef struct ScePdBtTxUserParam {
	SceUInt32 pktSpec;
	SceUInt32 pattern;
	SceInt32 payloadLen;
	SceUInt32 reserved;
	SceUInt32 txChannel;
	SceUInt32 hopMode;
	SceUInt32 whitening;
	SceUInt32 txPower;
} ScePdBtTxUserParam;

typedef struct ScePdBtTxAfhUserParam {
	SceUInt32 pktSpec;
	SceUInt32 pattern;
	SceInt32 payloadLen;
	SceUInt32 reserved;
	SceUInt32 txChannel;
	SceUInt32 hopMode;
	SceUInt8 afhMap[10];
	SceUInt8 pad[2];
} ScePdBtTxAfhUserParam;

typedef struct ScePdBtTxCmd {
	SceUInt32 enable;
	SceUInt32 pktType;
	SceUInt32 pattern;
	SceUInt32 payloadLen;
	SceUInt32 txSlot;
	SceUInt32 txChannel;
	SceUInt32 hopMode;
	SceUInt32 whitening;
	SceUInt32 txPower;
	SceUInt8 afhMap[10];
	SceUInt8 pad[2];
} ScePdBtTxCmd;

typedef struct ScePdWlanTxFrameUserParam {
	SceUInt32 rate;
	SceUInt32 pattern;
	SceUInt32 preamble;
	SceUInt32 length;
} ScePdWlanTxFrameUserParam;

typedef struct ScePdWlanTxFrameCmd {
	SceUInt32 enable;
	SceUInt32 rate;
	SceUInt32 pattern;
	SceUInt16 shortPreamble;
	SceUInt16 sifsVal;
	SceUInt32 length;
	SceUInt32 mode;
	SceUInt32 reserved[7];
	SceInt32 flag;
	SceUInt32 tail;
} ScePdWlanTxFrameCmd;

typedef struct ScePdWlanRxStats {
	SceUInt32 rxCount;
	SceUInt32 multicastCount;
	SceUInt32 errorCount;
	float per;
} ScePdWlanRxStats;

typedef struct ScePdWlanRxUserParam {
	SceUInt32 words[5];
	SceUInt8 bssid[6];
	SceUInt8 pad[2];
} ScePdWlanRxUserParam;

typedef struct ScePdWlanRxCmd {
	SceUInt32 words[5];
	SceUInt8 bssid[6];
	SceUInt8 pad[2];
	SceUInt32 mode;
	SceUInt32 reserved[8];
} ScePdWlanRxCmd;

typedef struct ScePdWlanTxContUserParam {
	SceUInt32 words[9];
	SceUInt8 addr[6];
	SceUInt8 pad[2];
} ScePdWlanTxContUserParam;

typedef struct ScePdWlanTxContCmd {
	SceUInt32 words[9];
	SceUInt8 addr[6];
	SceUInt8 pad[2];
	SceUInt32 reserved;
} ScePdWlanTxContCmd;

typedef struct ScePdWlanOtpCmd {
	SceUInt32 magic;
	SceUInt32 flag;
	SceUInt32 offset;
	SceUInt32 length;
	SceUInt32 data[32];
} ScePdWlanOtpCmd;

typedef struct ScePdWlanVersionInfo {
	SceUInt32 structSize;
	SceUInt32 fwVersion[2];
	SceUInt16 chipInfo[6];
	SceUInt8 rfInfo0[3];
	SceUInt8 rfInfo1[3];
	SceUInt8 pad[2];
} ScePdWlanVersionInfo;

typedef struct ScePdWlanCalParam {
	SceUInt8 b0;
	SceUInt8 b1;
	SceUInt16 h2;
	SceUInt8 b4;
	SceUInt8 b5;
	SceUInt8 b6;
	SceUInt8 b7;
	SceUInt8 b8;
	SceUInt8 b9;
	SceUInt8 pad[2];
} ScePdWlanCalParam;

/* Imported kernel driver APIs */
extern SceUID sceKernelCreateHeap(const char *name, SceSize size, SceKernelHeapCreateOpt *opt);
extern int sceKernelDeleteHeap(SceUID uid);
extern void *sceKernelAllocHeapMemoryWithOption(SceUID uid, SceSize size, SceKernelHeapAllocOpt *opt);
extern int sceKernelFreeHeapMemory(SceUID uid, void *ptr);

extern int sceKernelRegisterSubIntrHandler(int intrCode, int subIntrCode, const char *name,
					   int (*handler)(int subIntrCode, void *arg), void *arg);
extern int sceKernelReleaseSubIntrHandler(int intrCode, int subIntrCode);
extern int sceKernelEnableSubIntr(int intrCode, int subIntrCode);

extern SceUID sceKernelCreateEventFlag(const char *name, SceUInt32 attr, SceUInt32 initPattern, void *opt);
extern int sceKernelDeleteEventFlag(SceUID uid);
extern int sceKernelSetEventFlag(SceUID uid, SceUInt32 bitPattern);
extern int sceKernelWaitEventFlag(SceUID uid, SceUInt32 bitPattern, SceUInt32 waitMode,
				  SceUInt32 *resultPat, SceUInt32 *timeout);
extern int sceKernelInitializeFastMutex(SceKernelFastMutex *mutex, const char *name,
					SceUInt32 attr, void *opt);
extern int sceKernelFinalizeFastMutex(SceKernelFastMutex *mutex);
extern int sceKernelLockFastMutex(SceKernelFastMutex *mutex);
extern int sceKernelUnlockFastMutex(SceKernelFastMutex *mutex);
extern SceUID sceKernelCreateThread(const char *name, int (*entry)(SceSize args, void *argp),
				    int initPriority, SceSize stackSize, SceUInt32 attr,
				    int cpuAffinityMask, void *opt);
extern int sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
extern int sceKernelWaitThreadEnd(SceUID thid, int *stat, SceUInt32 *timeout);
extern int sceKernelExitDeleteThread(int status);
extern int sceKernelDelayThread(SceUInt32 delay);
extern SceUInt64 sceKernelGetSystemTimeWide(void);

extern SceUID sceKernelRegisterSysEventHandler(const char *name,
					       int (*handler)(int resume, int eventId, void *args, void *opt),
					       void *args);
extern int sceKernelUnregisterSysEventHandler(SceUID uid);

extern int sceSysconCtrlDeviceReset(SceUInt32 device, SceUInt32 state);
extern int SceSysconForDriver_A2E85DB9(int enable);

extern int sceClockgenWlanBtClkEnable(void);
extern int sceClockgenWlanBtClkDisable(void);

extern int SceSdifForDriver_AABAA0F0(int slot, SceSdifHostCtx **hostOut);
extern SceSdifHostCtx *SceSdifForDriver_6A8235FC(int slot);
extern SceSdifFuncCtx *SceSdifForDriver_0C66E36F(SceSdifHostCtx *host, const SceSdifSdioMatchId *match);
extern int SceSdifForDriver_3428884D(SceSdifFuncCtx *func);
extern int sceSdioChangeBusSpeed(SceSdifHostCtx *host, int speed);
extern int sceSdioSetBlockLen(SceSdifFuncCtx *func, SceSize blockLen);
extern int sceSdioRead(SceSdifFuncCtx *func, SceUInt32 addr, SceSize len, void *buf, SceUInt32 flags);
extern int sceSdioWrite(SceSdifFuncCtx *func, SceUInt32 addr, SceSize len, const void *buf, SceUInt32 flags);

/* Initialized .data tables (exact 0x180 bytes matching original 0x810b3000..0x810b3180) */
static SceUInt32 g_btPacketTypeTable[3][4][6] = {
	{
		{  0,  3,  0, 10,  0, 14 },
		{  0,  4,  0, 11,  0, 15 },
		{  0, 20,  0, 26,  0, 30 },
		{  0, 24,  0, 27,  0, 31 },
	},
	{
		{  0,  0,  0,  0,  0,  0 },
		{  0,  5,  6,  7,  0,  0 },
		{  0,  0,  0,  0,  0,  0 },
		{  0,  0,  0,  0,  0,  0 },
	},
	{
		{  0,  0,  0,  0,  0,  0 },
		{  0,  0,  0,  7, 12, 13 },
		{  0,  0,  0, 22,  0, 28 },
		{  0,  0,  0, 23,  0, 29 },
	},
};

static SceUInt32 g_btMaxPayloadLenTable[4][6] = {
	{  0,  17,  0, 121,  0,  224 },
	{  0,  27,  0, 183,  0,  339 },
	{  0,  54,  0, 367,  0,  679 },
	{  0,  83,  0, 552,  0, 1021 },
};

/* Zero-initialized .bss globals (exact 0x1AC bytes matching original 0x810b3180..0x810b332c) */
static ScePdWlanBtLabDriver g_labDriver;
static SceSdifFuncCtx *g_wlanFunc;
static SceUInt32 g_ioPort;
static SceSdifHostCtx *g_sdioHost;
static SceUID g_resumeThreadId;
static SceInt32 g_suspendState;
static SceUInt8 g_chipRev;
static SceSdifFuncCtx *g_btFunc;
static SceInt32 g_resumeState;
static SceUID g_sysEventUid;

/* Forward declarations */
int ScePdWlanBtLabForDriver_6AF02769(void);
static int pdWlanBtLabInit(void);
static int pdWlanBtLabTerm(void);
static int pdWlanBtLabSuspend(void);
static int pdWlanBtLabResume(void);

static SceUInt32 pdWlanBtLabSwap32(SceUInt32 x)
{
	return ((x & 0x000000FFU) << 24) |
	       ((x & 0x0000FF00U) << 8) |
	       ((x & 0x00FF0000U) >> 8) |
	       ((x & 0xFF000000U) >> 24);
}

static SceUInt32 pdWlanBtLabGetAxFwSize(void)
{
	return (SceUInt32)(g_wlanbtMfgAxFwEnd - g_wlanbtMfgAxFw);
}

static const SceUInt8 *pdWlanBtLabGetAxFwChunk(SceUInt32 offset, SceUInt32 len)
{
	SceUInt32 total = pdWlanBtLabGetAxFwSize();
	if (offset > total || offset + len > total) {
		return NULL;
	}
	return &g_wlanbtMfgAxFw[offset];
}

static SceUInt32 pdWlanBtLabGetWxFwSize(void)
{
	return (SceUInt32)(g_wlanbtMfgWxFwEnd - g_wlanbtMfgWxFw);
}

static const SceUInt8 *pdWlanBtLabGetWxFwChunk(SceUInt32 offset, SceUInt32 len)
{
	SceUInt32 total = pdWlanBtLabGetWxFwSize();
	if (offset > total || offset + len > total) {
		return NULL;
	}
	return &g_wlanbtMfgWxFw[offset];
}

static int pdWlanBtLabResumeThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;

	ScePdWlanBtLabForDriver_6AF02769();
	pdWlanBtLabResume();
	g_resumeState = 2;
	return sceKernelExitDeleteThread(0);
}

static int pdWlanBtLabSysEventHandler(int resume, int eventId, void *args, void *opt)
{
	int ret;

	(void)args;
	(void)opt;

	if (resume == 0) {
		switch (eventId) {
		case 0x00000400:
			g_suspendState = 0;
			return 0;
		case 0x00000401:
			if (g_suspendState == 0) {
				g_suspendState = 1;
				ret = pdWlanBtLabSuspend();
				if (sceSysconCtrlDeviceReset(0x10U, 0U) >= 0 &&
				    SceSysconForDriver_A2E85DB9(0) >= 0) {
					sceClockgenWlanBtClkDisable();
				}
				g_suspendState = 2;
				return ret;
			}
			return 0;
		case 0x00000402:
			if (g_suspendState == 2) {
				g_suspendState = 0;
				return 0;
			}
			return SCE_WLANBT_ERROR_BUSY;
		default:
			return 0;
		}
	}

	if (resume == 1) {
		switch (eventId) {
		case 0x00100000:
			g_resumeState = 0;
			return 0;
		case 0x00100001:
			if (g_resumeState == 0) {
				g_resumeState = 1;
				ret = sceKernelCreateThread("robin_lab_wlanbt_resume",
							    pdWlanBtLabResumeThread,
							    62, 0x2000U, 0U, 0x80000, NULL);
				g_resumeThreadId = ret;
				if (ret < 0) {
					return ret;
				}
				ret = sceKernelStartThread(ret, 0U, NULL);
				return (ret < 0) ? ret : 0;
			}
			return 0;
		case 0x00100002:
			if (g_resumeState == 2) {
				g_resumeState = 0;
				return 0;
			}
			return SCE_WLANBT_ERROR_BUSY;
		default:
			return 0;
		}
	}

	return 0;
}

static int pdWlanBtLabSubIntrHandler(int subIntrCode, void *arg)
{
	ScePdWlanBtLabSdioCtx *ctx = (ScePdWlanBtLabSdioCtx *)arg;

	(void)subIntrCode;
	if (ctx == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}
	return sceKernelSetEventFlag(ctx->intrEventFlag, 1U);
}

static int pdWlanBtLabMarkReady(ScePdWlanBtLabDevice *dev)
{
	if (dev == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}
	dev->state = 3U;
	return 0;
}

static void pdWlanBtLabDispatchRxPacket(ScePdWlanBtLabSdioCtx *ctx,
					ScePdWlanBtLabDevice *dev,
					ScePdWlanBtLabCmdPkt *pkt,
					int *rxDataCount)
{
	if (pkt->sdioType == ROBIN_SDIO_TYPE_CMD) {
		if (pkt->result != 0U || pkt->mfgError != 0U) {
			sceKernelSetEventFlag(ctx->cmdEventFlag, 2U);
		} else {
			SceSize payloadLen = (SceSize)(pkt->hostCmdSize - 20U);
			ctx->respSize = payloadLen;
			memcpy(ctx->respBuf, pkt->payload, payloadLen);
			sceKernelSetEventFlag(ctx->cmdEventFlag, 1U);
		}
	} else if (pkt->sdioType == ROBIN_SDIO_TYPE_DATA) {
		if (rxDataCount != NULL) {
			(*rxDataCount)++;
		} else if (dev->rxCallback != NULL) {
			dev->rxCallback(dev, 0U, 0U, 4U, 0U, 0U);
		}
	}
}

static int pdWlanBtLabIntrThread(SceSize args, void *argp)
{
	SceUInt8 scratchRaw[64];
	SceUInt8 *scratch = (SceUInt8 *)(((uintptr_t)scratchRaw + 31U) & ~(uintptr_t)31U);
	ScePdWlanBtLabSdioCtx *ctx;
	SceUInt32 outBits;
	SceUInt32 timeout;
	int ret;

	(void)args;
	if (argp == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}

	ctx = *(ScePdWlanBtLabSdioCtx **)argp;

	for (;;) {
		do {
			outBits = 0U;
			timeout = 2000000U;
			ret = sceKernelWaitEventFlag(ctx->intrEventFlag, 1U, 5U, &outBits, &timeout);
			if (ret < 0 && ret != SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
				return ret;
			}
		} while ((outBits & 1U) == 0U);

		ret = sceSdioRead(ctx->wlanFunc, 0x80000000U, 40U, scratch, 0U);
		if (ret < 0) {
			return ret;
		}

		ctx->wrBitmap = (SceUInt16)((SceUInt32)scratch[6] | ((SceUInt32)scratch[7] << 8));
		if ((scratch[3] & 1U) != 0U) {
			SceUInt16 rdBitmap = (SceUInt16)((SceUInt32)scratch[4] | ((SceUInt32)scratch[5] << 8));
			ctx->rdBitmap = rdBitmap;

			while (rdBitmap != 0U) {
				SceUInt32 port;
				SceUInt32 rawLen;
				SceUInt32 alignedLen;
				ScePdWlanBtLabDevice *dev = ctx->dev;
				int doSingleRead = 0;

				if ((rdBitmap & 1U) != 0U) {
					port = 0U;
					rdBitmap &= 0xFFFEU;
					ctx->rdBitmap = rdBitmap;
				} else {
					SceUInt16 nextPort = ctx->rdPortIdx;
					if (((rdBitmap >> nextPort) & 1U) == 0U) {
						break;
					}
					port = (SceUInt32)(SceUInt8)nextPort;
					rdBitmap = (SceUInt16)(rdBitmap & ~(1U << port));
					ctx->rdBitmap = rdBitmap;
					nextPort = (SceUInt16)(nextPort + 1U);
					ctx->rdPortIdx = (nextPort == 16U) ? 1U : nextPort;
				}

				rawLen = (SceUInt32)scratch[(port * 2U) + 8U] |
					 ((SceUInt32)scratch[(port * 2U) + 9U] << 8);
				alignedLen = (rawLen + 255U) & 0x1FF00U;

				if (~ctx->ioPort >= port && alignedLen <= ~ctx->mpaRxLen) {
					if (port == 0U) {
						doSingleRead = 1;
					} else {
						int doFlush = 0;
						int isLastDataPort = ((rdBitmap & 0xFFFEU) == 0U);

						if (ctx->mpaRxPktCount == 0U) {
							if (isLastDataPort) {
								doSingleRead = 1;
							} else {
								ctx->mpaRxLen += alignedLen;
								ctx->mpaRxStartPort = (SceUInt16)port;
								ctx->mpaRxPorts |= (SceUInt16)(1U << ctx->mpaRxPktCount);
								ctx->mpaRxPktCount++;
								if (ctx->mpaRxPktCount == 8U ||
								    (ctx->rdPortIdx < ctx->mpaRxStartPort &&
								     (int)(ctx->rdPortIdx + 16U - ctx->mpaRxStartPort) > 7)) {
									doFlush = 1;
								}
							}
						} else if (ctx->mpaRxLen + alignedLen > ctx->mpaRxBufSize) {
							doFlush = 1;
							doSingleRead = 1;
						} else {
							SceUInt32 bitIdx;
							ctx->mpaRxLen += alignedLen;
							if ((SceUInt32)ctx->mpaRxStartPort <= port) {
								bitIdx = ctx->mpaRxPktCount;
							} else {
								bitIdx = ctx->mpaRxPktCount + 1U;
							}
							ctx->mpaRxPktCount++;
							ctx->mpaRxPorts |= (SceUInt16)(1U << bitIdx);
							if (ctx->mpaRxPktCount == 8U || isLastDataPort ||
							    (ctx->rdPortIdx < ctx->mpaRxStartPort &&
							     (int)(ctx->rdPortIdx + 16U - ctx->mpaRxStartPort) > 7)) {
								doFlush = 1;
							}
						}

						if (doFlush) {
							SceUInt32 mpaAddr = (ctx->ioPort | 0x1000U | ((SceUInt32)ctx->mpaRxPorts << 4)) +
									    (SceUInt32)ctx->mpaRxStartPort;
							int rdRet = sceSdioRead(ctx->wlanFunc, mpaAddr, ctx->mpaRxLen, ctx->rxBuf, 2U);
							if (rdRet >= 0) {
								SceUInt32 idx;
								SceUInt32 off = 0U;
								int dataCount = 0;

								for (idx = 0U; idx < ctx->mpaRxPktCount; idx++) {
									ScePdWlanBtLabCmdPkt *pkt = (ScePdWlanBtLabCmdPkt *)&ctx->rxBuf[off];
									pdWlanBtLabDispatchRxPacket(ctx, dev, pkt, &dataCount);
									off += ((SceUInt32)pkt->sdioLen + 255U) & 0x1FF00U;
								}
								if (dataCount != 0 && dev->rxCallback != NULL) {
									dev->rxCallback(ctx->dev, 0U, 0U, 4U, 0U, 0U);
								}
								ctx->mpaRxLen = 0U;
								ctx->mpaRxPktCount = 0U;
								ctx->mpaRxPorts = 0U;
								ctx->mpaRxStartPort = 0U;
							} else {
								doSingleRead = 0;
							}
						}
					}

					if (doSingleRead) {
						sceSdioRead(ctx->wlanFunc, ctx->ioPort + port, alignedLen, ctx->rxBuf, 2U);
						pdWlanBtLabDispatchRxPacket(ctx, dev, (ScePdWlanBtLabCmdPkt *)ctx->rxBuf, NULL);
					}
				}

				rdBitmap = ctx->rdBitmap;
			}
		}

		sceKernelEnableSubIntr(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId);
	}
}

static int pdWlanBtLabSdioInit(ScePdWlanBtLabSdioCtx *ctx)
{
	SceKernelHeapCreateOpt heapOpt;
	SceKernelHeapAllocOpt allocOpt;
	SceSdifSdioMatchId matchId;
	SceUInt8 regVal;
	SceUInt8 b0, b1, b2;
	int ret;

	if (ctx == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}

	ret = sceKernelCreateEventFlag("robin_lab_wlanbt_command_flg", 0U, 0U, NULL);
	if (ret < 0) {
		return ret;
	}
	ctx->cmdEventFlag = ret;

	ret = sceKernelInitializeFastMutex(&ctx->cmdMutex, "robin_lab_wlanbt_command_mtx", 0x2000U, NULL);
	if (ret < 0) {
		return ret;
	}

	memset(&heapOpt, 0, sizeof(heapOpt));
	heapOpt.size = sizeof(heapOpt);
	ret = sceKernelCreateHeap("robin_lab_wlanbt", 0x8000U, &heapOpt);
	if (ret < 0) {
		return ret;
	}
	ctx->heapUid = ret;

	memset(&allocOpt, 0, sizeof(allocOpt));
	allocOpt.size = sizeof(allocOpt);
	allocOpt.align = 32U;

	ctx->rxBuf = (SceUInt8 *)sceKernelAllocHeapMemoryWithOption(ctx->heapUid, 0x4000U, &allocOpt);
	if (ctx->rxBuf == NULL) {
		return SCE_WLANBT_ERROR_NO_MEMORY;
	}
	ctx->txBuf = sceKernelAllocHeapMemoryWithOption(ctx->heapUid, 0x2000U, &allocOpt);
	if (ctx->txBuf == NULL) {
		return SCE_WLANBT_ERROR_NO_MEMORY;
	}
	ctx->cmdBuf = (SceUInt8 *)sceKernelAllocHeapMemoryWithOption(ctx->heapUid, 0x1000U, &allocOpt);
	if (ctx->cmdBuf == NULL) {
		return SCE_WLANBT_ERROR_NO_MEMORY;
	}

	ctx->mpaRxBufSize = 0x4000U;
	ctx->rdPortIdx = 1U;
	ctx->wrPortIdx = 1U;

	ctx->sdioHost = SceSdifForDriver_6A8235FC(2);
	if (ctx->sdioHost == NULL) {
		return SCE_WLANBT_ERROR_NO_DEVICE;
	}

	matchId.vendorId = (SceInt32)MARVELL_SDIO_VENDOR_ID;
	matchId.deviceId = (SceInt32)MARVELL_SDIO_FUNC_WLAN;
	matchId.funcClass = -1;
	ctx->wlanFunc = SceSdifForDriver_0C66E36F(ctx->sdioHost, &matchId);
	if (ctx->wlanFunc == NULL) {
		return SCE_WLANBT_ERROR_NO_DEVICE;
	}

	ret = sceSdioRead(ctx->wlanFunc, 0x78U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b0 = regVal;

	ret = sceSdioRead(ctx->wlanFunc, 0x79U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b1 = regVal;

	ret = sceSdioRead(ctx->wlanFunc, 0x7AU, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b2 = regVal;

	ctx->ioPort = (SceUInt32)((SceInt32)(SceInt8)b0 |
				  ((SceInt32)(SceInt8)b1 << 8) |
				  ((SceInt32)(SceInt8)b2 << 16));

	regVal = 0xFFU;
	ret = sceSdioWrite(ctx->wlanFunc, 2U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}

	ret = sceKernelCreateEventFlag("robin_lab_wlanbt_interrupt", 0U, 0U, NULL);
	if (ret < 0) {
		return ret;
	}
	ctx->intrEventFlag = ret;

	ret = sceKernelCreateThread("robin_lab_wlanbt_interrupt", pdWlanBtLabIntrThread,
				    62, 0x2000U, 0U, 0x80000, NULL);
	if (ret < 0) {
		return ret;
	}
	ctx->intrThreadId = ret;

	ret = sceKernelStartThread(ctx->intrThreadId, sizeof(ctx), &ctx);
	if (ret < 0) {
		return ret;
	}

	ctx->subIntrId = ctx->wlanFunc->funcNum + 1;
	ret = sceKernelRegisterSubIntrHandler(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId,
					      "robin_lab_wlanbt_subintr",
					      pdWlanBtLabSubIntrHandler, ctx);
	if (ret < 0) {
		return ret;
	}

	ret = sceKernelEnableSubIntr(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId);
	if (ret < 0) {
		return ret;
	}

	return pdWlanBtLabMarkReady(ctx->dev);
}

static int pdWlanBtLabSdioTerm(ScePdWlanBtLabSdioCtx *ctx)
{
	SceUInt8 zero = 0U;
	int ret;

	if (ctx == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}

	ret = sceSdioWrite(ctx->wlanFunc, 2U, 1U, &zero, 1U);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelReleaseSubIntrHandler(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelWaitThreadEnd(ctx->intrThreadId, NULL, NULL);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelDeleteEventFlag(ctx->intrEventFlag);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelFreeHeapMemory(ctx->heapUid, ctx->cmdBuf);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelFreeHeapMemory(ctx->heapUid, ctx->txBuf);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelFreeHeapMemory(ctx->heapUid, ctx->rxBuf);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelDeleteHeap(ctx->heapUid);
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelFinalizeFastMutex(&ctx->cmdMutex);
	if (ret < 0) {
		return ret;
	}
	return sceKernelDeleteEventFlag(ctx->cmdEventFlag);
}

static int pdWlanBtLabSdioSuspend(ScePdWlanBtLabSdioCtx *ctx)
{
	SceUInt8 zero = 0U;
	int ret;

	if (ctx == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}

	ret = sceSdioWrite(ctx->wlanFunc, 2U, 1U, &zero, 1U);
	if (ret < 0) {
		return ret;
	}
	return sceKernelReleaseSubIntrHandler(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId);
}

static int pdWlanBtLabSdioResume(ScePdWlanBtLabSdioCtx *ctx)
{
	SceSdifSdioMatchId matchId;
	SceUInt8 regVal;
	SceUInt8 b0, b1, b2;
	int ret;

	if (ctx == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}

	ctx->sdioHost = SceSdifForDriver_6A8235FC(2);
	if (ctx->sdioHost == NULL) {
		return SCE_WLANBT_ERROR_NO_DEVICE;
	}

	matchId.vendorId = (SceInt32)MARVELL_SDIO_VENDOR_ID;
	matchId.deviceId = (SceInt32)MARVELL_SDIO_FUNC_WLAN;
	matchId.funcClass = -1;
	ctx->wlanFunc = SceSdifForDriver_0C66E36F(ctx->sdioHost, &matchId);
	if (ctx->wlanFunc == NULL) {
		return SCE_WLANBT_ERROR_NO_DEVICE;
	}

	ret = sceSdioRead(ctx->wlanFunc, 0x78U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b0 = regVal;

	ret = sceSdioRead(ctx->wlanFunc, 0x79U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b1 = regVal;

	ret = sceSdioRead(ctx->wlanFunc, 0x7AU, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b2 = regVal;

	ctx->ioPort = (SceUInt32)((SceInt32)(SceInt8)b0 |
				  ((SceInt32)(SceInt8)b1 << 8) |
				  ((SceInt32)(SceInt8)b2 << 16));

	regVal = 0xFFU;
	ret = sceSdioWrite(ctx->wlanFunc, 2U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}

	ctx->subIntrId = ctx->wlanFunc->funcNum + 1;
	ret = sceKernelRegisterSubIntrHandler(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId,
					      "robin_lab_wlanbt_subintr",
					      pdWlanBtLabSubIntrHandler, ctx);
	if (ret < 0) {
		return ret;
	}

	ret = sceKernelEnableSubIntr(ROBIN_SDIO_SUBINTR_BASE, ctx->subIntrId);
	if (ret < 0) {
		return ret;
	}

	return pdWlanBtLabMarkReady(ctx->dev);
}

static int pdWlanBtLabInit(void)
{
	memset(&g_labDriver, 0, sizeof(g_labDriver));
	g_labDriver.sdio.dev = &g_labDriver.dev;
	g_labDriver.dev.self = &g_labDriver.dev;
	g_labDriver.dev.sdio = &g_labDriver.sdio;
	return pdWlanBtLabSdioInit(&g_labDriver.sdio);
}

static int pdWlanBtLabTerm(void)
{
	return pdWlanBtLabSdioTerm(&g_labDriver.sdio);
}

static int pdWlanBtLabSuspend(void)
{
	return pdWlanBtLabSdioSuspend(&g_labDriver.sdio);
}

static int pdWlanBtLabResume(void)
{
	return pdWlanBtLabSdioResume(&g_labDriver.sdio);
}

static int pdWlanBtLabSendCmd(SceUInt32 cmdId, SceUInt32 action, void *buf,
			      SceSize size, SceSize *outSize)
{
	ScePdWlanBtLabSdioCtx *ctx = &g_labDriver.sdio;
	SceUInt32 outBits = 0U;
	int ret;

	sceKernelLockFastMutex(&ctx->cmdMutex);

	if ((buf == NULL && size != 0U) || size > 0xFECU || outSize == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ScePdWlanBtLabCmdPkt *pkt = (ScePdWlanBtLabCmdPkt *)ctx->cmdBuf;
		SceUInt16 hostCmdSize = (SceUInt16)(size + 20U);

		pkt->hostCmdCode = ROBIN_HOSTCMD_MFG;
		pkt->mfgCmd = cmdId;
		pkt->action = action;
		pkt->mfgError = 0U;
		pkt->hostCmdSize = hostCmdSize;
		pkt->seqNum = ctx->cmdSeq++;
		pkt->result = 0U;
		memcpy(pkt->payload, buf, size);
		pkt->sdioType = ROBIN_SDIO_TYPE_CMD;
		pkt->sdioLen = (SceUInt16)(size + 24U);

		*outSize = 0U;
		ctx->respBuf = buf;
		ctx->respSize = 0U;

		ret = sceSdioWrite(ctx->wlanFunc, ctx->ioPort, (SceSize)hostCmdSize + 4U, pkt, 2U);
		if (ret >= 0) {
			ret = sceKernelWaitEventFlag(ctx->cmdEventFlag, 3U, 5U, &outBits, NULL);
			if (ret >= 0) {
				if ((outBits & 2U) != 0U) {
					ret = SCE_WLANBT_ERROR_IO_TIMEOUT;
					*outSize = 0U;
				} else {
					*outSize = ctx->respSize;
				}
			}
		}
	}

	ctx->respBuf = NULL;
	ctx->respSize = 0U;
	sceKernelUnlockFastMutex(&ctx->cmdMutex);
	return ret;
}

static int pdWlanBtLabCmdBuf(SceUInt32 cmdId, SceUInt32 action, void *buf, SceSize size)
{
	SceSize outSize = size;

	if (buf == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}
	return pdWlanBtLabSendCmd(cmdId, action, buf, size, &outSize);
}

static int pdWlanBtLabCmdEmpty(SceUInt32 cmdId, SceUInt32 action)
{
	SceSize outSize = 0U;
	return pdWlanBtLabSendCmd(cmdId, action, NULL, 0U, &outSize);
}

static int pdWlanBtLabGetStructSize(SceUInt32 *outSize)
{
	if (outSize == NULL) {
		return SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	}
	*outSize = 24U;
	return 0;
}

static SceUInt32 pdWlanBtLabMapPayloadPattern(SceUInt32 pattern)
{
	switch (pattern) {
	case 1U: return 2U;
	case 2U: return 4U;
	case 3U: return 3U;
	case 4U: return 9U;
	case 5U: return 5U;
	case 6U:
	case 7U: return 6U;
	default: return 1U;
	}
}

/* =========================================================================
 * Module lifecycle & ScePdWlanBtLabForDriver exports
 * ========================================================================= */

int ScePdWlanBtLabForDriver_6AF02769(void)
{
	SceSdifSdioMatchId matchId;
	SceUInt8 regVal;
	SceUInt8 b0, b1, b2;
	SceUInt8 statusByte;
	SceUInt8 lenLo, lenHi;
	SceUInt32 fwSize;
	SceUInt32 offset;
	SceUInt32 retryCount;
	SceUInt32 alignedChunk;
	int ret;
	int outerTry, innerTry;

	g_sdioHost = NULL;
	g_wlanFunc = NULL;
	g_btFunc = NULL;
	g_ioPort = 0U;

	if (sceClockgenWlanBtClkEnable() >= 0) {
		sceKernelDelayThread(5000U);
		if (SceSysconForDriver_A2E85DB9(1) >= 0 &&
		    sceSysconCtrlDeviceReset(0x10U, 0U) >= 0) {
			sceKernelDelayThread(10000U);
			if (sceSysconCtrlDeviceReset(0x10U, 1U) >= 0) {
				sceKernelDelayThread(10000U);
			}
		}
	}

	ret = SceSdifForDriver_AABAA0F0(2, &g_sdioHost);
	if (ret < 0) {
		return ret;
	}

	matchId.vendorId = (SceInt32)MARVELL_SDIO_VENDOR_ID;
	matchId.deviceId = (SceInt32)MARVELL_SDIO_FUNC_WLAN;
	matchId.funcClass = -1;
	g_wlanFunc = SceSdifForDriver_0C66E36F(g_sdioHost, &matchId);
	if (g_wlanFunc == NULL) {
		return SCE_WLANBT_ERROR_NO_DEVICE;
	}

	matchId.deviceId = (SceInt32)MARVELL_SDIO_FUNC_BT;
	g_btFunc = SceSdifForDriver_0C66E36F(g_sdioHost, &matchId);
	if (g_btFunc == NULL) {
		return SCE_WLANBT_ERROR_NO_DEVICE;
	}

	ret = sceSdioChangeBusSpeed(g_sdioHost, 2);
	if (ret < 0) {
		return ret;
	}

	ret = sceSdioSetBlockLen(g_wlanFunc, 0x100U);
	if (ret < 0) {
		return ret;
	}

	ret = SceSdifForDriver_3428884D(g_wlanFunc);
	if (ret < 0) {
		return ret;
	}

	ret = sceSdioRead(g_wlanFunc, 0x5CU, 1U, &g_chipRev, 1U);
	if (ret < 0) {
		return ret;
	}

	g_sdioHost->isWxChip = ((SceUInt32)((SceInt32)(SceInt8)g_chipRev - 0x30) <= 1U) ? 1U : 0U;

	ret = sceSdioRead(g_wlanFunc, 0x78U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b0 = regVal;

	ret = sceSdioRead(g_wlanFunc, 0x79U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b1 = regVal;

	ret = sceSdioRead(g_wlanFunc, 0x7AU, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	b2 = regVal;

	g_ioPort = (SceUInt32)((SceInt32)(SceInt8)b0 |
			       ((SceInt32)(SceInt8)b1 << 8) |
			       ((SceInt32)(SceInt8)b2 << 16));

	ret = sceSdioRead(g_wlanFunc, 1U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	regVal |= 0x3FU;
	ret = sceSdioWrite(g_wlanFunc, 1U, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}

	ret = sceSdioRead(g_wlanFunc, 0x6CU, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}
	regVal |= 0x10U;
	ret = sceSdioWrite(g_wlanFunc, 0x6CU, 1U, &regVal, 1U);
	if (ret < 0) {
		return ret;
	}

	statusByte = 0xFFU;
	ret = sceSdioWrite(g_wlanFunc, 2U, 1U, &statusByte, 1U);
	if (ret < 0) {
		return ret;
	}

	(void)sceKernelGetSystemTimeWide();

	switch (g_chipRev) {
	case '0':
	case '1':
		fwSize = pdWlanBtLabGetWxFwSize();
		break;
	case '@':
	case 'P':
		fwSize = pdWlanBtLabGetAxFwSize();
		break;
	default:
		return 0;
	}

	retryCount = 0U;
	offset = 0U;
	alignedChunk = 0U;

	for (;;) {
		int poll;
		SceUInt32 reqLen = 0U;
		const SceUInt8 *chunkPtr;

		for (poll = 100; poll > 0; poll--) {
			if (sceSdioRead(g_wlanFunc, 0x30U, 1U, &statusByte, 1U) < 0) {
				return SCE_WLANBT_ERROR_IO_TIMEOUT;
			}
			if ((statusByte & 9U) == 9U) {
				break;
			}
			sceKernelDelayThread(10U);
		}
		if (poll == 0) {
			return SCE_WLANBT_ERROR_IO_TIMEOUT;
		}

		if (offset >= fwSize) {
			break;
		}

		for (poll = 100; poll > 0; poll--) {
			ret = sceSdioRead(g_wlanFunc, 0x40U, 1U, &lenLo, 1U);
			if (ret < 0) {
				return ret;
			}
			ret = sceSdioRead(g_wlanFunc, 0x41U, 1U, &lenHi, 1U);
			if (ret < 0) {
				return ret;
			}
			reqLen = (SceUInt32)lenLo | ((SceUInt32)lenHi << 8);
			if (reqLen != 0U) {
				break;
			}
			sceKernelDelayThread(10U);
		}

		if (reqLen != 0U) {
			if (reqLen > 0x800U) {
				return SCE_WLANBT_ERROR_IO_TIMEOUT;
			}
			if ((reqLen & 1U) != 0U) {
				retryCount++;
				if (retryCount > 2U) {
					return SCE_WLANBT_ERROR_IO_TIMEOUT;
				}
				reqLen = 0U;
			} else {
				retryCount = 0U;
				if (reqLen >= fwSize - offset) {
					reqLen = fwSize - offset;
				}
				alignedChunk = (reqLen + 255U) & ~255U;
			}
		} else {
			retryCount = 0U;
			if (reqLen >= fwSize - offset) {
				reqLen = fwSize - offset;
			}
			alignedChunk = (reqLen + 255U) & ~255U;
		}

		switch (g_chipRev) {
		case '0':
		case '1':
			chunkPtr = pdWlanBtLabGetWxFwChunk(offset, reqLen);
			break;
		case '@':
		case 'P':
			chunkPtr = pdWlanBtLabGetAxFwChunk(offset, reqLen);
			break;
		default:
			return -1;
		}

		ret = sceSdioWrite(g_wlanFunc, g_ioPort, alignedChunk, chunkPtr, 2U);
		if (ret < 0) {
			return ret;
		}
		offset += reqLen;
	}

	(void)sceKernelGetSystemTimeWide();
	for (outerTry = 10; outerTry > 0; outerTry--) {
		for (innerTry = 10; innerTry > 0; innerTry--) {
			if (sceSdioRead(g_wlanFunc, 0x60U, 1U, &regVal, 1U) < 0 ||
			    sceSdioRead(g_wlanFunc, 0x61U, 1U, &statusByte, 1U) < 0) {
				break;
			}
			if ((SceInt16)((SceUInt32)regVal | ((SceUInt32)statusByte << 8)) == ROBIN_FW_READY_MAGIC) {
				return 0;
			}
			sceKernelDelayThread(10000U);
		}
	}

	return SCE_WLANBT_ERROR_IO_TIMEOUT;
}

int ScePdWlanBtLabForDriver_777794B1(void)
{
	return 0;
}

int module_start(SceSize args, const void *argp)
{
	int ret;

	(void)args;
	(void)argp;

	g_sysEventUid = -1;
	if (ScePdWlanBtLabForDriver_6AF02769() < 0 || pdWlanBtLabInit() < 0) {
		return SCE_KERNEL_START_NO_RESIDENT;
	}

	ret = sceKernelRegisterSysEventHandler("SceWlanBtLabRobin", pdWlanBtLabSysEventHandler, NULL);
	if (ret >= 0) {
		g_sysEventUid = ret;
		return SCE_KERNEL_START_SUCCESS;
	}
	return ret;
}

int module_stop(SceSize args, const void *argp)
{
	int ret;

	(void)args;
	(void)argp;

	if (g_sysEventUid >= 0) {
		ret = sceKernelUnregisterSysEventHandler(g_sysEventUid);
		if (ret < 0) {
			return ret;
		}
	}
	ret = pdWlanBtLabTerm();
	return (ret < 0) ? ret : SCE_KERNEL_STOP_SUCCESS;
}

/* =========================================================================
 * ScePdWlanBtLab user-callable syscall exports (62 functions)
 * ========================================================================= */

int ScePdWlanBtLab_D01B441F(void)
{
	int ret = pdWlanBtLabSuspend();
	if (sceSysconCtrlDeviceReset(0x10U, 0U) >= 0 &&
	    SceSysconForDriver_A2E85DB9(0) >= 0) {
		sceClockgenWlanBtClkDisable();
	}
	return ret;
}

int ScePdWlanBtLab_7511B47D(SceUInt32 *userOut0, SceUInt32 *userOut1, SceUInt32 param)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut0 == NULL || userOut1 == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = 0U;
		cmd[1] = 0U;
		cmd[2] = param;
		ret = pdWlanBtLabCmdBuf(0x2007U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut0, &cmd[0], sizeof(SceUInt32));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOut1, &cmd[1], sizeof(SceUInt32));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_AF6FE39E(SceUInt32 arg0, SceUInt32 arg1)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = arg0;
	cmd[1] = 0U;
	cmd[2] = arg1;
	ret = pdWlanBtLabCmdBuf(0x2007U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_D3E6A360(double *userOutPower)
{
	SceInt32 rawPower = 0;
	double powerDbm;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutPower == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x2017U, 0U, &rawPower, sizeof(rawPower));
		if (ret < 0) {
			powerDbm = 0.0;
		} else {
			powerDbm = (double)rawPower / 2.0;
		}
		ret = sceKernelCopyToUser(userOutPower, &powerDbm, sizeof(powerDbm));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_1220B001(SceUInt32 mode, double powerDbm)
{
	SceInt32 cmd[2];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = (SceInt32)(powerDbm + powerDbm);
	cmd[1] = (SceInt32)mode;
	ret = pdWlanBtLabCmdBuf(0x2017U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_A321F59A(SceUInt32 a0, SceUInt32 a1, SceUInt32 a2)
{
	SceUInt32 cmd[5];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = a0;
	cmd[1] = a1;
	cmd[2] = 0U;
	cmd[3] = a2;
	cmd[4] = 1U;
	ret = pdWlanBtLabCmdBuf(0x200CU, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_B44D3CC2(int enable)
{
	static const ScePdBtRegParam kEnableSeq[] = {
		{ 0x009U, 0x0DU }, { 0x14BU, 0x02U }, { 0x158U, 0x3EU },
		{ 0x14EU, 0x01U }, { 0x14FU, 0xFFU }, { 0x150U, 0x00U },
		{ 0x14CU, 0x00U }, { 0x14DU, 0x00U }, { 0x151U, 0x00U },
		{ 0x152U, 0x00U }, { 0x153U, 0x00U }, { 0x154U, 0x00U },
		{ 0x009U, 0x0EU },
	};
	static const ScePdBtRegParam kDisableSeq[] = {
		{ 0x009U, 0x0DU }, { 0x14BU, 0x00U }, { 0x158U, 0x3EU },
	};
	const ScePdBtRegParam *seq = (enable != 0) ? kEnableSeq : kDisableSeq;
	SceSize count = (enable != 0) ? (sizeof(kEnableSeq) / sizeof(kEnableSeq[0]))
				      : (sizeof(kDisableSeq) / sizeof(kDisableSeq[0]));
	SceSize i;
	int ret = 0;
	SceUInt32 state = sceSyscallEnter();

	for (i = 0U; i < count; i++) {
		ScePdBtRegParam reg = seq[i];
		ret = pdWlanBtLabCmdBuf(0x2002U, 1U, &reg, sizeof(reg));
		if (ret < 0) {
			break;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_A1770A7A(double powerDbm)
{
	SceInt32 cmd = (SceInt32)(powerDbm + powerDbm);
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdBuf(0x2019U, 1U, &cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_06EADBB9(ScePdBtRxStats *userOut)
{
	SceUInt32 raw[18];
	ScePdBtRxStats out;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		memset(raw, 0, sizeof(raw));
		memset(&out, 0, sizeof(out));
		ret = pdWlanBtLabCmdBuf(0x2031U, 0U, raw, sizeof(raw));
		if (ret >= 0) {
			out.totalRxCount = raw[0];
			out.totalPackets = raw[1];
			out.headerErr = raw[3];
			out.crcErr = raw[4];
			out.goodPackets = raw[5];
			out.syncErr = raw[2];
			out.rssiAvg = raw[7];
			out.payloadOk = raw[15];
			out.payloadErr = raw[17];
			out.totalBits = raw[12];
			out.errorBits = raw[13];

			if (raw[1] != 0U) {
				out.per = ((float)(raw[1] - raw[5]) * 100.0f) / (float)raw[1];
			} else {
				out.per = 0.0f;
			}

			if (raw[12] != 0U) {
				out.ber = ((float)raw[13] * 100.0f) / (float)raw[12];
			} else {
				out.ber = 0.0f;
			}

			ret = sceKernelCopyToUser(userOut, &out, sizeof(out));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_C88B24F7(const ScePdBtRxUserParam *userIn)
{
	ScePdBtRxUserParam kIn;
	ScePdBtRxCmd cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			SceUInt32 modType = (kIn.pktSpec >> 4) & 0x0FU;
			SceUInt32 slotType = kIn.pktSpec & 0x0FU;
			SceUInt32 pattern = kIn.pattern;
			SceUInt32 maxLen;
			SceUInt32 payloadLen;

			if (modType > 3U) {
				modType = 3U;
			}
			if (slotType > 5U) {
				slotType = 5U;
			}
			if (pattern > 7U) {
				pattern = 7U;
			}

			maxLen = g_btMaxPayloadLenTable[modType][slotType];
			if (kIn.payloadLen == -1) {
				payloadLen = maxLen;
			} else if (kIn.payloadLen < 0) {
				payloadLen = 0U;
			} else if ((SceUInt32)kIn.payloadLen < maxLen) {
				payloadLen = (SceUInt32)kIn.payloadLen;
			} else {
				payloadLen = maxLen;
			}

			cmd.rxChannel = kIn.rxChannel;
			cmd.pktType = g_btPacketTypeTable[0][modType][slotType];
			cmd.pattern = pdWlanBtLabMapPayloadPattern(pattern);
			cmd.payloadLen = payloadLen;
			cmd.whitening = kIn.whitening;
			memcpy(cmd.bdAddr, kIn.bdAddr, sizeof(cmd.bdAddr));
			cmd.pad[0] = 0U;
			cmd.pad[1] = 0U;

			ret = pdWlanBtLabCmdBuf(0x2031U, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_EB1B9B66(SceUInt32 enable, const ScePdBtTxUserParam *userIn)
{
	ScePdBtTxUserParam kIn;
	ScePdBtTxCmd cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			SceUInt32 modType = (kIn.pktSpec >> 4) & 0x0FU;
			SceUInt32 slotType = kIn.pktSpec & 0x0FU;
			SceUInt32 txSlot;
			SceUInt32 pattern = kIn.pattern;
			SceUInt32 tblIdx;
			SceUInt32 maxLen;
			SceUInt32 payloadLen;

			if (modType > 3U) {
				modType = 3U;
			}
			if (slotType <= 5U) {
				txSlot = (slotType + 1U) >> 1;
			} else {
				slotType = 5U;
				txSlot = 3U;
			}

			if (pattern > 7U) {
				pattern = 7U;
				tblIdx = 2U;
			} else if (pattern == 6U) {
				tblIdx = 1U;
			} else if (pattern == 7U) {
				tblIdx = 2U;
			} else {
				tblIdx = 0U;
			}

			maxLen = g_btMaxPayloadLenTable[modType][slotType];
			if (kIn.payloadLen == -1) {
				payloadLen = maxLen;
			} else if (kIn.payloadLen < 0) {
				payloadLen = 0U;
			} else if ((SceUInt32)kIn.payloadLen < maxLen) {
				payloadLen = (SceUInt32)kIn.payloadLen;
			} else {
				payloadLen = maxLen;
			}

			cmd.enable = enable;
			cmd.pktType = g_btPacketTypeTable[tblIdx][modType][slotType];
			cmd.pattern = pdWlanBtLabMapPayloadPattern(pattern);
			cmd.payloadLen = payloadLen;
			cmd.txSlot = txSlot;
			cmd.txChannel = kIn.txChannel;
			cmd.hopMode = kIn.hopMode;
			cmd.whitening = kIn.whitening;
			cmd.txPower = kIn.txPower;
			memset(cmd.afhMap, 0xFF, sizeof(cmd.afhMap));
			cmd.afhMap[9] = 0x7FU;

			ret = pdWlanBtLabCmdBuf(0x2030U, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_079AD8E0(ScePdBtRegParam *userInOut)
{
	ScePdBtRegParam kUser;
	ScePdBtRegParam cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userInOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kUser, userInOut, sizeof(kUser));
		if (ret >= 0) {
			cmd.addr = kUser.addr;
			ret = pdWlanBtLabCmdBuf(0x2002U, 0U, &cmd, sizeof(cmd));
			if (ret >= 0) {
				kUser.val = cmd.val;
				ret = sceKernelCopyToUser(userInOut, &kUser, sizeof(kUser));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_5A51DB4F(const ScePdBtRegParam *userIn)
{
	ScePdBtRegParam kUser;
	ScePdBtRegParam cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kUser, userIn, sizeof(kUser));
		if (ret >= 0) {
			cmd = kUser;
			ret = pdWlanBtLabCmdBuf(0x2002U, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_82530096(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdEmpty(0x2041U, 1U);

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_26503469(int enable, const ScePdBtPcmParam *userIn)
{
	ScePdBtPcmParam kIn;
	ScePdBtPcmParam cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			if (kIn.param2 > 0x30U) {
				kIn.param2 = 0x30U;
			} else if (kIn.param2 == 0U) {
				kIn.param2 = 1U;
			}

			if (kIn.param1 <= kIn.param2) {
				kIn.param1 = kIn.param2 + 1U;
			} else if (kIn.param1 >= 0x10000U) {
				kIn.param1 = 0xFFFFU;
			}

			if (kIn.param0 <= kIn.param1) {
				kIn.param0 = kIn.param1 + 1U;
			}
			if (kIn.param0 >= 0x10000U) {
				kIn.param0 = 0xFFFFU;
			}

			if (enable == 0) {
				ret = pdWlanBtLabCmdEmpty(0x2042U, 0U);
			} else {
				cmd = kIn;
				ret = pdWlanBtLabCmdBuf(0x2042U, 1U, &cmd, sizeof(cmd));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_E8137AA0(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdEmpty(0x2040U, 1U);

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_9F146A01(SceUInt32 *userOut)
{
	SceUInt32 raw = 0U;
	SceUInt32 out = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x201BU, 0U, &raw, sizeof(raw));
		if (ret >= 0) {
			out = (raw != 0U) ? 1U : 0U;
			ret = sceKernelCopyToUser(userOut, &out, sizeof(out));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_15D18558(const SceUInt32 *userIn)
{
	SceUInt32 kIn = 0U;
	SceUInt32 cmd = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			cmd = (kIn != 0U) ? 1U : 0U;
			ret = pdWlanBtLabCmdBuf(0x201BU, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_FF471F08(SceUInt32 enable, const ScePdBtTxAfhUserParam *userIn)
{
	ScePdBtTxAfhUserParam kIn;
	ScePdBtTxCmd cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			SceUInt32 modType = (kIn.pktSpec >> 4) & 0x0FU;
			SceUInt32 slotType = kIn.pktSpec & 0x0FU;
			SceUInt32 txSlot;
			SceUInt32 pattern = kIn.pattern;
			SceUInt32 tblIdx;
			SceUInt32 maxLen;
			SceUInt32 payloadLen;

			if (modType > 3U) {
				modType = 3U;
			}
			if (slotType <= 5U) {
				txSlot = (slotType + 1U) >> 1;
			} else {
				slotType = 5U;
				txSlot = 3U;
			}

			if (pattern > 7U) {
				pattern = 7U;
				tblIdx = 2U;
			} else if (pattern == 6U) {
				tblIdx = 1U;
			} else if (pattern == 7U) {
				tblIdx = 2U;
			} else {
				tblIdx = 0U;
			}

			maxLen = g_btMaxPayloadLenTable[modType][slotType];
			if (kIn.payloadLen == -1) {
				payloadLen = maxLen;
			} else if (kIn.payloadLen < 0) {
				payloadLen = 0U;
			} else if ((SceUInt32)kIn.payloadLen < maxLen) {
				payloadLen = (SceUInt32)kIn.payloadLen;
			} else {
				payloadLen = maxLen;
			}

			cmd.enable = enable;
			cmd.pktType = g_btPacketTypeTable[tblIdx][modType][slotType];
			cmd.pattern = pdWlanBtLabMapPayloadPattern(pattern);
			cmd.payloadLen = payloadLen;
			cmd.txSlot = txSlot;
			cmd.txChannel = kIn.txChannel;
			cmd.hopMode = kIn.hopMode;
			cmd.whitening = 0U;
			cmd.txPower = 0x7FU;
			memcpy(cmd.afhMap, kIn.afhMap, sizeof(cmd.afhMap));
			cmd.afhMap[9] &= 0x7FU;

			ret = pdWlanBtLabCmdBuf(0x2030U, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_3ACD4178(SceUInt32 *userOut0, SceUInt32 *userOut1)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut0 == NULL || userOut1 == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x100AU, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut0, &cmd[0], sizeof(SceUInt32));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOut1, &cmd[1], sizeof(SceUInt32));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_84895F3D(SceUInt32 channel)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = channel;
	cmd[1] = 0U;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x100AU, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_7E25CFAF(SceUInt32 *userOut)
{
	SceUInt32 cmd[2] = { 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x1006U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[0], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_F02D7FCA(SceUInt32 rate)
{
	SceUInt32 cmd[2];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = rate;
	cmd[1] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1006U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_5E31E682(SceUInt32 enable, SceUInt32 rate, SceUInt32 arg2, SceUInt32 arg3)
{
	SceUInt32 rateCmd[2] = { 0U, 0U };
	SceUInt32 txCmd[6] = { 0U, 0U, 0U, 0U, 0U, 0U };
	int ret = 0;
	SceUInt32 state = sceSyscallEnter();

	if (enable != 0U) {
		rateCmd[0] = rate;
		ret = pdWlanBtLabCmdBuf(0x1006U, 1U, rateCmd, sizeof(rateCmd));
		if (ret >= 0) {
			txCmd[0] = enable;
			txCmd[1] = 0U;
			txCmd[2] = arg2;
			txCmd[3] = arg3;
			txCmd[4] = 0U;
			txCmd[5] = 0U;
			ret = pdWlanBtLabCmdBuf(0x1009U, 1U, txCmd, sizeof(txCmd));
		}
	} else {
		ret = pdWlanBtLabCmdBuf(0x1009U, 1U, txCmd, sizeof(txCmd));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_D8004E2D(SceUInt32 enable)
{
	SceUInt32 cmd[6] = { 0U, 0U, 0U, 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable != 0U) {
		cmd[0] = enable;
		cmd[1] = 1U;
	}
	ret = pdWlanBtLabCmdBuf(0x1009U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_870DDC71(SceUInt32 enable)
{
	SceUInt32 cmd[2] = { 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (enable != 0U) {
		cmd[0] = enable;
	}
	ret = pdWlanBtLabCmdBuf(0x1017U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_214BE7FC(SceUInt32 *userOut)
{
	SceUInt32 cmd[2] = { 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x1019U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[0], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_6D248CFF(SceUInt32 val)
{
	SceUInt32 cmd[2];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = val;
	cmd[1] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1019U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_7D9C007B(SceUInt32 channel, SceUInt32 power, SceUInt32 modulation)
{
	SceUInt32 chanCmd[3] = { channel, 0U, 0U };
	SceUInt32 pwrCmd[6] = { 0U, 0U, 0U, 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdBuf(0x100AU, 1U, chanCmd, sizeof(chanCmd));
	if (ret >= 0) {
		pwrCmd[0] = power;
		pwrCmd[1] = modulation;
		ret = pdWlanBtLabCmdBuf(0x1033U, 1U, pwrCmd, sizeof(pwrCmd));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_EC60D3DA(SceUInt32 enable, const ScePdWlanTxFrameUserParam *userIn)
{
	ScePdWlanTxFrameUserParam kIn;
	ScePdWlanTxFrameCmd cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		if (enable != 0U) {
			ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
			if (ret < 0) {
				sceSyscallLeave(state);
				return ret;
			}
			cmd.enable = enable;
			cmd.rate = kIn.rate;
			cmd.pattern = kIn.pattern;
			if (kIn.preamble != 0xFFFFFFFFU) {
				kIn.preamble &= 0xFFU;
			}
			cmd.shortPreamble = (SceUInt16)kIn.preamble;
			cmd.sifsVal = 0x0600U;
			cmd.length = kIn.length;
			cmd.mode = 3U;
			cmd.flag = -1;
			cmd.tail = 0U;
		}
		ret = pdWlanBtLabCmdBuf(0x1026U, 1U, &cmd, sizeof(cmd));
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_E90CB7DA(void)
{
	SceUInt32 cmd[5] = { 0U, 0U, 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdBuf(0x102EU, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_DCACC05D(SceUInt32 *userOut)
{
	SceUInt32 cmd[2] = { 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x1034U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[0], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_90BED723(SceUInt32 val)
{
	SceUInt32 cmd[2];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = val;
	cmd[1] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1034U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_35DAF8AD(void)
{
	SceUInt32 cmd[4] = { 0U, 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdBuf(0x100FU, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_9DBFED20(ScePdWlanRxStats *userOut)
{
	SceUInt32 raw[4] = { 0U, 0U, 0U, 0U };
	ScePdWlanRxStats out;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&out, 0, sizeof(out));

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x1012U, 0U, raw, sizeof(raw));
		if (ret >= 0) {
			float errF;
			float mcastF;

			out.rxCount = raw[0];
			out.multicastCount = raw[1];
			out.errorCount = raw[2];
			errF = (float)out.errorCount;
			mcastF = (float)out.multicastCount;
			out.per = (errF / (errF + mcastF)) * 100.0f;

			ret = sceKernelCopyToUser(userOut, &out, sizeof(out));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_1742F0FC(const ScePdWlanRxUserParam *userIn)
{
	ScePdWlanRxUserParam kIn;
	ScePdWlanRxCmd cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));
	memset(&kIn, 0, sizeof(kIn));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			memcpy(cmd.words, kIn.words, sizeof(cmd.words));
			memcpy(cmd.bssid, kIn.bssid, sizeof(cmd.bssid));
			cmd.mode = 3U;
			ret = pdWlanBtLabCmdBuf(0x1021U, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_2B0D87A1(const ScePdWlanTxContUserParam *userIn)
{
	ScePdWlanTxContUserParam kIn;
	ScePdWlanTxContCmd cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));
	memset(&kIn, 0, sizeof(kIn));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			memcpy(cmd.words, kIn.words, sizeof(cmd.words));
			memcpy(cmd.addr, kIn.addr, sizeof(cmd.addr));
			ret = pdWlanBtLabCmdBuf(0x102FU, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_7FA5159C(SceUInt32 *userOut0, SceUInt32 *userOut1, SceUInt32 *userOut2)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut0 == NULL || userOut1 == NULL || userOut2 == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x1085U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut0, &cmd[0], sizeof(SceUInt32));
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOut1, &cmd[1], sizeof(SceUInt32));
				if (ret >= 0) {
					ret = sceKernelCopyToUser(userOut2, &cmd[2], sizeof(SceUInt32));
				}
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_D8A293CD(SceUInt32 a0, SceUInt32 a1, SceUInt32 a2)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = a0;
	cmd[1] = a1;
	cmd[2] = a2;
	ret = pdWlanBtLabCmdBuf(0x1085U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_A145EBE2(SceUInt8 *userMacOut)
{
	ScePdWlanOtpCmd cmd;
	SceUInt32 otpWords[32];
	SceUInt8 *otpBytes = (SceUInt8 *)otpWords;
	SceUInt32 i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(otpWords, 0, sizeof(otpWords));

	if (userMacOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		SceUInt32 innerState = sceSyscallEnter();
		memset(&cmd, 0, sizeof(cmd));
		cmd.magic = ROBIN_OTP_MAGIC;
		cmd.length = 0x80U;
		ret = pdWlanBtLabCmdBuf(0x1027U, 0U, &cmd, sizeof(cmd));
		if (ret >= 0) {
			memcpy(otpWords, cmd.data, sizeof(otpWords));
			for (i = 0U; i < 32U; i++) {
				otpWords[i] = pdWlanBtLabSwap32(otpWords[i]);
			}
		}
		sceSyscallLeave(innerState);

		if (ret >= 0) {
			ret = sceKernelCopyToUser(userMacOut, &otpBytes[0x0C], 6U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_C98944A0(const SceUInt8 *userMacIn)
{
	ScePdWlanOtpCmd cmd;
	SceUInt32 otpWords[32];
	SceUInt8 *otpBytes = (SceUInt8 *)otpWords;
	SceUInt32 i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(otpWords, 0, sizeof(otpWords));

	if (userMacIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		SceUInt32 innerState = sceSyscallEnter();
		memset(&cmd, 0, sizeof(cmd));
		cmd.magic = ROBIN_OTP_MAGIC;
		cmd.length = 0x80U;
		ret = pdWlanBtLabCmdBuf(0x1027U, 0U, &cmd, sizeof(cmd));
		if (ret >= 0) {
			memcpy(otpWords, cmd.data, sizeof(otpWords));
			for (i = 0U; i < 32U; i++) {
				otpWords[i] = pdWlanBtLabSwap32(otpWords[i]);
			}
		}
		sceSyscallLeave(innerState);

		if (ret >= 0) {
			ret = sceKernelCopyFromUser(&otpBytes[0x0C], userMacIn, 6U);
			if (ret >= 0) {
				innerState = sceSyscallEnter();
				memset(&cmd, 0, sizeof(cmd));
				cmd.magic = ROBIN_OTP_MAGIC;
				cmd.length = 0x80U;
				memcpy(cmd.data, otpWords, sizeof(otpWords));
				for (i = 0U; i < 32U; i++) {
					cmd.data[i] = pdWlanBtLabSwap32(cmd.data[i]);
				}
				ret = pdWlanBtLabCmdBuf(0x1027U, 1U, &cmd, sizeof(cmd));
				sceSyscallLeave(innerState);
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_095404C9(SceUInt32 regOff, SceUInt32 *userOut)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = (regOff & 0x0FFFU) | ROBIN_MAC_REG_BASE;
		ret = pdWlanBtLabCmdBuf(0x1001U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[1], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_EBE38FB3(SceUInt32 regOff, SceUInt32 val)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = (regOff & 0x0FFFU) | ROBIN_MAC_REG_BASE;
	cmd[1] = val;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1001U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_5917B15A(SceUInt32 reg, SceUInt8 *userOut)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = reg;
		ret = pdWlanBtLabCmdBuf(0x1003U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			SceUInt8 outByte = (SceUInt8)cmd[1];
			ret = sceKernelCopyToUser(userOut, &outByte, sizeof(outByte));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_7C3EC906(SceUInt32 reg, SceUInt32 val)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = reg;
	cmd[1] = val;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1003U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_ADBCD6E1(SceUInt32 reg, SceUInt8 *userOut)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = reg;
		ret = pdWlanBtLabCmdBuf(0x1002U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			SceUInt8 outByte = (SceUInt8)cmd[1];
			ret = sceKernelCopyToUser(userOut, &outByte, sizeof(outByte));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_BF240383(SceUInt32 reg, SceUInt32 val)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = reg;
	cmd[1] = val;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1002U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_91760002(SceUInt32 reg, SceUInt8 *userOut)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = reg;
		ret = pdWlanBtLabCmdBuf(0x1081U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			SceUInt8 outByte = (SceUInt8)cmd[1];
			ret = sceKernelCopyToUser(userOut, &outByte, sizeof(outByte));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_64EC7CA5(SceUInt32 reg, SceUInt32 val)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = reg;
	cmd[1] = val;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1081U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_C51EE253(SceUInt32 addr, SceUInt32 *userOut)
{
	SceUInt32 cmd[3] = { 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = addr;
		ret = pdWlanBtLabCmdBuf(0x1001U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[1], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_A9BDF0E7(SceUInt32 addr, SceUInt32 val)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = addr;
	cmd[1] = val;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1001U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_D42E3F07(SceUInt32 offset, SceUInt32 len, void *userOut)
{
	ScePdWlanOtpCmd cmd;
	SceUInt32 words;
	SceUInt32 i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		memset(&cmd, 0, sizeof(cmd));
		if ((len & 3U) != 0U || len > 0x80U) {
			ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
		} else {
			cmd.magic = ROBIN_OTP_MAGIC;
			cmd.offset = offset;
			cmd.length = len;
			ret = pdWlanBtLabCmdBuf(0x1027U, 0U, &cmd, sizeof(cmd));
			if (ret >= 0) {
				words = (len + 3U) >> 2;
				for (i = 0U; i < words; i++) {
					cmd.data[i] = pdWlanBtLabSwap32(cmd.data[i]);
				}
				ret = sceKernelCopyToUser(userOut, cmd.data, len);
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_FFD86BAB(SceUInt32 offset, SceUInt32 len, const void *userIn, SceUInt32 flag)
{
	ScePdWlanOtpCmd cmd;
	SceUInt32 words;
	SceUInt32 i;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		memset(&cmd, 0, sizeof(cmd));
		if ((len & 3U) != 0U || len > 0x80U) {
			ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
		} else {
			cmd.magic = ROBIN_OTP_MAGIC;
			cmd.flag = flag;
			cmd.offset = offset;
			cmd.length = len;
			ret = sceKernelCopyFromUser(cmd.data, userIn, len);
			if (ret >= 0) {
				words = (len + 3U) >> 2;
				for (i = 0U; i < words; i++) {
					cmd.data[i] = pdWlanBtLabSwap32(cmd.data[i]);
				}
				ret = pdWlanBtLabCmdBuf(0x1027U, 1U, &cmd, sizeof(cmd));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_E06FD4FC(ScePdWlanVersionInfo *userOut)
{
	ScePdWlanVersionInfo out;
	SceUInt32 verBuf[2] = { 0U, 0U };
	SceUInt16 chipBuf[8] = { 0U };
	SceUInt8 rfBuf[4] = { 0U, 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&out, 0, sizeof(out));

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabGetStructSize(&out.structSize);
		if (ret >= 0) {
			ret = pdWlanBtLabCmdBuf(0x102AU, 0U, verBuf, sizeof(verBuf));
			if (ret >= 0) {
				out.fwVersion[0] = verBuf[0];
				out.fwVersion[1] = verBuf[1];
				ret = pdWlanBtLabCmdBuf(0x101AU, 0U, chipBuf, sizeof(chipBuf));
				if (ret >= 0) {
					int i;
					for (i = 0; i < 6; i++) {
						out.chipInfo[i] = chipBuf[i];
					}
					rfBuf[0] = 0U;
					ret = pdWlanBtLabCmdBuf(0x1064U, 0U, rfBuf, sizeof(rfBuf));
					if (ret >= 0) {
						out.rfInfo0[0] = rfBuf[1];
						out.rfInfo0[1] = rfBuf[2];
						out.rfInfo0[2] = rfBuf[3];
						memset(rfBuf, 0, sizeof(rfBuf));
						rfBuf[0] = 1U;
						ret = pdWlanBtLabCmdBuf(0x1064U, 0U, rfBuf, sizeof(rfBuf));
						if (ret >= 0) {
							out.rfInfo1[0] = rfBuf[1];
							out.rfInfo1[1] = rfBuf[2];
							out.rfInfo1[2] = rfBuf[3];
							ret = sceKernelCopyToUser(userOut, &out, sizeof(out));
						}
					}
				}
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_4C2E6055(void)
{
	SceUInt32 cmd[3] = { 2U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = pdWlanBtLabCmdBuf(0x1002U, 0U, cmd, sizeof(cmd));
	if (ret >= 0) {
		SceUInt32 origVal = cmd[1];
		cmd[0] = 2U;
		cmd[1] = origVal & ~4U;
		cmd[2] = 0U;
		ret = pdWlanBtLabCmdBuf(0x1002U, 1U, cmd, sizeof(cmd));
		if (ret >= 0) {
			cmd[0] = 2U;
			cmd[1] = origVal & ~5U;
			cmd[2] = 0U;
			ret = pdWlanBtLabCmdBuf(0x1002U, 1U, cmd, sizeof(cmd));
			if (ret >= 0) {
				cmd[0] = 2U;
				cmd[1] = (origVal & ~5U) | 1U;
				cmd[2] = 0U;
				ret = pdWlanBtLabCmdBuf(0x1002U, 1U, cmd, sizeof(cmd));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_176AA269(SceUInt32 *userOut)
{
	SceUInt32 cmd[2] = { 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x1044U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[0], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_9F14D3BC(SceUInt32 val)
{
	SceUInt32 cmd[2];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = val;
	cmd[1] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1044U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_87FB097A(void *userOut, SceSize size)
{
	SceUInt8 cmd[0x200];
	SceSize copySize = (size < sizeof(cmd)) ? size : sizeof(cmd);
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(cmd, 0, sizeof(cmd));

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = pdWlanBtLabCmdBuf(0x103EU, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, cmd, copySize);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_934925FC(SceUInt32 a0, SceUInt32 a1, SceUInt32 *userOut)
{
	SceUInt32 cmd[4] = { 0U, 0U, 0U, 0U };
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		cmd[0] = a0;
		cmd[1] = a1;
		ret = pdWlanBtLabCmdBuf(0x1043U, 0U, cmd, sizeof(cmd));
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOut, &cmd[2], sizeof(SceUInt32));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_A62BDC10(SceUInt32 val)
{
	SceUInt32 cmd[3];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	cmd[0] = 0U;
	cmd[1] = val;
	cmd[2] = 0U;
	ret = pdWlanBtLabCmdBuf(0x1043U, 1U, cmd, sizeof(cmd));

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_A362D221(const ScePdWlanCalParam *userIn)
{
	ScePdWlanCalParam kIn;
	ScePdWlanCalParam cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));
	memset(&kIn, 0, sizeof(kIn));

	if (userIn == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userIn, sizeof(kIn));
		if (ret >= 0) {
			cmd.b0 = kIn.b0;
			cmd.b1 = kIn.b1;
			cmd.h2 = kIn.h2;
			cmd.b4 = kIn.b4;
			cmd.b5 = kIn.b5;
			cmd.b6 = kIn.b6;
			cmd.b7 = kIn.b7;
			cmd.b8 = kIn.b8;
			cmd.b9 = kIn.b9;
			ret = pdWlanBtLabCmdBuf(0x120FU, 1U, &cmd, sizeof(cmd));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdWlanBtLab_745C0445(ScePdWlanCalParam *userInOut)
{
	ScePdWlanCalParam kIn;
	ScePdWlanCalParam cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&cmd, 0, sizeof(cmd));
	memset(&kIn, 0, sizeof(kIn));

	if (userInOut == NULL) {
		ret = SCE_PD_WLANBTLAB_ERROR_INVALID_ARG;
	} else {
		ret = sceKernelCopyFromUser(&kIn, userInOut, sizeof(kIn));
		if (ret >= 0) {
			cmd.b0 = kIn.b0;
			ret = pdWlanBtLabCmdBuf(0x120FU, 0U, &cmd, sizeof(cmd));
			if (ret >= 0) {
				kIn.b0 = cmd.b0;
				kIn.b1 = cmd.b1;
				kIn.h2 = cmd.h2;
				kIn.b4 = cmd.b4;
				kIn.b5 = cmd.b5;
				kIn.b6 = cmd.b6;
				kIn.b7 = cmd.b7;
				kIn.b8 = cmd.b8;
				kIn.b9 = cmd.b9;
				ret = sceKernelCopyToUser(userInOut, &kIn, sizeof(kIn));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}
