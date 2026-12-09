/*
 * NGP/kermit/src/application/commitmentReport/commitmentReport.c
 *
 * Clean C reimplementation of Sony's PlayStation Vita manufacturing
 * commitmentReport application (NPXS10960, SDK 3.300.010):
 *   - SceProcessParam / SceLibcParam (0x81098010 / 0x8107A460)
 *   - _pdFactPwrCancelThread         (0x810002D0)
 *   - _pdFactKeyInputStandbyThread   (0x8100034C)
 *   - pdCommitCmdGetStatus (0x202F)  (0x8100052C)
 *   - Jig PC connection FSM          (0x81000570..0x81000A00)
 *   - commitWaitCircleButton         (0x81000A00)
 *   - commitJigServerRun             (0x81000A50)
 *   - main                           (0x810084E8)
 */

#include "commitmentReport.h"

/* =========================================================================
 * Sony SceProcessParam / SceLibcParam (exported via NID 0x70FBA1E7)
 * ========================================================================= */
typedef struct SceLibcParamExt {
	SceUInt32 size;
	SceUInt32 version;
	SceUInt32 reserved[4];
} SceLibcParamExt;

typedef struct SceLibcNewReplace {
	SceUInt32 size;
	SceUInt32 version;
	SceUInt32 reserved[8];
} SceLibcNewReplace;

typedef struct SceLibcMallocReplace {
	SceUInt32 size;
	SceUInt32 version;
	SceUInt32 reserved[11];
} SceLibcMallocReplace;

typedef struct SceLibcParam {
	SceUInt32                   size;
	SceUInt32                   reserved04;
	SceUInt32                  *heapSize;
	SceUInt32                  *heapInitialSize;
	SceUInt32                  *heapExtendedAlloc;
	SceUInt32                  *heapDelayedAlloc;
	SceUInt32                   sdkVersion;
	SceUInt32                   paramFlags;
	const SceLibcMallocReplace *mallocReplace;
	const SceLibcNewReplace    *newReplace;
	SceUInt32                   reserved[3];
	const SceLibcParamExt      *paramExt;
} SceLibcParam;

typedef struct SceProcessParam {
	SceUInt32           size;
	SceUInt32           magic;
	SceUInt32           version;
	SceUInt32           fwVersion;
	const char         *userMainThreadName;
	const SceInt32     *userMainThreadPriority;
	const SceUInt32    *userMainThreadStackSize;
	const SceUInt32    *userMainThreadAttribute;
	const char         *processName;
	const SceUInt32    *processPreloadDisabled;
	const SceInt32     *userMainThreadCpuAffinityMask;
	const SceLibcParam *libcParam;
	SceUInt32           reserved30;
} SceProcessParam;

static const SceLibcParamExt s_libcParamExt = {
	0x18u, 1u, { 0u }
};

static const SceLibcNewReplace s_libcNewReplace = {
	0x28u, 1u, { 0u }
};

static const SceLibcMallocReplace s_libcMallocReplace = {
	0x34u, 1u, { 0u }
};

static const SceUInt32 s_processPreloadDisabled = 0x03DA0000u;

SceUInt32 sceLibcHeapInitialSize    = 0x00040000u; /* 0x81098044 */
SceUInt32 sceUserMainThreadStackSize = 0x00100000u; /* 0x81098058 */
SceUInt32 sceLibcHeapExtendedAlloc  = 1u;          /* 0x8109805C */
SceUInt32 sceLibcHeapSize           = 0x00A00000u; /* 0x81098060 */

static const SceLibcParam s_sceLibcParam = {
	sizeof(SceLibcParam),
	0u,
	&sceLibcHeapSize,
	&sceLibcHeapInitialSize,
	&sceLibcHeapExtendedAlloc,
	SCE_NULL,
	0x03300000u,
	9u,
	&s_libcMallocReplace,
	&s_libcNewReplace,
	{ 0u, 0u, 0u },
	&s_libcParamExt
};

