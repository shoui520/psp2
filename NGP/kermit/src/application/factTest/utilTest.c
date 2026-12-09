/*
 * NGP/kermit/src/application/factTest/utilTest.c
 *
 * Full IDA-faithful reimplementation of Sony's SDK 4.00 utilTest.c
 * (0x81002d80..0x8100503c, all 41 functions):
 *   - Framebuffer refresh thread (_pdTestSetFramebufThread) with resume/suspend/coldreset/post-cmd events
 *   - Key-combo standby & debug log dump thread (_pdFactKeyInputStandbyThread)
 *   - Debounced button wait utilities (pdTestWaitKeyCtrlNum/2, pdTestWaitKeyRetry, etc.)
 *   - Linked-list command queue (insertCommandList, addCommandList, getCommandList, deleteCommandList)
 *   - Title / Confirm-Cancel / PASS-FAIL / MicroUsbInfo UI overlays
 *   - UART0 NVS verification & Ethernet host ping helper
 */

#include "factTest.h"

static SceUID       s_setFbEvf         = -1;       /* 0x818EC0B4 */
static SceUID       s_setFbTid         = -1;       /* 0x818EC0B8 */
static SceUID       s_keyStandbyEvf    = -1;       /* 0x818EC0BC */
static SceUID       s_keyStandbyTid    = -1;       /* 0x818EC0C0 */
static volatile int s_resumedFlag      = 0;        /* 0x818F124C */
static void        *s_currentFb        = SCE_NULL; /* 0x818F1250 */
static char         s_statusTextBuf[64];           /* 0x818F1254..0x818F1293 */
static volatile int s_autoResetMode    = 0;        /* 0x818F1294 */

static void _initMainSurface(PdDrawSurface *surf)
{
	surf->fb     = g_factFbParam[0].base;
	surf->height = 544;
	surf->width  = 960;
	surf->pitch  = 960;
}

/* 0x81002d80: _resumeCallback */
static int _resumeCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	(void)common;
	PD_LOG_DBG("utilTest.c", 907, "_resumeCallback!!\n");
	s_resumedFlag = 1;
	return 0;
}

/* 0x81002db4: _drawMicroUsbInfo */
static int _drawMicroUsbInfo(SceUInt32 microUsbInfo)
{
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	char buf[256];

	memset(buf, 0, sizeof(buf));
	strcpy(buf, "MicroUsbInfo ");
	style.sizeOrAlign = 1;
	style.fgColor     = 0x00FFFFFFu;
	style.bgColor     = 0;
	_initMainSurface(&surf);

	pdLibSetPoint(&pt, 850, 460);
	pdLibFontDraw(&surf, &pt, buf, &style);
	sprintf(buf, "0x%08x ", (unsigned)microUsbInfo);
	pdLibSetPoint(&pt, 850, 480);
	return pdLibFontDraw(&surf, &pt, buf, &style);
}

/* 0x81002e88: pdTestDisplayErrorWait (wait for CIRCLE key) */
int pdTestDisplayErrorWait(void)
{
	int ret;
	SceUInt32 key = 0;

	for (;;) {
		ret = pdLibCtrlDevWaitInputKey(&key);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 88, "pdLibCtrlDevWaitInputKey = 0x%08x\n", ret);
			return ret;
		}
		if (key == SCE_CTRL_CIRCLE)
			return ret;
	}
}

/* 0x81002ed4: pdTestReopenPrompt ("Wireless OFF" / "O : Push Start" 18-sample hold) */
int pdTestReopenPrompt(void)
{
	SceUInt32 startTime = 0, endTime = 0;
	int holdCount = 0;
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	SceCtrlData pads[18];

	_initMainSurface(&surf);
	style.sizeOrAlign = 0;
	style.fgColor     = 0x0000FF00u;
	style.bgColor     = 0;

	pdLibSetPoint(&pt, 480, 200);
	pdLibFontDraw(&surf, &pt, "Wireless OFF", &style);
	pdLibSetPoint(&pt, 480, 400);
	pdLibFontDraw(&surf, &pt, "O : Push Start", &style);

	while (holdCount <= 17) {
		int cnt, i;
		memset(pads, 0, sizeof(pads));
		cnt = pdLibCtrlDevReadMulti(0, 0, pads, 18);
		if (cnt < 0) {
			PD_LOG_ERR("utilTest.c", 134, "pdLibCtrlDevWaitInputKey = 0x%08x\n", cnt);
			endTime = 0;
			goto done;
		}
		if (cnt == 0)
			continue;

		for (i = 0; i < cnt; i++) {
			SceUInt32 b = pads[i].buttons;
			if (b == SCE_CTRL_CIRCLE || b == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)) {
				holdCount++;
				if (holdCount > 17)
					break;
			} else {
				holdCount = 0;
				startTime = sceKernelGetProcessTimeLow();
			}
		}
	}
	endTime = sceKernelGetProcessTimeLow();

done:
	PD_LOG_DBG("utilTest.c", 159, "time %u\n", (unsigned)(endTime - startTime));
	pdLibSetPoint(&pt, 480, 200);
	pdLibFontDraw(&surf, &pt, "            ", &style);
	pdLibSetPoint(&pt, 480, 400);
	return pdLibFontDraw(&surf, &pt, "              ", &style);
}

