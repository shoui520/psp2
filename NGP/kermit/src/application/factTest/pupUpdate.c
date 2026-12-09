/*
 * NGP/kermit/src/application/factTest/pupUpdate.c
 *
 * Manufacturing PUP auto-update and Jig-triggered update execution thread,
 * IDStorage leaf 0x104 result logging, process ID writeback, and LED/display
 * status handling for Sony's SDK 4.00 PlayStation Vita factory test app.
 */

#include "factTest.h"

#define PUP_ERR_INVALID_PARAM   ((int)0x80EE8503)
#define PUP_ERR_ALREADY_STARTED ((int)0x80EE8506)
#define PUP_ERR_PRECOND_NG      ((int)0x80EE84ED)
#define PUP_ERR_PRECOND_RAW_NG  ((int)0x80010086)
#define PUP_ERR_NOMEM           ((int)0x8001000C)
#define PUP_ERR_IO_CMP          ((int)0x80010005)

typedef struct PupProcMapEntry {
	SceUInt32 fileNo;
	SceUInt32 procId;
	SceUInt32 resultIdx;
} PupProcMapEntry;

static const PupProcMapEntry s_pupProcMap[] = {
	{ 0x00, 0x02, 0 },
	{ 0x01, 0x1B, 2 },
	{ 0x02, 0x1C, 3 },
	{ 0x03, 0x1D, 4 },
	{ 0x04, 0x1E, 1 },
	{ 0xFF, 0x00, 0 }
};

static const char *const s_finishPrompt[3] = {
	"wait for command to ",
	"press X button to ",
	SCE_NULL
};

static const char *const s_restartPrompt[3] = {
	"shutdown\n",
	"restart\n",
	"exit\n"
};

static const char s_bannerOk[] =
	"                                    \n"
	"   OOOOOOOOOO        K          K   \n"
	"  O          O       K          K   \n"
	"  O          O       K         K    \n"
	"  O          O       K        K     \n"
	"  O          O       K       K      \n"
	"  O          O       K      K       \n"
	"  O          O       K     K        \n"
	"  O          O       KKKKKK         \n"
	"  O          O       K    KK        \n"
	"  O          O       K      K       \n"
	"  O          O       K       K      \n"
	"  O          O       K        K     \n"
	"  O          O       K         K    \n"
	"   OOOOOOOOOO        K          K   \n"
	"                                    \n";

static const char s_bannerNg[] =
	"                                \n"
	"       N     N          GGG G   \n"
	"       NN    N         G   GG   \n"
	"       NN    N        G     G   \n"
	"       N N   N       G          \n"
	"       N  N  N       G          \n"
	"       N   N N       G   GGGGG  \n"
	"       N    NN       G      G   \n"
	"       N    NN        G     G   \n"
	"       N     N         G   GG   \n"
	"       N     N          GGG G   \n"
	"                                \n";

static SceUID    s_pupThreadId = -1;
static SceUInt8  s_currentProcId = 0;
static SceUInt32 s_currentResultIdx = 0;
static int       s_useSd0 = 0;
static int       s_enableDisp = 0;
static int       s_pupReady = 0;
static char      s_finishMsgBuf[56];
static SceUInt32 s_prevButtons = 0;

static int _stopDisp(int restartMode)
{
	pdLibUpdaterDispTerm();
	return pdTestPupUpdateDisplaySwitch(0, restartMode);
}