const SceProcessParam sceProcessParam = {
	sizeof(SceProcessParam),
	0x32505350u, /* 'PSP2' */
	6u,
	0x03300000u,
	SCE_NULL,
	SCE_NULL,
	&sceUserMainThreadStackSize,
	SCE_NULL,
	SCE_NULL,
	&s_processPreloadDisabled,
	SCE_NULL,
	&s_sceLibcParam,
	0u
};

/* =========================================================================
 * Application Globals & Error Classification Tables
 * ========================================================================= */
#define EVF_ERR_NOT_MET           ((int)0x800280E3u)
#define KEY_COMBO_STANDBY         0x00005310u
#define KEY_COMBO_STANDBY_FORBID  0xCFF7ACEFu
#define KEY_HOLD_STANDBY_US       3000000ull
#define POST_ACTION_NONE          0
#define POST_ACTION_POWER_STANDBY 1
#define POST_ACTION_PUP_FINISH    2

typedef struct CommitmentComContext CommitmentComContext;
typedef void *(*CommitmentStateFn)(CommitmentComContext *ctx);

struct CommitmentComContext {
	SceUInt32        ifType;       /* +0x00 */
	PdJigNetConfig   netCfg;       /* +0x04..+0x23 */
	PdJigPacketObj  *pkt;          /* +0x24 */
	PdJigCommandObj *cmd;          /* +0x28 */
	SceInt32         lastResult;   /* +0x2C */
	SceInt32         postAction;   /* +0x30 */
	const char      *connectedMsg; /* +0x34 */
	SceUInt32        cmdFlagsMask; /* +0x38 */
};

/* Thread / event-flag handles (0x81098048..0x81098054) */
static SceUID s_pwrCancelEvf   = -1;
static SceUID s_keyStandbyEvf  = -1;
static SceUID s_pwrCancelTid   = -1;
static SceUID s_keyStandbyTid  = -1;

/* Shared display info snapshot (0x81098064) */
static CommitmentDisplayInfo s_dispInfo = {
	"Commitment Report",
	SCE_NULL,
	0xFFFFu,
	0u,
	0,
	0u,
	SCE_NULL,
	0
};

/* Controller edge-detect state (0x81099E10..0x81099E1C) */
static SceUInt32 s_mainPrevButtons = 0;
static SceUInt32 s_waitPadButtons  = 0;
static SceUInt32 s_waitPadPrev     = 0;
static SceUInt32 s_waitPadPressed  = 0;

/* Default interface & active Jig session context (0x81099E20..0x81099E5F) */
static SceUInt32            s_defaultIfType = COMMIT_IF_USB_SERIAL;
static CommitmentComContext s_comCtx;

/* Default USB-Ether configuration (0x8107A54C) */
static const PdJigNetConfig s_defaultEtherCfg = {
	0xC0A80064u, /* 192.168.0.100 */
	0xD449u,     /* port 54345 */
	24u,         /* /24 */
	0u,
	0u,
	0u,
	SCE_NULL,
	0u,
	{ 0u, 0u, 0u },
	SCE_NULL
};

/* Error tables (0x8107A514..0x8107A538) */
static const int s_disconnectErrors[6] = {
	(int)0x80010013u,
	(int)0x80010009u,
	(int)0x80410136u,
	(int)0x80EE6E05u,
	(int)0x8002A004u,
	(int)0x80024501u
};

static const int s_packetErrors[4] = {
	(int)0x80EE6C05u,
	(int)0x80EE6C04u,
	(int)0x80EE6C08u,
	(int)0x80EE6C07u
};

/* Forward declarations for Jig FSM states */
static void *commitStateDisconnect(CommitmentComContext *ctx);
static void *commitStateExecCommand(CommitmentComContext *ctx);
static void *commitStatePostExec(CommitmentComContext *ctx);
static void *commitStateSendResponse(CommitmentComContext *ctx);
static void *commitStateRecvCommand(CommitmentComContext *ctx);
static void *commitStateConnect(CommitmentComContext *ctx);

/* =========================================================================
 * Background Power-Save Cancel & Key-Standby Threads
 * ========================================================================= */