/* 0x810030bc: pdTestWaitKeyCtrlNum */
int pdTestWaitKeyCtrlNum(SceUInt8 ctrlMask, int crossCount, int leftCount)
{
	int crossHits = 0, leftHits = 0;
	SceUInt32 key = 0;
	int ret;

	PD_LOG_DBG("utilTest.c", 185, "Called %s\n", "pdTestWaitKeyCtrlNum");
	if (leftCount <= 0 || crossCount <= 0)
		return FACT_ERR_INVALID_ARG;

	for (;;) {
		ret = pdLibCtrlDevWaitInputKey(&key);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 196, "pdLibCtrlDevWaitInputKey = 0x%08x\n", ret);
			return ret;
		}
		if (key == SCE_CTRL_CIRCLE || key == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)) {
			if ((ctrlMask & 1u) != 0)
				return 1;
		} else if (key == SCE_CTRL_CROSS) {
			if ((ctrlMask & 2u) != 0 && ++crossHits >= crossCount)
				return 2;
		} else if (key == SCE_CTRL_LEFT) {
			if ((ctrlMask & 4u) != 0 && ++leftHits >= leftCount)
				return 4;
		}
	}
}

/* 0x810031c8: pdTestWaitKeyCtrlNum2 */
int pdTestWaitKeyCtrlNum2(SceUInt8 ctrlMask, int crossCount, int leftCount)
{
	int leftHits = 0, leftHeld = 0;
	int crossHits = 0, crossHeld = 0;
	int circleHold = 0;
	SceCtrlData pads[18];

	PD_LOG_DBG("utilTest.c", 230, "Called %s\n", "pdTestWaitKeyCtrlNum2");
	if (leftCount <= 0 || crossCount <= 0)
		return FACT_ERR_INVALID_ARG;

	for (;;) {
		int cnt, i;
		memset(pads, 0, sizeof(pads));
		cnt = pdLibCtrlDevReadMulti(0, 0, pads, 18);
		if (cnt < 0) {
			PD_LOG_ERR("utilTest.c", 255, "pdLibCtrlDevWaitInputKey = 0x%08x\n", cnt);
			return cnt;
		}
		for (i = 0; i < cnt; i++) {
			SceUInt32 b = pads[i].buttons;
			if (b == 0) {
				circleHold = 0;
				crossHeld = 0;
				leftHeld = 0;
				sceKernelGetProcessTimeLow();
			} else if (b == SCE_CTRL_CIRCLE || b == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)) {
				circleHold++;
				if ((ctrlMask & 1u) != 0 && circleHold > 17) {
					sceKernelGetProcessTimeLow();
					return 1;
				}
			} else if (b == SCE_CTRL_CROSS) {
				circleHold = 0;
				if ((ctrlMask & 2u) != 0) {
					if (crossHits >= crossCount)
						return 2;
					if (!crossHeld) {
						crossHeld = 1;
						crossHits++;
						sceKernelGetProcessTimeLow();
					}
				}
			} else if (b == SCE_CTRL_LEFT) {
				circleHold = 0;
				if ((ctrlMask & 4u) != 0) {
					if (leftHits >= leftCount)
						return 4;
					if (!leftHeld) {
						leftHeld = 1;
						leftHits++;
					}
				}
			} else {
				circleHold = 0;
			}
		}
	}
}

/* 0x810033e0: pdTestWaitKeyCtrlDefault */
int pdTestWaitKeyCtrlDefault(SceUInt8 ctrlMask)
{
	return pdTestWaitKeyCtrlNum2(ctrlMask, 5, 5);
}

/* 0x810033f4: pdTestWaitKeyRetry */
int pdTestWaitKeyRetry(void)
{
	int hits = 0;
	int ret;
	SceUInt32 key = 0;

	PD_LOG_DBG("utilTest.c", 329, "Called %s\n", "pdTestWaitKeyRetry");
	for (;;) {
		ret = pdLibCtrlDevWaitInputKey(&key);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 334, "pdLibCtrlDevWaitInputKey = 0x%08x\n", ret);
			return ret;
		}
		if (key == SCE_CTRL_CROSS && ++hits > 5)
			return 4;
	}
}

/* 0x81003480: pdTestWaitCircleOrCrossKey */
int pdTestWaitCircleOrCrossKey(SceUInt32 *outKey)
{
	int ret;

	do {
		ret = pdLibCtrlDevWaitInputKey(outKey);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 360, "pdLibCtrlDevWaitInputKey = 0x%08x\n", ret);
			return ret;
		}
	} while (*outKey != SCE_CTRL_CIRCLE && *outKey != SCE_CTRL_CROSS);
	return 0;
}

/* 0x810034e0: pdTestWaitKeyRelease */
int pdTestWaitKeyRelease(void)
{
	int ret;

	for (;;) {
		ret = sceDisplayWaitVblankStart();
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 382, "sceDisplayWaitVblankStart=0x%x\n", ret);
			return ret;
		}
		ret = pdLibCtrlDevIsKeyReleased();
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 388, "pdLibCtrlDevIsKeyReleased = %d\n", ret);
			return ret;
		}
		if (ret != 0)
			return ret;
	}
}