static int _writeUpdateResultLeaf(SceUInt8 resultIdx, SceUInt32 errCode, SceUInt32 detailCode)
{
	SceUInt32 *leafBuf;
	void *verifyBuf;
	int ret;

	leafBuf = (SceUInt32 *)malloc(0x200u);
	if (leafBuf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "pupUpdate.c", 607);
		return PUP_ERR_NOMEM;
	}
	verifyBuf = malloc(0x200u);
	if (verifyBuf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "pupUpdate.c", 613);
		free(leafBuf);
		return PUP_ERR_NOMEM;
	}

	ret = vshIdStorageReadLeaf(0x104u, leafBuf);
	if (ret != 0) {
		pdDbgPrint("%s:%d: error: vshIdStorageReadLeaf() failure = 0x%x\n", "pupUpdate.c", 624, ret);
	} else {
		SceUInt32 *slot = &leafBuf[(SceUInt32)resultIdx * 2u];
		if (slot[0] == 0xFFFFFFFFu) {
			slot[0] = 0;
			slot[1] = 0;
		}
		pdDbgPrint("%s:%d: debug: result_index = 0x%x\n", "pupUpdate.c", 633, (unsigned int)resultIdx);
		pdDbgPrint("%s:%d: debug: prev:    try_count     = 0x%x\n", "pupUpdate.c", 634, slot[0]);
		pdDbgPrint("%s:%d: debug: prev:    result        = 0x%x\n", "pupUpdate.c", 635, slot[1]);

		slot[0] += 1u;
		slot[1] = errCode;
		pdDbgPrint("%s:%d: debug: current: try_count     = 0x%x\n", "pupUpdate.c", 640, slot[0]);
		pdDbgPrint("%s:%d: debug: current: result        = 0x%x\n", "pupUpdate.c", 641, slot[1]);

		slot[81] = detailCode;
		pdDbgPrint("%s:%d: debug: current: detail result = 0x%x\n", "pupUpdate.c", 645, detailCode);

		ret = vshIdStorageWriteLeaf(0x104u, leafBuf);
		if (ret != 0) {
			pdDbgPrint("%s:%d: error: vshIdStorageWriteLeaf() failure = 0x%x\n", "pupUpdate.c", 649, ret);
		} else {
			ret = vshIdStorageFlush();
			if (ret != 0) {
				pdDbgPrint("%s:%d: error: vshIdStorageFlush()failure = 0x%x\n", "pupUpdate.c", 655, ret);
			} else {
				ret = vshIdStorageReadLeaf(0x104u, verifyBuf);
				if (ret != 0) {
					pdDbgPrint("%s:%d: error: vshIdStorageReadLeaf() failure = 0x%x\n", "pupUpdate.c", 661, ret);
				} else if (memcmp(leafBuf, verifyBuf, 0x200u) == 0) {
					pdDbgPrint("%s:%d: debug: compare IdStorage data success\n", "pupUpdate.c", 670);
				} else {
					ret = PUP_ERR_IO_CMP;
					pdDbgPrint("%s:%d: error: compare IdStorage data failure\n", "pupUpdate.c", 666);
				}
			}
		}
	}

	free(leafBuf);
	free(verifyBuf);
	return ret;
}