/* 0x810002D0: _pdFactPwrCancelThread */
static int _pdFactPwrCancelThread(SceSize args, void *argp)
{
	SceUInt32 outBits = 0;
	int ret;

	(void)args;
	(void)argp;

	for (;;) {
		ret = sceKernelPollEventFlag(s_pwrCancelEvf, 1u, 3u, &outBits);
		if (ret == 0 || (ret < 0 && ret != EVF_ERR_NOT_MET))
			break;

		ret = sceDisplayWaitVblankStartCB();
		if (ret < 0)
			break;

		ret = sceKernelPowerTick(0);
		if (ret < 0)
			break;
	}

	sceKernelExitThread(ret);
	return ret;
}

static void _stopPwrCancelThread(void)
{
	int exitStatus = 0;
	SceUInt32 timeout = 5000000u;

	if (s_pwrCancelTid < 0)
		return;

	sceKernelSetEventFlag(s_pwrCancelEvf, 1u);
	if (sceKernelWaitThreadEndCB(s_pwrCancelTid, &exitStatus, &timeout) >= 0 &&
	    exitStatus >= 0) {
		if (sceKernelDeleteEventFlag(s_pwrCancelEvf) >= 0)
			sceKernelDeleteThread(s_pwrCancelTid);
	}
	s_pwrCancelTid = -1;
	s_pwrCancelEvf = -1;
}

/* 0x8100034C: _pdFactKeyInputStandbyThread */
static int _pdFactKeyInputStandbyThread(SceSize args, void *argp)
{
	SceCtrlData padBuf[64];
	SceUInt32 outBits = 0;
	SceUInt64 holdStart = ~0ull;
	SceUInt64 holdLast  = 0ull;
	int ret;

	(void)args;
	(void)argp;

	for (;;) {
		int count, i;

		ret = sceKernelPollEventFlag(s_keyStandbyEvf, 1u, 3u, &outBits);
		if (ret == 0 || (ret < 0 && ret != EVF_ERR_NOT_MET))
			break;

		sceKernelDelayThread(500000u);
		count = sceCtrlPeekBufferPositive(0, padBuf, 64);
		if (count < 0) {
			ret = count;
			break;
		}

		for (i = 0; i < count; ++i) {
			SceUInt32 btn = padBuf[i].buttons;
			if ((btn & KEY_COMBO_STANDBY) == KEY_COMBO_STANDBY &&
			    (btn & KEY_COMBO_STANDBY_FORBID) == 0u) {
				holdLast = padBuf[i].timeStamp;
			} else {
				holdStart = padBuf[i].timeStamp;
			}
		}

		if (holdLast > holdStart && (holdLast - holdStart) >= KEY_HOLD_STANDBY_US) {
			vshLedSetModeWrapper(2, 1, SCE_NULL);
			pdLibComCtrlMode(0);
			pdLibComTerm();
			_stopPwrCancelThread();
			pdLibCommonPowerUnlock();
			sceDisplayWaitVblankStartCB();
			scePowerRequestStandby();
			for (;;)
				sceKernelDelayThread(1000000u);
		}
	}

	sceKernelExitThread(ret);
	return ret;
}

/* =========================================================================
 * App-Local Jig Command 0x202F (0x8100052C)
 * ========================================================================= */
int pdCommitCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL)
		return COMMIT_ERR_JIG_INVALID_ARG;
	if (*prmLen != 0u) {
		*prmLen = 0u;
		return COMMIT_ERR_JIG_INVALID_ARG;
	}
	prmBuf[4] = 0u;
	*prmLen = 1u;
	return 0;
}

/* =========================================================================
 * Jig PC Communication State Machine (0x81000570..0x81000A00)
 * ========================================================================= */
/* 0x81000778: classify transport / packet error */
static int commitClassifyError(int err)
{
	int i;

	for (i = 0; i < 6; ++i) {
		if (s_disconnectErrors[i] == err)
			return 1;
	}
	for (i = 0; i < 4; ++i) {
		if (s_packetErrors[i] == err)
			return 3;
	}
	if (err == (int)0x80EE6E03u)
		return 4;
	return (err < 0) ? 2 : 0;
}

