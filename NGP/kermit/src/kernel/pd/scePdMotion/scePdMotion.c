/*
 * ScePdMotion - Factory peripheral diagnostic Motion / Barkley & Syscon wrapper (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW    0x1020D006U
#define SCE_KERNEL_ERROR_THREAD_RUNNING       ((int)0x80028029U)

#define SCE_PD_MOTION_ERROR_BAD_HEADER        ((int)0x80EE1C30U)
#define SCE_PD_MOTION_ERROR_BAD_SIZE          ((int)0x80EE1C40U)
#define SCE_PD_MOTION_ERROR_UNKNOWN           ((int)0x80EE1CFFU)

#define MOTION_FRAME_IO_SIZE                  59U
#define MOTION_UPDATE_CMD_SIZE                60U
#define MOTION_WAIT_TIMEOUT_US                5000000U

typedef struct ScePdMotionFrameBuf {
	SceUInt32 size;
	SceUInt8 data[128];
} ScePdMotionFrameBuf;

typedef struct ScePdMotionFrameIoCtx {
	SceUID evf;
	int status;
	ScePdMotionFrameBuf tx;
	ScePdMotionFrameBuf rx;
} ScePdMotionFrameIoCtx;

typedef struct ScePdMotionUpdateCtx {
	SceUID evf;
	int status;
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
} ScePdMotionUpdateCtx;

typedef struct ScePdMotionUpdateHeader {
	SceUInt8 majorVer;
	SceUInt8 minorVer;
	SceUInt16 reserved;
	SceUInt64 info;
	SceUInt16 checksum;
	SceUInt16 pad;
} ScePdMotionUpdateHeader;

typedef int (*SceMotionDevCallback)(int status, int arg1, int arg2, void *userArg);

extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size, void *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **base);
extern int sceKernelFreeMemBlock(SceUID uid);

extern SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount, void *opt);
extern int sceKernelLockMutex(SceUID uid, int lockCount, SceUInt32 *timeout);
extern int sceKernelUnlockMutex(SceUID uid, int unlockCount);
extern SceUID sceKernelCreateEventFlag(const char *name, SceUInt32 attr, SceUInt32 bits, void *opt);
extern int sceKernelSetEventFlag(SceUID uid, SceUInt32 bits);
extern int sceKernelWaitEventFlag(SceUID uid, SceUInt32 bits, SceUInt32 mode, SceUInt32 *outBits, SceUInt32 *timeout);
extern int sceKernelDeleteEventFlag(SceUID uid);
extern SceUID sceKernelCreateThread(const char *name, int (*entry)(SceSize, void *),
				    int initPriority, SceSize stackSize, SceUInt32 attr,
				    int cpuAffinityMask, void *opt);
extern int sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
extern int sceKernelExitThread(int status);
extern int sceKernelWaitThreadEnd(SceUID thid, int *stat, SceUInt32 *timeout);
extern int sceKernelDeleteThread(SceUID thid);
extern int sceKernelDelayThread(SceUInt32 usec);

extern void *memset(void *dst, int val, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);

extern int SceSysconForDriver_02350352(void);
extern int SceSysconForDriver_0D0B6D25(void);
extern int SceSysconForDriver_270B7B0B(void *buf, SceSize size);
extern int SceSysconForDriver_351946B0(SceUInt32 *outVal);
extern int sceSysconCtrlDeviceReset(int device, int reset);
extern int SceSysconForDriver_76506A57(int a0, int a1, void *buf, SceSize size);
extern int SceSysconForDriver_7DE84CE3(void);
extern int SceSysconForDriver_901D6CD4(int mode);
extern int SceSysconForDriver_9A7858B6(int a0, int a1, int a2, int a3);
extern int SceSysconForDriver_D01E64FC(SceUInt32 *outVal);
extern int SceSysconForDriver_F9584DC9(int a0, int a1, const void *buf, SceSize size);
extern int SceSysconForDriver_FD65FFCB(int a0, int a1, int a2, int a3);

extern int SceMotionDevForDriver_031AF7A1(void);
extern int sceMotionDevUpdateSendCommand(SceMotionDevCallback cb, const void *tx, void *rx, void *arg);
extern int SceMotionDevForDriver_85E3C678(void);
extern int sceMotionDevUpdateRestart(void);
extern int SceMotionDevForDriver_D7DA3DA7(void);
extern int SceMotionDevForDriver_DB89D1BF(SceMotionDevCallback cb, const ScePdMotionFrameBuf *tx,
					  ScePdMotionFrameBuf *rx, void *arg);
extern int sceMotionDevUpdateInit(void);
extern int SceMotionDevForDriver_FE6ECA41(SceUInt32 *outVal);

static SceUID g_fastCmdThread = -1;
static SceUID g_frameIoTxMutex = -1;
static SceUID g_fastCmdMutex = -1;

static ScePdMotionFrameIoCtx g_frameIoCtx;
static volatile int g_fastCmdStop;
static SceUInt32 g_fastCmdInterval;
static ScePdMotionUpdateCtx g_updateCtx;

static const int g_motionErrTable[100] = {
	0x00000000,         SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C15U,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C20U, (int)0x80EE1C21U,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C30U, (int)0x80EE1C31U,
	(int)0x80EE1C32U, (int)0x80EE1C33U, (int)0x80EE1C34U, (int)0x80EE1C35U,
	(int)0x80EE1C36U, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C40U, (int)0x80EE1C41U,
	(int)0x80EE1C42U, (int)0x80EE1C43U, (int)0x80EE1C44U, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C50U, (int)0x80EE1C51U,
	(int)0x80EE1C52U, (int)0x80EE1C53U, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN,
	SCE_PD_MOTION_ERROR_UNKNOWN, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C60U, (int)0x80EE1C61U,
	(int)0x80EE1C62U, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C64U, (int)0x80EE1C65U,
	(int)0x80EE1C66U, (int)0x80EE1C67U, SCE_PD_MOTION_ERROR_UNKNOWN, (int)0x80EE1C69U,
};

static int mapMotionStatusError(SceUInt8 code)
{
	SceUInt32 idx = (SceUInt8)(code - 6U);

	if (idx > 0x63U)
		return SCE_PD_MOTION_ERROR_UNKNOWN;
	return g_motionErrTable[idx];
}

static int frameIoCallback(int status, int arg1, int arg2, void *userArg)
{
	ScePdMotionFrameIoCtx *ctx = (ScePdMotionFrameIoCtx *)userArg;

	ctx->status = status;
	return sceKernelSetEventFlag(ctx->evf, 1U);
}

static int updateCmdCallback(int status, int arg1, int arg2, void *userArg)
{
	ScePdMotionUpdateCtx *ctx = (ScePdMotionUpdateCtx *)userArg;

	ctx->status = status;
	return sceKernelSetEventFlag(ctx->evf, 1U);
}

static int sendMotionUpdateCmd(const void *txBuf, void *rxBuf)
{
	SceUInt32 timeout;
	SceUInt32 outBits = 0;
	int res;

	g_updateCtx.evf = -1;
	g_updateCtx.status = -1;
	memset(g_updateCtx.tx, 0, sizeof(g_updateCtx.tx));
	memset(g_updateCtx.rx, 0, sizeof(g_updateCtx.rx));

	res = sceKernelCreateEventFlag("ScePdMotionUpdateCmdRecv", 0, 0, NULL);
	g_updateCtx.evf = res;
	if (res < 0)
		return res;

	memcpy(g_updateCtx.tx, txBuf, MOTION_UPDATE_CMD_SIZE);
	res = sceMotionDevUpdateSendCommand(updateCmdCallback, g_updateCtx.tx, g_updateCtx.rx, &g_updateCtx);
	if (res >= 0) {
		timeout = MOTION_WAIT_TIMEOUT_US;
		res = sceKernelWaitEventFlag(g_updateCtx.evf, 1U, 5U, &outBits, &timeout);
		if (res >= 0) {
			memcpy(rxBuf, g_updateCtx.rx, MOTION_UPDATE_CMD_SIZE);
			res = g_updateCtx.status;
		}
	}

	if (g_updateCtx.evf >= 0)
		sceKernelDeleteEventFlag(g_updateCtx.evf);
	return res;
}

static int fastCmdThreadMain(SceSize arglen, void *argp)
{
	SceUInt32 interval = g_fastCmdInterval;
	int res;

	for (;;) {
		int stop;

		res = SceSysconForDriver_0D0B6D25();
		if (res < 0)
			break;
		res = sceKernelLockMutex(g_fastCmdMutex, 1, NULL);
		if (res < 0)
			break;
		stop = g_fastCmdStop;
		res = sceKernelUnlockMutex(g_fastCmdMutex, 1);
		if (res < 0 || stop == 1)
			break;
		sceKernelDelayThread(interval);
	}

	sceKernelExitThread(1);
	return res;
}

int ScePdMotion_B1BE2227(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceMotionDevUpdateInit();

	if (res >= 0)
		res = sceMotionDevUpdateRestart();
	if (res >= 0)
		res = SceMotionDevForDriver_D7DA3DA7();

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_A2461AA1(int mode)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (mode == 0)
		res = SceMotionDevForDriver_031AF7A1();
	else if (mode == 1)
		res = SceMotionDevForDriver_85E3C678();
	else
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_9A033106(int reset)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceSysconCtrlDeviceReset(2, reset);

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_873DE07F(int a0, int a1, int a2, int a3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_9A7858B6(a0, a1, a2, a3);

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_54AA5646(void)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
	int res = sceMotionDevUpdateInit();

	if (res >= 0) {
		memset(tx, 0, sizeof(tx));
		memset(rx, 0, sizeof(rx));
		tx[0] = 0x80U;
		tx[1] = 0x02U;
		res = sendMotionUpdateCmd(tx, rx);
		if (res >= 0) {
			if (rx[0] != 0x80U) {
				res = SCE_PD_MOTION_ERROR_BAD_HEADER;
			} else if (rx[4] != 6U) {
				res = mapMotionStatusError(rx[4]);
			} else {
				res = sceMotionDevUpdateRestart();
				if (res >= 0)
					res = SceMotionDevForDriver_D7DA3DA7();
			}
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_614F57BD(void)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
	int res = sceMotionDevUpdateInit();

	if (res >= 0) {
		memset(tx, 0, sizeof(tx));
		memset(rx, 0, sizeof(rx));
		tx[0] = 0x80U;
		tx[1] = 0x02U;
		res = sendMotionUpdateCmd(tx, rx);
		if (res >= 0 && rx[4] != 6U)
			res = mapMotionStatusError(rx[4]);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_3E3E144C(void)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
	int res;

	memset(tx, 0, sizeof(tx));
	memset(rx, 0, sizeof(rx));
	tx[0] = 0x84U;
	tx[1] = 0x02U;
	res = sendMotionUpdateCmd(tx, rx);
	if (res >= 0) {
		if (rx[4] != 6U) {
			res = mapMotionStatusError(rx[4]);
		} else {
			res = sceMotionDevUpdateRestart();
			if (res >= 0)
				res = SceMotionDevForDriver_D7DA3DA7();
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_50D0D168(const SceUInt8 *txData, SceUInt8 *rxData)
{
	SceUInt32 timeout = 0;
	SceUInt32 outBits = 0;
	int res;
	SceUInt32 i;

	g_frameIoCtx.evf = -1;
	g_frameIoCtx.status = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	memset(&g_frameIoCtx.tx, 0, sizeof(g_frameIoCtx.tx));
	memset(&g_frameIoCtx.rx, 0, sizeof(g_frameIoCtx.rx));

	res = sceKernelCreateEventFlag("ScePdMotionFrameIoRecv", 0, 0, NULL);
	g_frameIoCtx.evf = res;
	if (res < 0)
		return res;

	g_frameIoCtx.tx.size = MOTION_FRAME_IO_SIZE;
	for (i = 0; i < MOTION_FRAME_IO_SIZE; i++)
		g_frameIoCtx.tx.data[i] = txData[i];

	res = SceMotionDevForDriver_DB89D1BF(frameIoCallback, &g_frameIoCtx.tx, &g_frameIoCtx.rx, &g_frameIoCtx);
	if (res >= 0) {
		timeout = MOTION_WAIT_TIMEOUT_US;
		res = sceKernelWaitEventFlag(g_frameIoCtx.evf, 1U, 5U, &outBits, &timeout);
		if (res >= 0) {
			for (i = 0; i < g_frameIoCtx.rx.size; i++)
				rxData[i] = g_frameIoCtx.rx.data[i];
			res = g_frameIoCtx.status;
		}
	}

	if (g_frameIoCtx.evf >= 0)
		sceKernelDeleteEventFlag(g_frameIoCtx.evf);
	return res;
}

int ScePdMotionForDriver_B90A6683(int mode)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_901D6CD4(mode);

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_89AA8436(SceUInt32 intervalUs)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 innerState = sceSyscallEnter();
	int res = SceSysconForDriver_901D6CD4(0);

	sceSyscallLeave(innerState);
	if (res >= 0) {
		if (g_fastCmdThread > 0) {
			res = SCE_KERNEL_ERROR_THREAD_RUNNING;
		} else {
			g_fastCmdThread = sceKernelCreateThread(
				"_int_fastcmd_thread", fastCmdThreadMain,
				0x10000100, 0x1000U, 0, 0x70000, NULL);
			if (g_fastCmdThread < 0) {
				res = g_fastCmdThread;
			} else {
				g_fastCmdInterval = intervalUs;
				res = sceKernelStartThread(g_fastCmdThread, 0, NULL);
			}
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_A3AB8C19(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = 0;

	if (g_fastCmdThread > 0) {
		res = sceKernelLockMutex(g_fastCmdMutex, 1, NULL);
		if (res >= 0) {
			g_fastCmdStop = 1;
			res = sceKernelUnlockMutex(g_fastCmdMutex, 1);
		}
		if (res >= 0)
			res = sceKernelWaitThreadEnd(g_fastCmdThread, NULL, NULL);
		if (res >= 0)
			res = sceKernelDeleteThread(g_fastCmdThread);
		if (res >= 0) {
			g_fastCmdThread = -1;
			g_fastCmdStop = 0;
			res = SceSysconForDriver_901D6CD4(1);
			if (res > 0)
				res = 0;
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotionForDriver_35F1A805(SceUInt32 *outVal)
{
	return SceMotionDevForDriver_FE6ECA41(outVal);
}

int module_start(SceSize argc, const void *args)
{
	g_frameIoTxMutex = sceKernelCreateMutex("__BarkleyFrameIoTx_mutex", 0x2000U, 0, NULL);
	if (g_frameIoTxMutex < 0)
		return SCE_KERNEL_START_NO_RESIDENT;
	g_fastCmdMutex = sceKernelCreateMutex("__SysconFastCmd_mutex", 0x2000U, 0, NULL);
	if (g_fastCmdMutex < 0)
		return SCE_KERNEL_START_NO_RESIDENT;
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdMotionForDriver_E264EB51(const ScePdMotionUpdateHeader *hdr)
{
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
	int res;

	memset(tx, 0, sizeof(tx));
	memset(rx, 0, sizeof(rx));
	tx[0] = 0x81U;
	tx[1] = 0x12U;
	tx[4] = 0x10U;
	tx[5] = hdr->majorVer;
	memcpy(&tx[6], &hdr->reserved, sizeof(hdr->reserved));
	memcpy(&tx[8], &hdr->info, sizeof(hdr->info));
	memcpy(&tx[16], &hdr->checksum, sizeof(hdr->checksum));
	tx[18] = hdr->minorVer;
	tx[19] = 0xFFU;

	res = sendMotionUpdateCmd(tx, rx);
	if (res >= 0 && rx[4] != 6U)
		res = mapMotionStatusError(rx[4]);
	return res;
}

int ScePdMotionForDriver_52EA0A91(SceUInt16 seqNo, const void *data, SceSize size)
{
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
	int res;

	memset(tx, 0, sizeof(tx));
	memset(rx, 0, sizeof(rx));
	if (size == 16U)
		tx[1] = 22U;
	else if (size == 32U)
		tx[1] = 38U;
	else
		return SCE_PD_MOTION_ERROR_BAD_SIZE;

	tx[0] = 0x82U;
	memcpy(&tx[4], &seqNo, sizeof(seqNo));
	memcpy(&tx[6], data, size);
	tx[38] = 0xFFU;
	tx[39] = 0xFFU;

	res = sendMotionUpdateCmd(tx, rx);
	if (res >= 0 && rx[4] != 6U)
		res = mapMotionStatusError(rx[4]);
	return res;
}

int ScePdMotionForDriver_416A9C23(void)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 tx[MOTION_UPDATE_CMD_SIZE];
	SceUInt8 rx[MOTION_UPDATE_CMD_SIZE];
	int res;

	memset(tx, 0, sizeof(tx));
	memset(rx, 0, sizeof(rx));
	tx[0] = 0x83U;
	tx[1] = 0x02U;
	res = sendMotionUpdateCmd(tx, rx);
	if (res >= 0 && rx[4] != 6U)
		res = mapMotionStatusError(rx[4]);

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_C6A2C401(SceUInt32 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 val = 0;
	int res;

	if (userVal == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceSysconForDriver_D01E64FC(&val);
		if (res >= 0)
			res = sceKernelCopyToUser(userVal, &val, sizeof(val));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_B1BB5DA7(void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[MOTION_FRAME_IO_SIZE];
	int res;

	memset(buf, 0, sizeof(buf));
	if (size != MOTION_FRAME_IO_SIZE || userBuf == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceSysconForDriver_270B7B0B(buf, size);
		if (res >= 0)
			res = sceKernelCopyToUser(userBuf, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_07428CCA(const void *userTx, void *userRx)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 tx[MOTION_FRAME_IO_SIZE];
	SceUInt8 rx[MOTION_FRAME_IO_SIZE];
	int res;

	if (userTx == NULL || userRx == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(tx, 0, sizeof(tx));
		memset(rx, 0, sizeof(rx));
		res = sceKernelCopyFromUser(tx, userTx, sizeof(tx));
		if (res >= 0)
			res = ScePdMotionForDriver_50D0D168(tx, rx);
		if (res >= 0)
			res = sceKernelCopyToUser(userRx, rx, sizeof(rx));
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_79AF291A(const ScePdMotionUpdateHeader *userHdr)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdMotionUpdateHeader hdr;
	int res;

	if (userHdr == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelCopyFromUser(&hdr, userHdr, sizeof(hdr));
		if (res >= 0)
			res = ScePdMotionForDriver_E264EB51(&hdr);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_22BB26CF(SceUInt16 seqNo, const void *userBuf, SceSize size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[32];
	int res;

	if (userBuf == NULL || (size != 16U && size != 32U)) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		__builtin_memset(buf, 0, sizeof(buf));
		res = sceKernelCopyFromUser(buf, userBuf, size);
		if (res >= 0)
			res = ScePdMotionForDriver_52EA0A91(seqNo, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_5713C38C(SceUInt32 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 val = 0;
	int res = SceSysconForDriver_351946B0(&val);

	if (res >= 0)
		res = sceKernelCopyToUser(userVal, &val, sizeof(val));

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_DBEEDAB5(int a0, int a1, void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	void *kbuf = NULL;
	SceUID uid;
	int res;

	uid = sceKernelAllocMemBlockForKernel(
		"ScePdMotionSysconReadCalibData",
		SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
		(size + 0xFFFU) & ~0xFFFU, NULL);
	if (uid < 0) {
		res = uid;
	} else {
		sceKernelGetMemBlockBase(uid, &kbuf);
		res = SceSysconForDriver_76506A57(a0, a1, kbuf, size);
		if (res >= 0)
			res = sceKernelCopyToUser(userBuf, kbuf, size);
		sceKernelFreeMemBlock(uid);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_EC2F13FE(int a0, int a1, const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	void *kbuf = NULL;
	SceUID uid;
	int res;

	uid = sceKernelAllocMemBlockForKernel(
		"ScePdMotionSysconWriteCalibData",
		SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
		(size + 0xFFFU) & ~0xFFFU, NULL);
	if (uid < 0) {
		res = uid;
	} else {
		sceKernelGetMemBlockBase(uid, &kbuf);
		res = sceKernelCopyFromUser(kbuf, userBuf, size);
		if (res >= 0)
			res = SceSysconForDriver_F9584DC9(a0, a1, kbuf, size);
		sceKernelFreeMemBlock(uid);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_825277DA(int a0, int a1, int a2, int a3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_FD65FFCB(a0, a1, a2, a3);

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_D4875687(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_02350352();

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_58262F26(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_7DE84CE3();

	sceSyscallLeave(state);
	return res;
}

int ScePdMotion_4C7FB4BB(SceUInt32 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 val = 0;
	int res;

	if (userVal == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = ScePdMotionForDriver_35F1A805(&val);
		if (res >= 0)
			res = sceKernelCopyToUser(userVal, &val, sizeof(val));
	}

	sceSyscallLeave(state);
	return res;
}