/* 0x81003554: pdTestClearMainFb */
int pdTestClearMainFb(void)
{
	PdDrawSurface surf;
	int ret;

	_initMainSurface(&surf);
	ret = pdLibDrawPaint(&surf, 0);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 526, "pdLibDrawPaint = 0x%08x\n", ret);
	return ret;
}

/* 0x810035b8 / 0x810035cc */
int pdTestSetCurrentFrameBuffer(void *fbBase)
{
	s_currentFb = fbBase;
	return 0;
}

void *pdTestGetCurrentFrameBuffer(void)
{
	return s_currentFb;
}

/* 0x810035dc: pdTestFlipFrameBuf */
int pdTestFlipFrameBuf(void)
{
	int ret = sceDisplaySetFrameBuf(&g_factFbParam[0], SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 564, "sceDisplaySetFrameBuf(), 0x%08x\n", ret);
	return ret;
}

/* 0x81003624: _pdTestSetFramebufThread */
static int _pdTestSetFramebufThread(SceSize args, void *argp)
{
	SceUID cb = -1;
	int ret = 0;
	SceUInt32 outBits = 0;

	(void)args;
	(void)argp;
	PD_LOG_DBG("utilTest.c", 923, "%s() : thread start\n", "_pdTestSetFramebufThread");

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0) {
		cb = sceKernelCreateCallback("pdFactResumeCallback", 0, _resumeCallback, SCE_NULL);
		if (cb < 0) {
			PD_LOG_ERR("utilTest.c", 928, "sceKernelCreateCallback() ret=0x%x\n", cb);
			ret = cb;
			goto exit_thread;
		}
		ret = pdLibCommonAddResumeCallback(cb);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 935, "pdLibCommonAddResumeCallback(), ret=0x%08x\n", ret);
			goto cleanup_cb;
		}
	}

	for (;;) {
		ret = sceDisplayWaitVblankStartCB();
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 943, "sceDisplayWaitVblankStartCB : 0x%08x\n", ret);
			break;
		}

		for (;;) {
			outBits = 0;
			ret = sceKernelPollEventFlag(s_setFbEvf, 0xFu, 3u, &outBits);
			if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
				PD_LOG_ERR("utilTest.c", 954, "ret : 0x%08x\n", ret);
				goto cleanup_cb;
			}
			if ((outBits & 1u) != 0) {
				PD_LOG_DBG("utilTest.c", 960, "EVTF_DRAW_DISPLAY_EXIT recieved\n");
				ret = 0;
				goto cleanup_cb;
			}
			if ((outBits & 2u) != 0) {
				PD_LOG_DBG("utilTest.c", 966, "EVTF_SET_SUSPEND_MODE recieved\n");
				scePowerRequestSuspend();
			}
			if ((outBits & 8u) != 0) {
				PD_LOG_DBG("utilTest.c", 973, "EVTF_SET_COLDRESET_MODE recieved\n");
				pdLibCommonPowerUnlock();
				scePowerRequestColdReset();
			}
			if ((outBits & 4u) != 0) {
				if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0 &&
				    (pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) != 0 &&
				    pdLibJigCmdGetPowerMode() == 2) {
					int hret = pdLibAudioDevCheckHpStateStop(3000);
					if (hret < 0)
						PD_LOG_ERR("utilTest.c", 988,
						           "pdLibAudioDevCheckHpStateStop(), ret=0x%08x\n", hret);
				}
				PD_LOG_DBG("utilTest.c", 994, "EVTF_POST_CMD_EXEC recieved\n");
				{
					int pret = pdLibJigCmdPowerSuspendStandbyExec();
					if (pret < 0)
						PD_LOG_ERR("utilTest.c", 997,
						           "pdLibJigCmdPowerSuspnedStandbyExec(), ret=0x%08x\n", pret);
				}
			}

			if ((g_factInfo.flags & FACT_FLAG_HEADLESS) != 0)
				break;

			if (s_resumedFlag == 1) {
				int hret = pdLibAudioDevCheckHpStateStart();
				if (hret < 0)
					PD_LOG_ERR("utilTest.c", 1007,
					           "pdLibAudioDevCheckHpStateStart(), ret=0x%08x\n", hret);
				s_resumedFlag = 0;
			}

			ret = pdTestFlipFrameBuf();
			if (ret < 0) {
				PD_LOG_ERR("utilTest.c", 1017, "sceDisplayWaitVblankStart : 0x%08x\n", ret);
				goto cleanup_cb;
			}
			break;
		}
	}

cleanup_cb:
	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0 && cb != -1) {
		int dret = pdLibCommonDeleteResumeCallback(cb);
		if (dret < 0)
			PD_LOG_ERR("utilTest.c", 1028, "pdLibCommonDeleteResumeCallback(), ret=0x%08x\n", dret);
		dret = sceKernelDeleteCallback(cb);
		if (dret < 0) {
			PD_LOG_ERR("utilTest.c", 1033, "sceKernelDeleteCallback(), ret=0x%x\n", dret);
			ret = dret;
		}
	}