/* 0x810008BC: refresh active ETH0 client IP into context */
static int commitRefreshEthIp(CommitmentComContext *ctx)
{
	SceNetIfInfo ifInfo;
	int ret;

	if (ctx->ifType != COMMIT_IF_USB_ETHER && ctx->ifType != COMMIT_IF_USB_ETHER_DOLCE)
		return -1;

	memset(&ifInfo, 0, sizeof(ifInfo));
	ret = sceNetShowIfconfig(1, &ifInfo, 1);
	if (ret >= 0 && ifInfo.ipAddr != 0u && (ifInfo.flags & 0x40u) != 0u)
		ctx->netCfg.clientIp = sceNetHtonl(ifInfo.ipAddr);
	return ret;
}

/* 0x81000570 */
static void *commitStateDisconnect(CommitmentComContext *ctx)
{
	ctx->pkt->close(ctx->pkt);
	return (void *)commitStateConnect;
}

/* 0x8100058C */
static void *commitStateExecCommand(CommitmentComContext *ctx)
{
	SceUInt16 cmdId = ctx->pkt->hdr->cmdId;
	int ret;

	s_dispInfo.ifType    = ctx->ifType;
	s_dispInfo.netCfg    = &ctx->netCfg;
	s_dispInfo.cmdId     = cmdId;
	s_dispInfo.statusMsg = SCE_NULL;
	s_dispInfo.isRunning = 1;
	commitDisplayUpdateInfo(&s_dispInfo);

	ret = ctx->cmd->exec(ctx->cmd, cmdId, ctx->pkt->dataBuf,
	                     &ctx->pkt->hdr->dataLen, ctx->cmdFlagsMask);

	if (ret == COMMIT_ERR_POST_EXEC) {
		ctx->postAction = POST_ACTION_POWER_STANDBY;
		ret = 0;
	} else if (cmdId == 0x4E01u && ctx->pkt->dataBuf[4] == 7u) {
		ctx->postAction = POST_ACTION_PUP_FINISH;
		pdLibPupWaitStatus(9, 10);
		ret = 0;
	} else if (ret < 0) {
		ctx->pkt->hdr->dataLen = 0u;
		pdLibIdStorageWriteErrorCode(COMMIT_IDSTORAGE_SLOT, ret, cmdId);
	}

	ctx->lastResult      = ret;
	s_dispInfo.result    = ret;
	s_dispInfo.isRunning = 0;
	commitDisplayUpdateInfo(&s_dispInfo);

	return (void *)commitStateSendResponse;
}

/* 0x810006B0 */
static void *commitStatePostExec(CommitmentComContext *ctx)
{
	if (ctx->postAction == POST_ACTION_POWER_STANDBY) {
		sceDisplayWaitVblankStart();
		if (ctx->ifType == COMMIT_IF_USB_ETHER ||
		    ctx->ifType == COMMIT_IF_WLAN ||
		    ctx->ifType == COMMIT_IF_USB_ETHER_DOLCE) {
			SceNetSockInfo sockInfo;
			int tries;
			int sockFd = pdLibVshNetGetSockFd();

			for (tries = 70; tries > 0; --tries) {
				if (sceNetGetSockInfo(sockFd, &sockInfo, 1, 0) == 1 &&
				    sockInfo.sendQueueLen <= 0) {
					break;
				}
				sceKernelDelayThread(100000u);
			}
		}
		pdLibJigCmdPowerSuspendStandbyExec();
	} else if (ctx->postAction == POST_ACTION_PUP_FINISH) {
		pdLibPupSetStatus(10);
	}

	ctx->postAction = POST_ACTION_NONE;
	return (void *)commitStateRecvCommand;
}