static int _updateExec(const SceUInt8 *cfg, int isAuto)
{
	int ret;
	int fileNo;
	SceUInt32 startArgs[5];
	SceIoStat st;
	int status = 0;
	int prevStatus = 0;
	int animTick = 1;
	int animPhase = 0;
	int i;

	if (cfg == SCE_NULL) {
		ret = PUP_ERR_INVALID_PARAM;
		pdDbgPrint("%s:%d: error: _updateBegin() invalid param\n", "pupUpdate.c", 290);
		goto begin_done;
	}

	ret = pdLibPupCheckReady();
	if (ret < 0)
		goto begin_done;

	fileNo = cfg[0];
	memset(startArgs, 0, sizeof(startArgs));
	ret = pdLibPupPrepareArgs(fileNo, startArgs, isAuto);
	if (ret < 0)
		goto begin_done;

	for (i = 0; s_pupProcMap[i].fileNo != 0xFFu; ++i) {
		if ((SceUInt32)fileNo == s_pupProcMap[i].fileNo) {
			s_currentProcId    = (SceUInt8)s_pupProcMap[i].procId;
			s_currentResultIdx = s_pupProcMap[i].resultIdx;
		}
	}
	if ((fileNo & 0xF0) != 0 && fileNo != 0xFF) {
		s_currentProcId    = 2;
		s_currentResultIdx = 0;
	}

	if (isAuto != 0) {
		ret = pdTestPupConfigCheckCurrentProcessId(s_currentProcId);
		if (ret <= 0) {
			pdDbgPrint("%s:%d: debug: _updateBegin() = %08x\n", "pupUpdate.c", 256, ret);
			pdLibPupSetStatus(0);
			return ret;
		}
	}

	if (fileNo == 2) {
		const char *confPath = (s_useSd0 != 0) ? "sd0:check_pre_cond.conf" : "ux0:check_pre_cond.conf";
		if (sceIoGetstat(confPath, &st) != 0) {
			pdDbgPrint("%s:%d: debug: check conf not found. skipped\n", "pupUpdate.c", 366);
		} else {
			pdDbgPrint("%s:%d: debug: conf file found. %s\n", "pupUpdate.c", 368, confPath);
			ret = pdTestPupCheckPreCond(confPath);
			if (ret == 0) {
				pdDbgPrint("%s:%d: debug: checking pre condition success\n", "pupUpdate.c", 377);
			} else if (ret == PUP_ERR_PRECOND_RAW_NG) {
				ret = PUP_ERR_PRECOND_NG;
				pdDbgPrint("%s:%d: error: checking pre condition failure = 0x%x\n", "pupUpdate.c", 374, ret);
				goto begin_done;
			} else {
				pdDbgPrint("%s:%d: error: checking pre condition failure = 0x%x\n", "pupUpdate.c", 374, ret);
				if (ret < 0)
					goto begin_done;
			}
		}

		ret = pdTestPupConfigCheckTouchPins();
		if (ret < 0)
			goto begin_done;
	}

	startArgs[3] = cfg[1];
	startArgs[4] = (fileNo != 0xFF) ? 1u : 0u;
	pdTestPupUpdateDisplaySetTitle(isAuto);

	{
		int ctrlRet = sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
		if (ctrlRet < 0)
			pdDbgPrint("%s:%d: error: SetSamplingMode() failure = 0x%x\n", "pupUpdate.c", 323, ctrlRet);
	}

	ret = pdLibPowerKeyLock();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: Power key lock failure = 0x%08x\n", "pupUpdate.c", 328, ret);
	} else {
		ret = pdLibUpdaterStartThread(startArgs);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: Update Thread Start failure = %08x\n", "pupUpdate.c", 333, ret);
		else
			ret = 1;
	}