exit_thread:
	PD_LOG_DBG("utilTest.c", 1039, "%s() : thread end\n", "_pdTestSetFramebufThread");
	sceKernelExitThread(ret);
	return ret;
}

/* 0x81003ad0: pdTestGetStatusTextBuf */
char *pdTestGetStatusTextBuf(void)
{
	s_statusTextBuf[sizeof(s_statusTextBuf) - 1] = '\0';
	return s_statusTextBuf;
}

/* 0x81003ae8: pdTestCheckUart0Nvs */
int pdTestCheckUart0Nvs(void)
{
	SceUInt8 val = 0;
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	char msg[32];
	const char *statusStr;
	int uret, ret;

	_initMainSurface(&surf);
	style.sizeOrAlign = 1;
	style.fgColor     = 0x0000FFFFu;
	style.bgColor     = 0;
	pdLibSetPoint(&pt, 480, 520);

	uret = ScePdUart_8ACB80C1(1);
	if (uret < 0)
		PD_LOG_ERR("utilTest.c", 798, "scePdUartCtrlUart0 : 0x%08x\n", uret);

	ret = ScePdIdStorage_B5DE290E(1153, &val);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 804, "scePdIdStorageNvsReadData : 0x%08x\n", ret);
	PD_LOG_DBG("utilTest.c", 806, "Write,Read = %02x %02x\n", 255, val);

	if (val == 255 || ret == 0) {
		statusStr     = "PASS";
		style.fgColor = 0x00FFFFFFu;
		ret           = 0;
	} else {
		statusStr     = "FAIL";
		style.fgColor = 0x000000FFu;
	}
	snprintf(msg, sizeof(msg), "%-8s : %s", "UART0", statusStr);
	pdLibFontDraw(&surf, &pt, msg, &style);
	return ret;
}

/* 0x81003c58: pdTestPingHost */
int pdTestPingHost(void)
{
	char *argv[4] = { "ping", "-c", "1", "192.168.0.10" };
	return pdLibPingMain(4, argv);
}

/* 0x81003c84: pdTestValidateCommandId */
int pdTestValidateCommandId(SceUInt32 cmdId)
{
	PD_LOG_DBG("utilTest.c", 844, "command : 0x%02x\n", (unsigned)cmdId);
	if (cmdId > 0x0Fu) {
		if (cmdId >= 0x11u && (cmdId <= 0x18u || cmdId == 0xFFu))
			return 0;
	} else if (cmdId >= 7u || (cmdId >= 1u && cmdId <= 5u)) {
		return 0;
	}
	return FACT_ERR_INVALID_CMD;
}

/* 0x81003cf0: pdTestValidateInterfaceId */
int pdTestValidateInterfaceId(int iface)
{
	if ((SceUInt32)(iface - 1) > 4u)
		return FACT_ERR_INVALID_IF;
	return 0;
}

/* 0x81003d0c: pdTestStartSetFramebufThread */
int pdTestStartSetFramebufThread(void)
{
	SceUID evf, tid;
	int ret;

	if (s_setFbTid != -1) {
		PD_LOG_ERR("utilTest.c", 1055, "Thread Already Start\n");
		return FACT_ERR_THREAD_STATE;
	}

	evf = sceKernelCreateEventFlag("_pdTestSetFramebufEvt", 0, 0, SCE_NULL);
	if (evf < 0) {
		PD_LOG_ERR("utilTest.c", 1062, "ret=0x%x\n", evf);
		return evf;
	}
	s_setFbEvf = evf;

	tid = sceKernelCreateThread("_pdTestSetFramebufThread", _pdTestSetFramebufThread,
	                            FACT_THREAD_PRIO_LOW, 0x40000u, 0,
	                            FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (tid < 0) {
		PD_LOG_ERR("utilTest.c", 1075, "sceKernelCreateThread : 0x%08x\n", tid);
		return tid;
	}
	s_setFbTid = tid;

	ret = sceKernelStartThread(tid, 0, SCE_NULL);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 1082, "sceKernelStartThread : 0x%08x\n", ret);
	return ret;
}

/* 0x81003e48: pdTestStopSetFramebufThread */
int pdTestStopSetFramebufThread(void)
{
	int ret, stat = 0;

	if (s_setFbTid == -1) {
		PD_LOG_ERR("utilTest.c", 1100, "Thread Already Stop\n");
		return FACT_ERR_THREAD_STATE;
	}

	ret = sceKernelSetEventFlag(s_setFbEvf, 1u);
	if (ret < 0) {
		PD_LOG_ERR("utilTest.c", 1107, "sceKernelSetEventFlag : 0x%08x\n", ret);
		return ret;
	}

	ret = sceKernelWaitThreadEnd(s_setFbTid, &stat, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("utilTest.c", 1113, "sceKernelWaitThreadEnd : 0x%08x\n", ret);
		return ret;
	}

	ret = sceKernelDeleteThread(s_setFbTid);
	if (ret < 0) {
		PD_LOG_ERR("utilTest.c", 1119, "sceKernelDeleteThread : 0x%08x\n", ret);
		return ret;
	}
	s_setFbTid = -1;

	ret = sceKernelDeleteEventFlag(s_setFbEvf);
	if (ret < 0) {
		PD_LOG_ERR("utilTest.c", 1127, "res=0x%08x\n", ret);
		return ret;
	}
	s_setFbEvf = -1;
	return (stat < 0) ? stat : ret;
}