/* 0x810007F0 */
static void *commitStateSendResponse(CommitmentComContext *ctx)
{
	SceUInt8 *buf = ctx->pkt->dataBuf;
	SceInt32 res = ctx->lastResult;
	int sendRet, cls;

	buf[0] = (SceUInt8)(res & 0xFF);
	buf[1] = (SceUInt8)((res >> 8) & 0xFF);
	buf[2] = (SceUInt8)((res >> 16) & 0xFF);
	buf[3] = (SceUInt8)((res >> 24) & 0xFF);
	ctx->pkt->hdr->dataLen += 4u;

	sendRet = ctx->pkt->send(ctx->pkt);
	cls = commitClassifyError(sendRet);
	if (cls == 1)
		return (void *)commitStateDisconnect;
	return (void *)commitStatePostExec;
}

/* 0x81000878 */
static void *commitStateRecvCommand(CommitmentComContext *ctx)
{
	static const CommitmentStateFn s_errNextState[4] = {
		commitStateDisconnect,   /* cls == 1 */
		commitStateRecvCommand,  /* cls == 2 */
		commitStateSendResponse, /* cls == 3 */
		commitStateRecvCommand   /* cls == 4 */
	};
	int recvRet, cls;

	sceDisplayWaitVblankStart();
	recvRet = ctx->pkt->recv(ctx->pkt);
	ctx->lastResult = recvRet;
	cls = commitClassifyError(recvRet);
	if ((SceUInt32)(cls - 1) <= 3u)
		return (void *)s_errNextState[cls - 1];
	return (void *)commitStateExecCommand;
}

/* 0x8100093C */
static void *commitStateConnect(CommitmentComContext *ctx)
{
	int openRet;

	s_dispInfo.title     = "Commitment Report";
	s_dispInfo.statusMsg = "connecting to Jig PC...";
	s_dispInfo.ifType    = ctx->ifType;
	s_dispInfo.netCfg    = &ctx->netCfg;
	commitDisplayUpdateInfo(&s_dispInfo);

	openRet = ctx->pkt->open(ctx->pkt);
	commitRefreshEthIp(ctx);
	if (openRet < 0) {
		sceKernelDelayThread(1000000u);
		return (void *)commitStateConnect;
	}

	if (ctx->netCfg.clientIp == 0u)
		ctx->netCfg.clientIp = pdLibVshNetGetClientIp();

	s_dispInfo.title     = "Commitment Report";
	s_dispInfo.statusMsg = ctx->connectedMsg;
	s_dispInfo.ifType    = ctx->ifType;
	s_dispInfo.netCfg    = &ctx->netCfg;
	commitDisplayUpdateInfo(&s_dispInfo);

	return (void *)commitStateRecvCommand;
}

/* =========================================================================
 * Circle Button Wait & Main Jig Server Loop (0x81000A00..0x81000CD8)
 * ========================================================================= */
/* 0x81000A00 */
static int commitWaitCircleButton(void)
{
	SceCtrlData pad;

	s_waitPadPrev = s_waitPadButtons;
	for (;;) {
		sceCtrlReadBufferPositive(0, &pad, 1);
		s_waitPadPressed = pad.buttons & ~s_waitPadPrev;
		s_waitPadButtons = pad.buttons;
		if ((s_waitPadPressed & SCE_CTRL_CIRCLE) != 0u)
			return 0;
		s_waitPadPrev = pad.buttons;
	}
}