begin_done:
	if (isAuto == 0)
		pdLibPupNotifyBeginResult(ret);
	pdDbgPrint("%s:%d: debug: _updateBegin() = %08x\n", "pupUpdate.c", 256, ret);
	if (ret != 1) {
		pdLibPupSetStatus(0);
		return ret;
	}

	if (s_enableDisp != 0 && pdTestPupUpdateDisplaySwitch(1, 0) >= 0)
		pdLibUpdaterDispInit();

	if (cfg[2] == 0u)
		s_pupReady = 1;

	for (;;) {
		pdLibUpdaterGetStatus(&status);
		if (status == prevStatus) {
			if (++animTick > 19) {
				if (s_enableDisp != 0)
					pdLibUpdaterDispProgress(animPhase);
				animPhase += 3;
				animTick = 1;
			}
		} else {
			pdDbgPrint("%s:%d: debug: Update Status %d\n", "pupUpdate.c", 402, status);
			prevStatus = status;
			animPhase = 0;
			if (s_enableDisp != 0) {
				switch (status) {
				case 2: {
					SceUInt32 errCode = 0, detailCode = 0;
					pdLibUpdaterGetResult(&errCode, &detailCode);
					pdLibUpdaterDispError(errCode, s_bannerNg, detailCode);
					break;
				}
				case 3:
					pdLibUpdaterDispStep(3, "Initializing system");
					break;
				case 4:
					pdLibUpdaterDispStep(4, "verifying data phase 1\n");
					break;
				case 5:
					pdLibUpdaterDispStep(5, "verifying data phase 2\n");
					break;
				case 6:
					pdLibUpdaterDispStep(6, "writing system firmware\n");
					break;
				case 7:
					pdLibUpdaterDispBanner("writing system firmware done\n", s_bannerOk);
					break;
				default:
					break;
				}
			}
		}

		pdLibPupSetStatus(status);
		if (status == 7 || status == 2)
			break;
		sceKernelDelayThread(100000);
	}

	if (cfg[0] != 0xFFu) {
		int procVal = (status == 2) ? 4 : 1;
		SceUInt32 errCode = 0, detailCode = 0;

		ret = pdLibIdStorageWriteProcessId(s_currentProcId, (SceUInt8)procVal);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: Process ID Write(Current):0x%02x, 0x%02x\n",
			           "pupUpdate.c", 568, (unsigned int)s_currentProcId, procVal);
			pdLibPupSetStatus(0);
			return ret;
		}
		pdDbgPrint("%s:%d: debug: Process ID Write(Current):0x%02x, 0x%02x\n",
		           "pupUpdate.c", 571, (unsigned int)s_currentProcId, procVal);

		ret = pdTestPupConfigWriteProcessIds();
		if (ret < 0) {
			pdLibPupSetStatus(0);
			return ret;
		}

		pdLibUpdaterGetResult(&errCode, &detailCode);
		ret = _writeUpdateResultLeaf((SceUInt8)s_currentResultIdx, errCode, detailCode);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: set result failure = 0x%08x\n", "pupUpdate.c", 580, ret);
			pdLibPupSetStatus(0);
			return ret;
		}
		pdDbgPrint("%s:%d: debug: set result done. Error:0x%08x, Detail:0x%08x\n",
		           "pupUpdate.c", 582, errCode, detailCode);
	}

	if (status == 2) {
		int blink = 1;
		int ledId = ((pdLibGetHwModel() & 0x30000u) != 0u) ? 1 : 2;
		for (;;) {
			blink ^= 1;
			pdLibSysconCtrlLed(ledId, blink, 0);
			sceKernelDelayThread(200000);
		}
	}

	pdLibUpdaterStopThread();

	{
		const char *finStr = (cfg[2] <= 2u) ? s_finishPrompt[cfg[2]] : SCE_NULL;
		const char *rstStr = (cfg[3] <= 2u) ? s_restartPrompt[cfg[3]] : "";
		if (finStr != SCE_NULL) {
			strncpy(s_finishMsgBuf, "update success\n\n", sizeof(s_finishMsgBuf));
			strncat(s_finishMsgBuf, finStr, sizeof(s_finishMsgBuf));
			strncat(s_finishMsgBuf, rstStr, sizeof(s_finishMsgBuf));
			pdLibUpdaterDispBanner(s_finishMsgBuf, s_bannerOk);
		}
	}

	if (cfg[2] == 0u) {
		pdLibPupWaitStatus(8, -1);
		if (s_enableDisp != 0)
			_stopDisp(cfg[3]);
		pdLibPupSetStatus(9);
		pdLibPupWaitStatus(10, 60);
	} else if (cfg[2] == 1u) {
		for (;;) {
			SceCtrlData pad;
			int cRet = pdLibCtrlDevReadBuffer(0, 0, &pad, 1);
			if (cRet < 0) {
				pdDbgPrint("%s:%d: error: sceCtrlReadBufferPositive = 0x%08x\n", "pupUpdate.c", 719, cRet);
				pdDbgPrint("%s:%d: error: pdLibCtrlDevWaitInputKey = 0x%08x\n", "pupUpdate.c", 695, cRet);
				goto finish_done;
			}
			if (pad.buttons != s_prevButtons) {
				SceUInt32 pressed = pad.buttons & ~s_prevButtons;
				s_prevButtons = pad.buttons;
				if (pressed == SCE_CTRL_CROSS)
					break;
			}
		}
		pdDbgPrint("%s:%d: debug: X button pressed\n", "pupUpdate.c", 456);
		if (s_enableDisp != 0)
			_stopDisp(cfg[3]);
	} else {
		if (s_enableDisp != 0)
			_stopDisp(cfg[3]);
	}