/* 0x81003f94: _pdFactKeyInputStandbyThread */
static int _pdFactKeyInputStandbyThread(SceSize args, void *argp)
{
	SceUInt64 lastTs = 0;
	SceUInt64 standbyHoldStart = (SceUInt64)-1;
	SceUInt64 standbyHoldCur = 0;
	SceUInt32 prevBtn = 0;
	int resetCnt = 0;
	int ret = 0;
	SceUInt32 outBits = 0;
	SceCtrlData pads[64];

	(void)args;
	(void)argp;
	PD_LOG_DBG("utilTest.c", 1327, "%s() : thread start\n", "_pdFactKeyInputStandbyThread");

	for (;;) {
		int pollRet = sceKernelPollEventFlag(s_keyStandbyEvf, 1u, 3u, &outBits);
		if (pollRet < 0 && pollRet != SCE_KERNEL_ERROR_EVF_COND) {
			PD_LOG_ERR("utilTest.c", 1341, "sceKernelPollEventFlag(), ret=0x%08x\n", pollRet);
			ret = pollRet;
			break;
		}
		if (pollRet == 0) {
			ret = 0;
			break;
		}

		sceKernelDelayThread(500000);
		{
			int cnt = sceCtrlPeekBufferPositive(0, pads, 64);
			if (cnt < 0) {
				PD_LOG_ERR("utilTest.c", 1354, "sceCtrlPeekBufferPositive(), ret=0x%08x\n", cnt);
				ret = cnt;
				break;
			}
			if (cnt > 0) {
				int i, triggerDump = 0;
				for (i = 0; i < cnt; i++) {
					if (lastTs < pads[i].timeStamp) {
						SceUInt32 b = pads[i].buttons;
						/* Emergency standby combo: UP + L + R + CROSS (0x5310) */
						if ((b & 0x5310u) != 0x5310u || (b & 0xCFF7ACEFu) != 0u)
							standbyHoldStart = pads[i].timeStamp;
						else
							standbyHoldCur = pads[i].timeStamp;

						/* Debug ring-buffer dump combo: RIGHT + L + R + CROSS + SQUARE (0xC320) */
						if ((b & 0xC320u) == 0xC320u) {
							if ((b & 0xCFF7FFFFu) != prevBtn) {
								prevBtn = b & 0xCFF7FFFFu;
								triggerDump = 1;
							}
						} else {
							prevBtn = b & 0xCFF7FFFFu;
						}
					}
				}
				lastTs = pads[cnt - 1].timeStamp;

				if (triggerDump) {
					pdDbgPrint("************* write *******************\n");
					if (pdDbgPrintDumpFile() >= 0) {
						vshLedSetModeWrapper(1, 1, SCE_NULL);
						sceKernelDelayThread(1000000);
						vshLedSetModeWrapper(1, 0, SCE_NULL);
					}
				}
			}
		}

		/* Held emergency standby combo for > 3.0 seconds (0x2DC6BF us) */
		if (standbyHoldStart < standbyHoldCur && (standbyHoldCur - standbyHoldStart) > 0x2DC6BFu) {
			int sret;
			pdLibLedSetPsOnOff(0);
			pdTestPowerStopArmCoreLoad();
			pdTestGxmStop();
			pdLibVnzVipStopAll();
			pdLibVideoEncStop(0);
			pdLibVideoDecStop();
			pdLibAudioSinOutStop(5000000);
			pdLibAudioPlayBufStop(5000000);
			pdLibAudioLoopbackStopEx(5000000);
			pdLibAudioRecStop(5000000);
			pdFactStopPowerSaveTimerStop();
			pdFactCheckMultiCnStop();
			pdTestStopSetFramebufThread();
			pdLibCommonPowerUnlock();
			sceDisplayWaitVblankStartCB();
			PD_LOG_DBG("utilTest.c", 1406, "scePowerRequestStandby() start\n");
			sret = scePowerRequestStandby();
			PD_LOG_DBG("utilTest.c", 1408, "scePowerRequestStandby() end, ret=0x%08x\n", sret);
			for (;;)
				sceKernelDelayThread(1000000);
		}

		if (s_autoResetMode != 0) {
			PD_LOG_DBG("utilTest.c", 1418, "resetMode=%d. resetCnt=%d\n", s_autoResetMode, resetCnt);
			if (++resetCnt > 30) {
				int uret = pdLibCommonPowerUnlock();
				PD_LOG_DBG("utilTest.c", 1423, "pdLibCommonPowerUnlock() : 0x%08x\n", uret);
				if (s_autoResetMode == 1) {
					int sret;
					PD_LOG_DBG("utilTest.c", 1427, "scePowerRequestStandby() start\n");
					sret = scePowerRequestStandby();
					PD_LOG_DBG("utilTest.c", 1429, "scePowerRequestStandby() end, ret=0x%08x\n", sret);
				} else if (s_autoResetMode == 2) {
					int cret;
					PD_LOG_DBG("utilTest.c", 1433, "scePowerRequestColdReset() start\n");
					cret = scePowerRequestColdReset();
					PD_LOG_DBG("utilTest.c", 1435, "scePowerRequestColdReset() end, ret=0x%08x\n", cret);
				}
				resetCnt = 0;
				s_autoResetMode = 0;
			}
		}
	}

	PD_LOG_DBG("utilTest.c", 1446, "%s() : thread end\n", "_pdFactKeyInputStandbyThread");
	sceKernelExitThread(ret);
	return ret;
}