/* 0x81000A50 */
static int commitJigServerRun(void)
{
	int ret;
	CommitmentStateFn stateFn;

	s_defaultIfType = ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0)
	                  ? COMMIT_IF_USB_ETHER_DOLCE
	                  : COMMIT_IF_USB_SERIAL;

	memset(&s_comCtx, 0, sizeof(s_comCtx));
	s_comCtx.cmdFlagsMask = ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0)
	                        ? COMMIT_CMD_MASK_DOLCE
	                        : COMMIT_CMD_MASK_PORTABLE;

	s_comCtx.cmd = pdLibJigCommandNew(g_factJigCmdTable, g_factJigCmdTableCount);
	if (s_comCtx.cmd == SCE_NULL)
		return 0;

	if (commitReadConfigFile(&s_comCtx.ifType, &s_comCtx.netCfg) != 0) {
		memset(&s_comCtx.netCfg, 0, sizeof(s_comCtx.netCfg));
		s_comCtx.ifType = s_defaultIfType;
		if (s_comCtx.ifType == COMMIT_IF_USB_ETHER ||
		    s_comCtx.ifType == COMMIT_IF_USB_ETHER_DOLCE) {
			s_comCtx.netCfg = s_defaultEtherCfg;
		} else if (s_comCtx.ifType == COMMIT_IF_WLAN) {
			ret = pdLibIdStorageGetNetConfig(COMMIT_IF_WLAN, &s_comCtx.netCfg);
			if (ret < 0)
				return ret;
		}
	}

	switch (s_comCtx.ifType) {
	case COMMIT_IF_USB_SERIAL:
		s_comCtx.connectedMsg = "connected (USB Serial)";
		s_dispInfo.title     = "Commitment Report";
		s_dispInfo.statusMsg = "checking module...";
		s_dispInfo.ifType    = 0u;
		s_dispInfo.netCfg    = SCE_NULL;
		commitDisplayUpdateInfo(&s_dispInfo);
		SceUsbDevSerial_C0FDECAF();
		break;
	case COMMIT_IF_UART:
		s_comCtx.connectedMsg = "connected (UART)";
		break;
	case COMMIT_IF_USB_ETHER:
	case COMMIT_IF_USB_ETHER_DOLCE:
		s_comCtx.connectedMsg = "connected (USB Ether)";
		break;
	case COMMIT_IF_WLAN:
		s_comCtx.connectedMsg = "connected (WLAN)";
		break;
	default:
		return (int)0x80010016u;
	}

	if (s_comCtx.ifType == COMMIT_IF_USB_ETHER ||
	    s_comCtx.ifType == COMMIT_IF_USB_ETHER_DOLCE) {
		pdLibNetInit();
		commitRefreshEthIp(&s_comCtx);
	}

	if (s_comCtx.ifType == COMMIT_IF_WLAN) {
		ret = sceWlanSetConfiguration(1);
		if (ret < 0)
			return ret;
		ret = sceWlanSetConfiguration(2);
		if (ret < 0)
			return ret;
		s_dispInfo.title     = "Commitment Report";
		s_dispInfo.statusMsg = "O: Push CIRCLE to start connect";
		commitDisplayUpdateInfo(&s_dispInfo);
		commitWaitCircleButton();
	}

	ret = pdTestPupUpdateStart(1, 0);
	if (ret < 0)
		return ret;

	s_comCtx.pkt = pdLibJigPacketNew((int)s_comCtx.ifType, &s_comCtx.netCfg);
	if (s_comCtx.pkt == SCE_NULL)
		return ret;

	stateFn = commitStateConnect;
	while (stateFn != SCE_NULL)
		stateFn = (CommitmentStateFn)stateFn(&s_comCtx);

	return ret;
}

/* =========================================================================
 * Entry Point: main() (0x810084E8..0x81008810)
 * ========================================================================= */
static int _startPwrCancelThread(void)
{
	int ret;

	if (s_pwrCancelTid >= 0)
		return -1;

	s_pwrCancelEvf = sceKernelCreateEventFlag("_pdFactPwrCancelEvent", 0, 0, SCE_NULL);
	if (s_pwrCancelEvf < 0) {
		s_pwrCancelTid = -1;
		s_pwrCancelEvf = -1;
		return -1;
	}

	s_pwrCancelTid = sceKernelCreateThread("_pdFactPwrCancelThread",
	                                       _pdFactPwrCancelThread,
	                                       0x10000100, 0x1000u, 0, 0x70000, SCE_NULL);
	if (s_pwrCancelTid < 0) {
		sceKernelDeleteEventFlag(s_pwrCancelEvf);
		s_pwrCancelTid = -1;
		s_pwrCancelEvf = -1;
		return -1;
	}

	ret = sceKernelStartThread(s_pwrCancelTid, 0, SCE_NULL);
	if (ret < 0) {
		sceKernelDeleteThread(s_pwrCancelTid);
		sceKernelDeleteEventFlag(s_pwrCancelEvf);
		s_pwrCancelTid = -1;
		s_pwrCancelEvf = -1;
		return ret;
	}
	return 0;
}