finish_done:
	pdLibPupSetStatus(0);
	ret = sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: SetSamplingMode() failure = 0x%x\n", "pupUpdate.c", 472, ret);
		pdLibPupSetStatus(0);
		return ret;
	}

	{
		int finalizeMode;
		if (cfg[3] != 0u) {
			int ledId;
			if (cfg[3] == 1u) {
				pdLibPowerKeyUnlock();
				finalizeMode = 0;
			} else {
				finalizeMode = 2;
			}
			ledId = ((pdLibGetHwModel() & 0x30000u) != 0u) ? 1 : 2;
			ret = pdLibSysconCtrlLed(ledId, 0, 0);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: PS/GC LED Control OFF failure = 0x%x\n", "pupUpdate.c", 517, ret);
				return ret;
			}
			if (cfg[0] == 0xFFu)
				goto wait_power;
		} else {
			pdLibPowerKeyUnlock();
			if (cfg[0] == 0xFFu) {
				if (cfg[3] != 2u) {
					for (;;)
						sceKernelDelayThread(10000);
				}
				return 0;
			}
			finalizeMode = 1;
		}

		ret = sceUpdaterFinalize(finalizeMode);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: updater finalize failure 0x08%x\n", "pupUpdate.c", 543, ret);
		pdDbgPrint("%s:%d: debug: updater finalize done\n", "pupUpdate.c", 545);
	}

wait_power:
	if (cfg[3] != 2u) {
		for (;;)
			sceKernelDelayThread(10000);
	}
	return ret;
}

static int _factPupUpdateThread(SceSize args, void *argp)
{
	SceUInt8 cfg[4];
	int reqState = 0;
	int ret;

	(void)args;
	(void)argp;

	ret = pdTestPupConfigEvalAuto(cfg);
	if (ret > 0) {
		pdLibPupSetStatus(1);
		ret = _updateExec(cfg, 1);
		if (ret < 0)
			goto auto_err;
	} else if (ret == 0) {
		pdLibPupSetStatus(0);
	} else {
		goto auto_err;
	}

	s_pupReady = 1;
	pdTestPupConfigReset();
	for (;;) {
		pdLibPupGetRequestState(&reqState);
		if (reqState == 1) {
			pdLibPupGetCommandConfig(cfg);
			_updateExec(cfg, 0);
		}
		sceKernelDelayThread(10000);
	}

auto_err:
	pdDbgPrint("%s:%d: error: Auto Update Error (%08x)\n", "pupUpdate.c", 193, ret);
	pdTestPupConfigShowError("PUP Auto update", ret, 1);
	return ret;
}

int pdTestPupUpdateStart(int enableDisp, int useSd0)
{
	SceUID thid;
	int ret;

	if (s_pupThreadId != -1)
		return PUP_ERR_ALREADY_STARTED;

	ret = pdLibUpdaterInit();
	if (ret < 0)
		return ret;

	thid = sceKernelCreateThread("factPupUpdateThread", _factPupUpdateThread,
	                             0x10000100, 0x40000u, 0, 0x70000, SCE_NULL);
	if (thid < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateThread() : ret=0x%08x\n", "pupUpdate.c", 133, thid);
		return thid;
	}

	s_pupThreadId = thid;
	s_enableDisp  = enableDisp;
	s_useSd0      = useSd0;
	pdLibPupSetMedia(useSd0);

	ret = sceKernelStartThread(s_pupThreadId, 0, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelStartThread() : ret=0x08%x\n", "pupUpdate.c", 144, ret);
		if (s_pupThreadId >= 0 && sceKernelDeleteThread(s_pupThreadId) == 0)
			s_pupThreadId = -1;
	}
	return ret;
}

int pdTestPupUpdateIsReady(void)
{
	return s_pupReady;
}