/* 0x810043c8 / 0x81004434 / 0x810044a0 */
int pdTestSetSuspendTrigger(void)
{
	int ret;
	PD_LOG_DBG("utilTest.c", 1147, "called %s\n", "pdTestSetSuspendTrigger");
	ret = sceKernelSetEventFlag(s_setFbEvf, 2u);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 1150, "sceKernelSetEventFlag : 0x%08x\n", ret);
	return ret;
}

int pdTestSetColdResetTrigger(void)
{
	int ret;
	PD_LOG_DBG("utilTest.c", 1164, "called %s\n", "pdTestSetColdResetTrigger");
	ret = sceKernelSetEventFlag(s_setFbEvf, 8u);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 1167, "sceKernelSetEventFlag : 0x%08x\n", ret);
	return ret;
}

int pdTestPostCmdExecTrigger(void)
{
	int ret;
	PD_LOG_DBG("utilTest.c", 1182, "called %s\n", "pdTestPostCmdExecTrigger");
	ret = sceKernelSetEventFlag(s_setFbEvf, 4u);
	if (ret < 0)
		PD_LOG_ERR("utilTest.c", 1185, "sceKernelSetEventFlag : 0x%08x\n", ret);
	return ret;
}

/* 0x8100450c: pdTestKeyInputStandbyStart */
int pdTestKeyInputStandbyStart(void)
{
	int ret;

	PD_LOG_DBG("utilTest.c", 1209, "called %s\n", "pdTestKeyInputStandbyStart");
	if (s_keyStandbyTid >= 0) {
		PD_LOG_ERR("utilTest.c", 1212, "InputKeyStanby Already Started ...\n");
		return FACT_ERR_KEY_STBY_ALREADY_STARTED;
	}

	s_keyStandbyEvf = sceKernelCreateEventFlag("_pdFactKeyInputStandbyEvent", 0, 0, SCE_NULL);
	if (s_keyStandbyEvf < 0) {
		ret = s_keyStandbyEvf;
		PD_LOG_ERR("utilTest.c", 1222, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
	} else {
		s_keyStandbyTid = sceKernelCreateThread("_pdFactKeyInputStandbyThread",
		                                        _pdFactKeyInputStandbyThread,
		                                        FACT_THREAD_PRIO_NORM, 0x1000u, 0,
		                                        FACT_CPU_AFFINITY_ALL, SCE_NULL);
		if (s_keyStandbyTid < 0) {
			ret = s_keyStandbyTid;
			PD_LOG_ERR("utilTest.c", 1235, "sceKernelCreateThread(), ret=0x%08x\n", ret);
		} else {
			ret = sceKernelStartThread(s_keyStandbyTid, 0, SCE_NULL);
			if (ret >= 0)
				return ret;
			PD_LOG_ERR("utilTest.c", 1241, "sceKernelStartThread(), ret=0x%08x\n", ret);
		}
	}

	if (s_keyStandbyTid >= 0)
		sceKernelDeleteThread(s_keyStandbyTid);
	if (s_keyStandbyEvf >= 0)
		sceKernelDeleteEventFlag(s_keyStandbyEvf);
	s_keyStandbyTid = -1;
	s_keyStandbyEvf = -1;
	return ret;
}

/* 0x81004690: pdTestKeyInputStandbyStop */
int pdTestKeyInputStandbyStop(void)
{
	int ret, stat = 0;
	SceUInt32 timeout = 5000000;

	PD_LOG_DBG("utilTest.c", 1271, "called %s\n", "pdTestKeyInputStandbyStop");
	if (s_keyStandbyTid < 0) {
		PD_LOG_ERR("utilTest.c", 1273, "InputKeyStanby Already Stopped ...\n");
		return FACT_ERR_KEY_STBY_ALREADY_STOPPED;
	}

	sceKernelSetEventFlag(s_keyStandbyEvf, 1u);
	ret = sceKernelWaitThreadEndCB(s_keyStandbyTid, &stat, &timeout);
	if (ret < 0) {
		PD_LOG_ERR("utilTest.c", 1283, "sceKernelWaitThreadEndCB(), ret=0x%08x\n", ret);
	} else if (stat < 0) {
		PD_LOG_ERR("utilTest.c", 1286, "KeyInputStandbyThread = 0x%08x\n", stat);
		ret = stat;
	} else {
		ret = sceKernelDeleteEventFlag(s_keyStandbyEvf);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 1293, "sceKernelDeleteEventFlag(), ret=0x%08x\n", ret);
		} else {
			ret = sceKernelDeleteThread(s_keyStandbyTid);
			if (ret < 0)
				PD_LOG_ERR("utilTest.c", 1299, "sceKernelDeleteThread(), ret=0x%08x\n", ret);
		}
	}
	s_keyStandbyTid = -1;
	s_keyStandbyEvf = -1;
	return ret;
}