static int _startKeyStandbyThread(void)
{
	int ret;

	if (s_keyStandbyTid >= 0)
		return -1;

	s_keyStandbyEvf = sceKernelCreateEventFlag("_pdFactKeyInputStandbyEvent", 0, 0, SCE_NULL);
	if (s_keyStandbyEvf < 0) {
		s_keyStandbyTid = -1;
		s_keyStandbyEvf = -1;
		return -1;
	}

	s_keyStandbyTid = sceKernelCreateThread("_pdFactKeyInputStandbyThread",
	                                        _pdFactKeyInputStandbyThread,
	                                        0x100000E1, 0x1000u, 0, 0x70000, SCE_NULL);
	if (s_keyStandbyTid < 0) {
		sceKernelDeleteEventFlag(s_keyStandbyEvf);
		s_keyStandbyTid = -1;
		s_keyStandbyEvf = -1;
		return -1;
	}

	ret = sceKernelStartThread(s_keyStandbyTid, 0, SCE_NULL);
	if (ret < 0) {
		sceKernelDeleteThread(s_keyStandbyTid);
		sceKernelDeleteEventFlag(s_keyStandbyEvf);
		s_keyStandbyTid = -1;
		s_keyStandbyEvf = -1;
		return ret;
	}
	return 0;
}

int main(int argc, char *argv[])
{
	PdJigCmdInitParam initParam;
	int hwType;

	(void)argc;
	(void)argv;

	if (pdLibCommonInit() < 0)
		goto standby;
	if (pdLibCommonSetPowerLockMode(0) < 0)
		goto standby;

	pdLibIdStorageIncrementTryCount(COMMIT_IDSTORAGE_SLOT);

	initParam.mode    = COMMIT_APP_TYPE;
	initParam.version = COMMIT_SOFT_VER;
	if (pdLibJigCmdInit(&initParam) < 0)
		goto standby;

	if (commitDisplayInit() < 0)
		goto standby;

	if (_startPwrCancelThread() < 0)
		goto standby;

	hwType = pdLibCommonGetHwType();
	if ((hwType & 0x10F) != 0) {
		if (sceMtpIfStopDriver(1) < 0)
			goto standby;
		if (SceUdcd_FCD876FB(0) < 0)
			goto standby;
	}

	if (_startKeyStandbyThread() < 0)
		goto standby;

	if ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) {
		CommitmentDisplayInfo prompt;
		PdAudioSinOutParam sinParam;
		SceCtrlData pad;

		memset(&prompt, 0, sizeof(prompt));
		prompt.title     = "Commitment Report";
		prompt.statusMsg = "O: Push CIRCLE to continue";
		prompt.netCfg    = SCE_NULL;
		commitDisplayUpdateInfo(&prompt);

		for (;;) {
			SceUInt32 pressed;
			sceCtrlReadBufferPositive(0, &pad, 1);
			pressed = pad.buttons & ~s_mainPrevButtons;
			s_mainPrevButtons = pad.buttons;
			if ((pressed & SCE_CTRL_CIRCLE) != 0u)
				break;
		}

		if (vshLedSetModeWrapper(1, 1, SCE_NULL) < 0)
			goto standby;
		if (pdLibAudioInit() < 0)
			goto standby;

		sinParam.port          = 0;
		sinParam.sampleRate    = 48000;
		sinParam.sampleRate2   = 48000;
		sinParam.volL          = 0x8000;
		sinParam.volR          = 0x8000;
		sinParam.freqHz        = 1000;
		if (pdLibAudioSinoutStartEx(&sinParam) < 0)
			goto standby;
	}

	if (pdLibCtrlDevInit() < 0)
		goto standby;

	if ((pdLibCommonGetHwType() & 0x8) != 0) {
		if (vshLedSetModeWrapper(2, 1, SCE_NULL) < 0)
			goto standby;
	}

	commitPreCheck();
	commitJigServerRun();

standby:
	commitDisplayTerm();
	vshLedSetModeWrapper(2, 1, SCE_NULL);
	scePowerRequestStandby();
	for (;;)
		sceKernelDelayThread(100000u);
}