/* 0x810047e4: pdTestSetAutoResetMode */
int pdTestSetAutoResetMode(int mode)
{
	s_autoResetMode = mode;
	return 0;
}

/* 0x810047f8: deleteCommandList / pdTestAdvanceCommandList */
int pdTestAdvanceCommandList(void)
{
	FactCmdNode *node = g_factInfo.cmdHead;
	if (node == SCE_NULL) {
		PD_LOG_ERR("utilTest.c", 1508, "Not found pointer\n");
		return FACT_ERR_CMD_LIST_EMPTY;
	}
	g_factInfo.cmdHead = node->next;
	if (g_factInfo.cmdHead == SCE_NULL)
		g_factInfo.cmdTail = SCE_NULL;
	free(node);
	return 0;
}

/* 0x81004848: getCommandList / pdTestGetCommandFromList */
int pdTestGetCommandFromList(SceUInt8 *outCmdId)
{
	if (outCmdId == SCE_NULL) {
		PD_LOG_ERR("utilTest.c", 1533, "Parameter Error\n");
		return FACT_ERR_INVALID_ARG;
	}
	if (g_factInfo.cmdHead == SCE_NULL) {
		PD_LOG_ERR("utilTest.c", 1540, "%s, %d\n", "getCommandList", 1540);
		return FACT_ERR_CMD_LIST_EMPTY;
	}
	*outCmdId = g_factInfo.cmdHead->cmdId;
	return 0;
}

/* 0x810048d4: insertCommandList */
int insertCommandList(FactCmdList *list, SceUInt8 cmdId)
{
	FactCmdNode *node;

	PD_LOG_DBG("utilTest.c", 1560, "%s : %d\n", "insertCommandList", 1560);
	if (list == SCE_NULL) {
		PD_LOG_ERR("utilTest.c", 1563, "Parameter error.\n");
		return FACT_ERR_INVALID_ARG;
	}
	node = (FactCmdNode *)malloc(sizeof(FactCmdNode));
	if (node == SCE_NULL)
		return FACT_ERR_CMD_LIST_NOMEM;
	node->next     = list->head;
	node->reserved = 0;
	node->cmdId    = cmdId;
	list->head     = node;
	if (list->tail == SCE_NULL)
		list->tail = node;
	return 0;
}

/* 0x81004978: addCommandList */
int addCommandList(SceUInt8 cmdId)
{
	FactCmdNode *node = (FactCmdNode *)malloc(sizeof(FactCmdNode));
	if (node == SCE_NULL)
		return FACT_ERR_CMD_LIST_NOMEM;
	node->next     = SCE_NULL;
	node->reserved = 0;
	node->cmdId    = cmdId;
	if (g_factInfo.cmdTail != SCE_NULL)
		g_factInfo.cmdTail->next = node;
	g_factInfo.cmdTail = node;
	if (g_factInfo.cmdHead == SCE_NULL)
		g_factInfo.cmdHead = node;
	g_factInfo.cmdCount++;
	return 0;
}

int pdTestInitCommandList(void)
{
	while (g_factInfo.cmdHead != SCE_NULL)
		pdTestAdvanceCommandList();
	g_factInfo.cmdCount = 0;
	g_factInfo.cmdIndex = 0;
	return 0;
}

int pdTestLoadCommandList(void)
{
	SceUInt8 leaf[512];
	int ret, i;

	pdTestInitCommandList();
	memset(leaf, 0, sizeof(leaf));
	ret = pdLibLeaf0118Read(leaf, sizeof(leaf));
	if (ret >= 0 && leaf[0] > 0 && leaf[0] <= 44) {
		for (i = 0; i < (int)leaf[0]; i++)
			addCommandList(leaf[1 + i]);
	} else {
		addCommandList(0x00);
	}
	return 0;
}

/* 0x810049e4: pdTestDisplayMicroUsbState */
int pdTestDisplayMicroUsbState(SceUInt32 microUsbInfo)
{
	if ((pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) == 0 ||
	    (g_factInfo.flags & FACT_FLAG_HEADLESS) != 0 ||
	    g_factInfo.cmdMode == 0) {
		return 0;
	}
	_drawMicroUsbInfo(microUsbInfo);
	return 0;
}

/* 0x81004a30: pdTestDisplayStartTitle */
int pdTestDisplayStartTitle(const char *title)
{
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	char buf[32];

	_initMainSurface(&surf);
	style.sizeOrAlign = 0;
	style.fgColor     = 0x00FFFFFFu;
	style.bgColor     = 0;

	pdTestClearMainFb();
	pdLibSetPoint(&pt, 480, 100);
	snprintf(buf, sizeof(buf), "[ %s TEST ]", title ? title : "");
	pdLibFontDraw(&surf, &pt, buf, &style);
	return pdTestDisplayMicroUsbState(g_factInfo.microUsbInfo);
}

/* 0x81004acc: pdTestDisplayStartTitleWait */
int pdTestDisplayStartTitleWait(const char *title)
{
	pdTestDisplayStartTitle(title);
	return pdTestDisplayErrorWait();
}

/* 0x81004adc: pdTestDisplayStartTitleWithCtrl */
int pdTestDisplayStartTitleWithCtrl(const char *title, SceUInt8 ctrlMask)
{
	PD_LOG_DBG("utilTest.c", 417, "Called %s\n", "pdTestDisplayStartTitleWithCtrl");
	pdTestDisplayStartTitle(title);
	return pdTestWaitKeyCtrlNum2(ctrlMask, 5, 5);
}

/* 0x81004c20: pdTestDisplayConfirmCancel */
int pdTestDisplayConfirmCancel(const char *title)
{
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	SceUInt32 key = 0;
	int ret;

	_initMainSurface(&surf);
	style.sizeOrAlign = 1;
	style.fgColor     = 0x0000FFFFu;
	style.bgColor     = 0;
	pdLibSetPoint(&pt, 480, 200);

	for (;;) {
		pdTestDisplayStartTitle(title);
		pdLibFontDraw(&surf, &pt, "START(Circle) or Cancel(Cross) ?", &style);
		ret = pdTestWaitCircleOrCrossKey(&key);
		if (key != SCE_CTRL_CROSS)
			return ret;

		pdTestDisplayStartTitle(title);
		pdLibFontDraw(&surf, &pt, "Really cancel? Y(Circle) or N(Cross)?", &style);
		ret = pdTestWaitCircleOrCrossKey(&key);
		if (ret < 0) {
			PD_LOG_ERR("utilTest.c", 632, "pdTestWaitCircleOrCrossKey() : 0x%08x\n", ret);
			return ret;
		}
		if (key == SCE_CTRL_CIRCLE)
			return FACT_ERR_CANCELED;
	}
}

/* 0x81004d38: pdTestDisplayResultWait */
int pdTestDisplayResultWait(const char *title, int resultCode)
{
	PdPoint ptRes, ptCode;
	PdFontStyle style;
	PdDrawSurface surf;
	char codeBuf[16];

	pdTestDisplayStartTitle(title);
	_initMainSurface(&surf);
	style.sizeOrAlign = 0;
	style.bgColor     = 0;
	pdLibSetPoint(&ptRes, 480, 200);
	pdLibSetPoint(&ptCode, 480, 250);

	if (resultCode < 0) {
		style.fgColor = 0x000000FFu;
		pdLibFontDraw(&surf, &ptRes, "FAIL", &style);
		snprintf(codeBuf, sizeof(codeBuf), "0x%08x", (unsigned)resultCode);
		pdLibFontDraw(&surf, &ptCode, codeBuf, &style);
	} else {
		style.fgColor = 0x0000FF00u;
		pdLibFontDraw(&surf, &ptRes, "PASS", &style);
	}
	return pdTestDisplayErrorWait();
}

/* 0x81004e44: pdTestDisplayResultWithCtrl */
int pdTestDisplayResultWithCtrl(const char *title, int resultCode, SceUInt8 ctrlMask)
{
	PdPoint ptRes, ptCode;
	PdFontStyle style;
	PdDrawSurface surf;
	char codeBuf[16];

	pdTestDisplayStartTitle(title);
	_initMainSurface(&surf);
	style.sizeOrAlign = 0;
	style.bgColor     = 0;
	pdLibSetPoint(&ptRes, 480, 200);
	pdLibSetPoint(&ptCode, 480, 250);

	if (resultCode < 0) {
		style.fgColor = 0x000000FFu;
		pdLibFontDraw(&surf, &ptRes, "FAIL", &style);
		snprintf(codeBuf, sizeof(codeBuf), "0x%08x", (unsigned)resultCode);
		pdLibFontDraw(&surf, &ptCode, codeBuf, &style);
	} else {
		style.fgColor = 0x0000FF00u;
		pdLibFontDraw(&surf, &ptRes, "PASS", &style);
	}
	return pdTestWaitKeyCtrlNum2(ctrlMask, 5, 5);
}

/* 0x81004f58: pdTestDisplayMessage */
int pdTestDisplayMessage(const char *title, const char *msg)
{
	PdPoint pt;
	PdFontStyle style;
	PdDrawSurface surf;
	char buf[64];

	_initMainSurface(&surf);
	style.sizeOrAlign = 0;
	style.fgColor     = 0x00FFFFFFu;
	style.bgColor     = 0;

	pdTestClearMainFb();
	pdLibSetPoint(&pt, 480, 100);
	snprintf(buf, sizeof(buf), "[ %s TEST ]", title ? title : "");
	pdLibFontDraw(&surf, &pt, buf, &style);

	pdLibSetPoint(&pt, 480, 200);
	snprintf(buf, sizeof(buf), "%s", msg ? msg : "");
	style.sizeOrAlign = 1;
	pdLibFontDraw(&surf, &pt, buf, &style);
	return pdTestDisplayMicroUsbState(g_factInfo.microUsbInfo);
}
