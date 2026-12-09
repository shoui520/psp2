/*
 * NGP/kermit/src/application/factTest/factTest.c
 *
 * Full IDA-faithful reimplementation of Sony's SDK 4.00 factTest.c
 * (0x8100031c..0x810014d4 + main @ 0x810365ac):
 *   - 29-entry command dispatch table (0x810E0528)
 *   - Power save cancel thread (_pdFactStopPowerTickThread)
 *   - Multi-connector UART & Micro-USB observer threads
 *   - Micro-USB state display thread
 *   - Hardware detection, LCD init, config/updater boot, main dispatch & standby
 */

#include "factTest.h"

FactTestInfo       g_factInfo;
SceUID             g_factCurrentIfMutex  = -1;
SceUID             g_factChangingIfMutex = -1;
SceUID             g_factFbMemUid[2]     = { -1, -1 };
SceDisplayFrameBuf g_factFbParam[2];
volatile int       g_factJigStopFlag     = 0;

static SceUID s_pwrCancelEvf   = -1; /* 0x818EC084 */
static SceUID s_uartObserveEvf = -1; /* 0x818EC088 */
static SceUID s_usbDispEvf     = -1; /* 0x818EC090 */
static SceUID s_pwrCancelTid   = -1; /* 0x818EC094 */
static SceUID s_uartObserveTid = -1; /* 0x818EC098 */
static SceUID s_usbDispTid     = -1; /* 0x818EC09C */

static SceUInt32 s_microUsbPortInfo = 0; /* 0x818F09A0 */
static int       s_microUsbAudioOut = 0; /* 0x818F09A4 */

/* Interface switch commands 0x71..0x75 (0x8100031c..0x81000394) */
static int _cmdSetIfUart(void)   { g_factInfo.next_interface = FACT_IF_UART;  return 0; }
static int _cmdSetIfUsb(void)    { g_factInfo.next_interface = FACT_IF_USB;   return 0; }
static int _cmdSetIfEther(void)  { g_factInfo.next_interface = FACT_IF_ETHER; return 0; }
static int _cmdSetIfAuto(void)   { g_factInfo.next_interface = FACT_IF_AUTO;  return 0; }
static int _cmdSetIfReopen(void) { g_factInfo.ifReopenFlag = 1;               return 0; }

int pdFactSetNextInterface(SceUInt8 iface)
{
	g_factInfo.next_interface = iface;
	return 0;
}

int pdFactSetIfReopenFlag(void)
{
	g_factInfo.ifReopenFlag = 1;
	return 0;
}

/* 0x81001178 / 0x81001188 */
int pdFactGetCurrentInterface(void)
{
	return (int)g_factInfo.current_interface;
}

int pdFactSetCurrentInterface(SceUInt8 iface)
{
	g_factInfo.current_interface = iface;
	return 0;
}

/* Exact 29-entry Command Dispatch Table (mirrors 0x810E0528 in ELF) */
static const FactCommandEntry s_factCmdTable[29] = {
	{ 0x00, 0, 0, pdTestManualMenu,         SCE_NULL,         0 },
	{ 0x01, 0, 0, pdTestManualFactory,      SCE_NULL,         0 },
	{ 0x02, 1, 0, pdTestJigPreSmt,          pdTestJigCmdLoop, 3 },
	{ 0x03, 1, 0, pdTestJigPreFatp,         pdTestJigCmdLoop, 3 },
	{ 0x04, 1, 0, pdTestJigPreIdWrite,      pdTestJigCmdLoop, 2 },
	{ 0x05, 0, 0, pdTestJigPreAging,        SCE_NULL,         0 },
	{ 0x07, 1, 0, pdTestJigPreRf,           pdTestJigCmdLoop, 0 },
	{ 0x08, 0, 0, pdTestHdmiRun,            SCE_NULL,         0 },
	{ 0x09, 1, 0, pdTestJigPreCamera,       pdTestJigCmdLoop, 0 },
	{ 0x0A, 1, 0, pdTestJigPreTouchAudio,   pdTestJigCmdLoop, 0 },
	{ 0x0B, 1, 0, pdTestJigPreProcess,      pdTestJigCmdLoop, 0 },
	{ 0x0C, 0, 0, pdTestManualVisual,       SCE_NULL,         0 },
	{ 0x0E, 0, 0, pdTestCtrlRun,            SCE_NULL,         0 },
	{ 0x14, 0, 0, pdTestCompassRun,         SCE_NULL,         0 },
	{ 0x17, 0, 0, pdTestObjectMovementRun,  SCE_NULL,         0 },
	{ 0x11, 1, 0, pdTestJigPreDolce1,       pdTestJigCmdLoop, 3 },
	{ 0x12, 1, 0, pdTestJigPreDolce2,       pdTestJigCmdLoop, 3 },
	{ 0x13, 0, 0, pdTestManualAging,        SCE_NULL,         0 },
	{ 0x0D, 0, 0, pdTestManualDisplayCheck, SCE_NULL,         0 },
	{ 0x0F, 1, 0, pdTestJigPreIntg,         pdTestJigCmdLoop, 0 },
	{ 0x15, 1, 0, pdTestJigPreFatp,         pdTestJigCmdLoop, 3 },
	{ 0x16, 0, 0, pdTestReceivingRun,       SCE_NULL,         0 },
	{ 0x18, 0, 0, pdTestJigPreNoop,         SCE_NULL,         0 },
	{ 0x71, 2, 0, _cmdSetIfUart,            SCE_NULL,         0 },
	{ 0x72, 2, 0, _cmdSetIfUsb,             SCE_NULL,         0 },
	{ 0x73, 2, 0, _cmdSetIfEther,           SCE_NULL,         0 },
	{ 0x74, 2, 0, _cmdSetIfAuto,            SCE_NULL,         0 },
	{ 0x75, 2, 0, _cmdSetIfReopen,          SCE_NULL,         0 },
	{ 0x00, 0, 0, SCE_NULL,                 SCE_NULL,         0 }
};

/* 0x81000394: _pdFactStopPowerTickThread */
static int _pdFactStopPowerTickThread(SceSize args, void *argp)
{
	int ret;
	SceUInt32 outBits = 0;

	(void)args;
	(void)argp;
	PD_LOG_DBG("factTest.c", 1051, "%s() : thread start\n", "_pdFactStopPowerTickThread");

	for (;;) {
		ret = sceKernelPollEventFlag(s_pwrCancelEvf, 1u, 3u, &outBits);
		if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
			PD_LOG_ERR("factTest.c", 1061, "sceKernelPollEventFlag(), ret=0x%08x\n", ret);
			break;
		}
		if (ret == 0)
			break;

		ret = sceDisplayWaitVblankStartCB();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 1069, "sceDisplayWaitVblankStart : 0x%08x\n", ret);
			break;
		}
		ret = sceKernelPowerTick(0);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 1075, "sceKernelPowerTick : 0x%08x\n", ret);
			break;
		}
	}

	PD_LOG_DBG("factTest.c", 1081, "%s() : thread end\n", "_pdFactStopPowerTickThread");
	sceKernelExitThread(ret);
	return ret;
}

/* 0x810004ac: _checkMicroUsbCallback */
static int _checkMicroUsbCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)common;
	s_microUsbPortInfo = (SceUInt32)notifyArg;
	PD_LOG_DBG("factTest.c", 1229, "_checkMicroUsbCallback, microUsbInfo=0x%08x\n", notifyArg);
	sceKernelSetEventFlag(s_uartObserveEvf, 2u);
	return 0;
}

/* 0x810004f8: _pdFactUartObserveThread */
static int _pdFactUartObserveThread(SceSize args, void *argp)
{
	int ret;
	SceUInt32 curInfo = 0;
	SceUInt16 prevInfo;
	SceUInt32 outBits = 0;

	(void)args;
	(void)argp;
	PD_LOG_DBG("factTest.c", 1396, "%s() : thread start\n", "_pdFactUartObserveThread");

	ret = ScePdUart_7DD853FC(&curInfo);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 1399, "scePdUartGetMultiCnInfo : 0x%08x\n", ret);
	} else {
		prevInfo = (SceUInt16)curInfo;
		for (;;) {
			ret = sceKernelPollEventFlag(s_uartObserveEvf, 1u, 3u, &outBits);
			if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
				PD_LOG_ERR("factTest.c", 1412, "sceKernelPollEventFlag(), ret=0x%08x\n", ret);
				break;
			}
			if (ret == 0)
				break;

			ret = ScePdUart_7DD853FC(&curInfo);
			if (ret < 0) {
				PD_LOG_ERR("factTest.c", 1420, "scePdUartGetMultiCnInfo : 0x%08x\n", ret);
				break;
			}

			if ((((prevInfo ^ (SceUInt16)curInfo) & 0x780u) != 0) &&
			    ((curInfo & 0x80u) != 0) &&
			    ((curInfo & 0x700u) != 0) &&
			    g_factInfo.current_interface == FACT_IF_ETHER) {
				ret = ScePdUart_7314701F(1);
				if (ret < 0) {
					PD_LOG_ERR("factTest.c", 1436,
					           "scePdUartMultiCnSelectUartPort(), ret=0x%08x\n", ret);
					break;
				}
			}
			prevInfo = (SceUInt16)curInfo;
			sceKernelDelayThread(500000);
		}
	}

	PD_LOG_DBG("factTest.c", 1447, "%s() : thread end\n", "_pdFactUartObserveThread");
	sceKernelExitThread(ret);
	return ret;
}

/* 0x81000694: _pdFactMicroUsbObserveThread */
static int _pdFactMicroUsbObserveThread(SceSize args, void *argp)
{
	SceUID cb;
	int ret;
	SceUInt32 outBits = 0;

	(void)args;
	(void)argp;
	PD_LOG_DBG("factTest.c", 1322, "%s() : thread start\n", "_pdFactMicroUsbObserveThread");

	cb = sceKernelCreateCallback("pdFactMicroUsbCallback", 0, _checkMicroUsbCallback, SCE_NULL);
	if (cb < 0) {
		PD_LOG_ERR("factTest.c", 1327, "sceKernelCreateCallback() ret=0x%x\n", cb);
		ret = cb;
	} else {
		ret = pdLibCommonAddMicroUsbCallback(cb);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 1335, "pdLibCommonAddMicroUsbCallback(), ret=0x%08x\n", ret);
		} else {
			for (;;) {
				ret = sceKernelWaitEventFlagCB(s_uartObserveEvf, 3u, 3u, &outBits, SCE_NULL);
				if (ret < 0) {
					PD_LOG_ERR("factTest.c", 1345, "sceKernelPollEventFlag(), ret=0x%08x\n", ret);
					break;
				}
				if ((outBits & 1u) != 0) {
					ret = pdLibCommonDeleteMicroUsbCallback(cb);
					if (ret < 0)
						PD_LOG_ERR("factTest.c", 1365,
						           "pdLibCommonDeleteMicroUsbCallback(), ret=0x%08x\n", ret);
					break;
				}
				if ((outBits & 2u) != 0) {
					SceUInt32 portInfo = s_microUsbPortInfo;
					int r = 0;

					PD_LOG_DBG("factTest.c", 1244, "_checkMicroUsb, portInfo=0x%08x\n", portInfo);
					if ((portInfo & 0xFF00u) == 0x0400u) {
						if ((portInfo & 0xFF0000u) != 0x020000u) {
							sceKernelLockMutex(g_factChangingIfMutex, 1, SCE_NULL);
							if (g_factInfo.current_interface == FACT_IF_ETHER) {
								r = ScePdSyscon_A71C4DCC(2);
								if (r < 0)
									PD_LOG_ERR("factTest.c", 1256,
									           "scePdSysconSetMicroUsbPort() : 0x%08x\n", r);
								if (g_pdSerialActiveCtx != SCE_NULL &&
								    g_pdSerialActiveCtx->ops != SCE_NULL &&
								    g_pdSerialActiveCtx->ops->write != SCE_NULL) {
									g_pdSerialActiveCtx->ops->write("UUU", 3);
								}
							}
							sceKernelUnlockMutex(g_factChangingIfMutex, 1);
						}
						if (s_microUsbAudioOut != 0) {
							PD_LOG_DBG("factTest.c", 1293, "portInfo: Not Audio, Set HP Out\n");
							r = pdLibAudioDevOutputSelect(0, 1);
							if (r < 0)
								PD_LOG_ERR("factTest.c", 1299,
								           "pdLibAudioDevOutputSelect(), ret=0x%08x\n", r);
							else
								s_microUsbAudioOut = 0;
						}
					} else if ((portInfo & 0xFD00u) == 0x0100u) {
						if ((portInfo & 0xFF0000u) != 0x010000u &&
						    pdTestAudioGetMicroUsbAutoCtrl() != 0) {
							int sret = ScePdSyscon_A71C4DCC(1);
							if (sret < 0)
								PD_LOG_ERR("factTest.c", 1276,
								           "scePdSysconSetMicroUsbPort() : 0x%08x\n", sret);
							r = pdLibAudioDevOutputSelect(0, 4);
							if (r < 0)
								PD_LOG_ERR("factTest.c", 1283,
								           "pdLibAudioDevOutputSelect(), ret=0x%08x\n", r);
							else
								s_microUsbAudioOut = 1;
						}
					} else if (s_microUsbAudioOut != 0) {
						PD_LOG_DBG("factTest.c", 1293, "portInfo: Not Audio, Set HP Out\n");
						r = pdLibAudioDevOutputSelect(0, 1);
						if (r < 0)
							PD_LOG_ERR("factTest.c", 1299,
							           "pdLibAudioDevOutputSelect(), ret=0x%08x\n", r);
						else
							s_microUsbAudioOut = 0;
					}
					if (r < 0)
						PD_LOG_ERR("factTest.c", 1355, "_checkMicroUsb(), ret=0x%08x\n", r);
				}
			}
		}

		{
			int dret = sceKernelDeleteCallback(cb);
			if (dret < 0) {
				PD_LOG_ERR("factTest.c", 1373, "sceKernelDeleteCallback(), ret=0x%x\n", dret);
				if (ret >= 0)
					ret = dret;
			}
		}
	}

	PD_LOG_DBG("factTest.c", 1380, "%s() : thread end\n", "_pdFactMicroUsbObserveThread");
	sceKernelExitThread(ret);
	return ret;
}

/* 0x81000bb0: _displayMicroUsbInfoCallback */
static int _displayMicroUsbInfoCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	int ret;

	(void)notifyId;
	(void)notifyCount;
	(void)common;
	g_factInfo.microUsbInfo = (SceUInt32)notifyArg;
	ret = pdTestDisplayMicroUsbState((SceUInt32)notifyArg);
	if (ret < 0)
		PD_LOG_ERR("factTest.c", 1495, "displayMicroUsbState() : 0x%08x\n", ret);
	return ret;
}

/* 0x81000a14: _pdFactDisplayMicroUsbStateThread */
static int _pdFactDisplayMicroUsbStateThread(SceSize args, void *argp)
{
	SceUID cb;
	int ret;
	SceUInt32 outBits = 0;

	(void)args;
	(void)argp;
	PD_LOG_DBG("factTest.c", 1516, "%s() : thread start\n", "_pdFactDisplayMicroUsbStateThread");

	cb = sceKernelCreateCallback("pdFactDisplayMicroUsbInfoCallback", 0,
	                             _displayMicroUsbInfoCallback, SCE_NULL);
	if (cb < 0) {
		PD_LOG_ERR("factTest.c", 1521, "sceKernelCreateCallback() : 0x%08x\n", cb);
		ret = cb;
	} else {
		ret = pdLibCommonAddMicroUsbCallback(cb);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 1529, "pdLibCommonAddMicroUsbCallback() : 0x%08x\n", ret);
		} else {
			for (;;) {
				ret = sceKernelPollEventFlag(s_usbDispEvf, 1u, 3u, &outBits);
				if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
					PD_LOG_ERR("factTest.c", 1540, "sceKernelPollEventFlag() : 0x%08x\n", ret);
					break;
				}
				if (ret == 0) {
					ret = pdLibCommonDeleteMicroUsbCallback(cb);
					if (ret < 0)
						PD_LOG_ERR("factTest.c", 1554,
						           "pdLibCommonDeleteMicroUsbCallback() : 0x%08x\n", ret);
					break;
				}
				sceKernelDelayThreadCB(100000);
			}
		}

		{
			int dret = sceKernelDeleteCallback(cb);
			if (dret < 0) {
				PD_LOG_ERR("factTest.c", 1562, "sceKernelDeleteCallback() : 0x%08x\n", dret);
				if (ret >= 0)
					ret = dret;
			}
		}
	}

	PD_LOG_DBG("factTest.c", 1568, "%s() : thread end\n", "_pdFactDisplayMicroUsbStateThread");
	sceKernelExitThread(ret);
	return ret;
}

/* 0x81000bfc: pdFactStopPowerSaveTimerStart */
int pdFactStopPowerSaveTimerStart(void)
{
	int ret;

	if (s_pwrCancelTid >= 0) {
		PD_LOG_ERR("factTest.c", 940, "CancelPowerSaveTimer Already Started ...\n");
		return FACT_ERR_PWR_TICK_ALREADY_STARTED;
	}

	s_pwrCancelEvf = sceKernelCreateEventFlag("_pdFactPwrCancelEvent", 0, 0, SCE_NULL);
	if (s_pwrCancelEvf < 0) {
		ret = s_pwrCancelEvf;
		PD_LOG_ERR("factTest.c", 950, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
	} else {
		s_pwrCancelTid = sceKernelCreateThread("_pdFactPwrCancelThread",
		                                       _pdFactStopPowerTickThread,
		                                       FACT_THREAD_PRIO_LOW, 0x1000u, 0,
		                                       FACT_CPU_AFFINITY_ALL, SCE_NULL);
		if (s_pwrCancelTid < 0) {
			ret = s_pwrCancelTid;
			PD_LOG_ERR("factTest.c", 963, "sceKernelCreateThread(), ret=0x%08x\n", ret);
		} else {
			ret = sceKernelStartThread(s_pwrCancelTid, 0, SCE_NULL);
			if (ret >= 0)
				return ret;
			PD_LOG_ERR("factTest.c", 969, "sceKernelStartThread(), ret=0x%08x\n", ret);
		}
	}

	if (s_pwrCancelTid >= 0)
		sceKernelDeleteThread(s_pwrCancelTid);
	if (s_pwrCancelEvf >= 0)
		sceKernelDeleteEventFlag(s_pwrCancelEvf);
	s_pwrCancelTid = -1;
	s_pwrCancelEvf = -1;
	return ret;
}

/* 0x81000d60: pdFactStopPowerSaveTimerStop */
int pdFactStopPowerSaveTimerStop(void)
{
	int ret, stat = 0;
	SceUInt32 timeout = 5000000;

	if (s_pwrCancelTid < 0) {
		PD_LOG_ERR("factTest.c", 1002, "CancelPowerSaveTimer Already Stopped ...\n");
		return FACT_ERR_PWR_TICK_ALREADY_STOPPED;
	}

	sceKernelSetEventFlag(s_pwrCancelEvf, 1u);
	ret = sceKernelWaitThreadEndCB(s_pwrCancelTid, &stat, &timeout);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 1012, "sceKernelWaitThreadEndCB(), ret=0x%08x\n", ret);
	} else if (stat < 0) {
		PD_LOG_ERR("factTest.c", 1015, "KeyInputStandbyThread = 0x%08x\n", stat);
		ret = stat;
	} else {
		ret = sceKernelDeleteEventFlag(s_pwrCancelEvf);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 1022, "sceKernelDeleteEventFlag(), ret=0x%08x\n", ret);
		} else {
			ret = sceKernelDeleteThread(s_pwrCancelTid);
			if (ret < 0)
				PD_LOG_ERR("factTest.c", 1028, "sceKernelDeleteThread(), ret=0x%08x\n", ret);
		}
	}
	s_pwrCancelTid = -1;
	s_pwrCancelEvf = -1;
	return ret;
}

/* 0x81000e94: pdFactCheckMultiCnStart */
int pdFactCheckMultiCnStart(void)
{
	int ret;

	if (s_uartObserveTid >= 0) {
		PD_LOG_ERR("factTest.c", 1103, "MultiCnUart Ovserver Already Started ...\n");
		return FACT_ERR_UART_OBS_ALREADY_STARTED;
	}

	s_uartObserveEvf = sceKernelCreateEventFlag("_pdFactUartObserveEvent", 0, 0, SCE_NULL);
	if (s_uartObserveEvf < 0) {
		ret = s_uartObserveEvf;
		PD_LOG_ERR("factTest.c", 1113, "sceKernelCreateEventFlag(), ret=0x%08x\n", ret);
	} else {
		if ((pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) != 0) {
			ret = pdLibCommonStartCheckMicroUsb();
			if (ret < 0) {
				PD_LOG_ERR("factTest.c", 1121, "pdLibCommonStartCheckMicroUsb(), ret=0x%08x\n", ret);
				goto fail;
			}
			s_uartObserveTid = sceKernelCreateThread("_pdFactMicroUsbObserveThread",
			                                         _pdFactMicroUsbObserveThread,
			                                         FACT_THREAD_PRIO_NORM, 0x1000u, 0,
			                                         FACT_CPU_AFFINITY_ALL, SCE_NULL);
		} else {
			s_uartObserveTid = sceKernelCreateThread("_pdFactUartObserveThread",
			                                         _pdFactUartObserveThread,
			                                         FACT_THREAD_PRIO_NORM, 0x1000u, 0,
			                                         FACT_CPU_AFFINITY_ALL, SCE_NULL);
		}

		if (s_uartObserveTid < 0) {
			ret = s_uartObserveTid;
			PD_LOG_ERR("factTest.c", 1147, "sceKernelCreateThread(), ret=0x%08x\n", ret);
		} else {
			ret = sceKernelStartThread(s_uartObserveTid, 0, SCE_NULL);
			if (ret >= 0)
				return ret;
			PD_LOG_ERR("factTest.c", 1153, " Cannot work thread! (0x%08x)\n", ret);
		}
	}

fail:
	if (s_uartObserveTid >= 0)
		sceKernelDeleteThread(s_uartObserveTid);
	if (s_uartObserveEvf >= 0)
		sceKernelDeleteEventFlag(s_uartObserveEvf);
	s_uartObserveTid = -1;
	s_uartObserveEvf = -1;
	return ret;
}

/* 0x81001074: pdFactCheckMultiCnStop */
int pdFactCheckMultiCnStop(void)
{
	int ret, stat = 0;
	SceUInt32 timeout = 5000000;

	if (s_uartObserveTid < 0) {
		PD_LOG_ERR("factTest.c", 1185, "MultiCnUart Ovserver Already Stopped ...\n");
		return FACT_ERR_UART_OBS_ALREADY_STOPPED;
	}

	sceKernelSetEventFlag(s_uartObserveEvf, 1u);
	ret = sceKernelWaitThreadEndCB(s_uartObserveTid, &stat, &timeout);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 1195, "sceKernelWaitThreadEndCB(), ret=0x%08x\n", ret);
	} else if (stat < 0) {
		PD_LOG_ERR("factTest.c", 1198, "_pdFactUartObserveThread(), ret~0x%08x\n", ret);
	} else {
		ret = sceKernelDeleteEventFlag(s_uartObserveEvf);
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 1204, "sceKernelDeleteEventFlag(), ret=0x%08x\n", ret);
	}
	s_uartObserveTid = -1;
	s_uartObserveEvf = -1;
	return ret;
}

/* 0x8100119c: pdFactDisplayMicroUsbStateStart */
int pdFactDisplayMicroUsbStateStart(void)
{
	int ret;

	if (s_usbDispTid >= 0) {
		PD_LOG_ERR("factTest.c", 1583, "DiaplayMicroUsbState Already Started ...\n");
		return FACT_ERR_USB_DISP_ALREADY_STARTED;
	}

	s_usbDispEvf = sceKernelCreateEventFlag("_pdFactUartObserveEvent", 0, 0, SCE_NULL);
	if (s_usbDispEvf < 0) {
		ret = s_usbDispEvf;
		PD_LOG_ERR("factTest.c", 1594, "sceKernelCreateEventFlag() : 0x%08x\n", ret);
	} else {
		s_usbDispTid = sceKernelCreateThread("_pdFactDisplayMicroUsbStateThread",
		                                     _pdFactDisplayMicroUsbStateThread,
		                                     FACT_THREAD_PRIO_NORM, 0x1000u, 0,
		                                     FACT_CPU_AFFINITY_ALL, SCE_NULL);
		if (s_usbDispTid < 0) {
			ret = s_usbDispTid;
			PD_LOG_ERR("factTest.c", 1608, "sceKernelCreateThread() : 0x%08x\n", ret);
		} else {
			ret = sceKernelStartThread(s_usbDispTid, 0, SCE_NULL);
			if (ret >= 0)
				return ret;
			PD_LOG_ERR("factTest.c", 1614, " Cannot work thread! (0x%08x)\n", ret);
		}
	}

	if (s_usbDispTid >= 0)
		sceKernelDeleteThread(s_usbDispTid);
	if (s_usbDispEvf >= 0)
		sceKernelDeleteEventFlag(s_usbDispEvf);
	s_usbDispTid = -1;
	s_usbDispEvf = -1;
	return ret;
}

/* 0x81001300: pdFactDisplayMicroUsbStateStop */
int pdFactDisplayMicroUsbStateStop(void)
{
	int ret, stat = 0;
	SceUInt32 timeout = 5000000;

	if (s_usbDispTid < 0) {
		PD_LOG_ERR("factTest.c", 1645, "DiaplayMicroUsbState Ovserver Already Stopped ...\n");
		return FACT_ERR_USB_DISP_ALREADY_STOPPED;
	}

	sceKernelSetEventFlag(s_usbDispEvf, 1u);
	ret = sceKernelWaitThreadEndCB(s_usbDispTid, &stat, &timeout);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 1655, "sceKernelWaitThreadEndCB() : 0x%08x\n", ret);
	} else if (stat < 0) {
		PD_LOG_ERR("factTest.c", 1658, "_pdFactDisplayMicroUsbStateThread() : ~0x%08x\n", ret);
	} else {
		ret = sceKernelDeleteEventFlag(s_usbDispEvf);
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 1664, "sceKernelDeleteEventFlag() : 0x%08x\n", ret);
	}
	s_usbDispTid = -1;
	s_usbDispEvf = -1;
	return ret;
}

/* 0x81001404: pdFactGetMediaRoot */
const char *pdFactGetMediaRoot(void)
{
	SceIoStat st;
	const char *root;
	int hw;

	memset(&st, 0, sizeof(st));
	hw = pdLibCommonGetHwType();
	root = ((hw & FACT_HW_PORTABLE_MASK) != 0) ? "ux0:" : "host0:pddev/";

	if ((pdLibCommonGetHwType() & FACT_HW_DOLCE_MASK) != 0) {
		if (sceIoGetstat("sd0:factTest/factTest.self", &st) == 0) {
			PD_LOG_DBG("factTest.c", 1753, "sd0:\n");
			return "sd0:";
		}
		if (sceIoGetstat("ux0:factTest/factTest.self", &st) == 0) {
			PD_LOG_DBG("factTest.c", 1759, "ux0:\n");
			return "ux0:";
		}
	}
	return root;
}

int pdFactCheckI2cBus(void)
{
	SceUInt32 hwInfo = 0;
	return vshSysconGetHardwareInfoWrapper(&hwInfo);
}

static int _startUpLibrary(void)
{
	int hw = pdLibCommonGetHwType();
	int ret;
	PdJigCmdInitParam jigCfg;

	if ((hw & FACT_HW_PORTABLE_MASK) != 0 && (g_factInfo.flags & FACT_FLAG_HEADLESS) == 0) {
		ret = pdLibTouchModuleStart(0, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 362, "_pdLibTouchModuleStart(), ret=0x%08x\n", ret);
			return ret;
		}
	}

	ret = pdLibSdifModuleStart(0, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 370, "_pdLibSdifModuleStart(), ret=0x%08x\n", ret);
		return ret;
	}

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0) {
		ret = pdLibDispModuleStart(0, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 377, "_pdLibDispModuleStart(), ret=0x%08x\n", ret);
			return ret;
		}
	}

	ret = sceNetPrxStart();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 384, "_sceNetPrxStart(), ret=0x%08x\n", ret);
		return ret;
	}

	jigCfg.mode    = 1;
	jigCfg.version = 0x05095C01u; /* 84500481 */
	ret = pdLibJigCmdInit(&jigCfg);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 393, "pdLibJigCmdInit(), ret=0x%08x\n", ret);
		return ret;
	}
	return 0;
}

static int _pdTestInitLcd(void)
{
	int i, ret;

	for (i = 0; i < 2; i++) {
		void *base = SCE_NULL;
		SceUID uid = sceKernelAllocMemBlock("FrameBuffer", 0x09408060, 0x200000u, SCE_NULL);
		if (uid < 0) {
			PD_LOG_ERR("factTest.c", 418, "sceKernelAllocMemBlock 0x%08x\n", uid);
			return uid;
		}
		g_factFbMemUid[i] = uid;
		ret = sceKernelGetMemBlockBase(uid, &base);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 426, "sceKernelGetMemBlockBase 0x%08x\n", ret);
			return ret;
		}
		memset(&g_factFbParam[i], 0, sizeof(g_factFbParam[i]));
		g_factFbParam[i].size        = sizeof(SceDisplayFrameBuf);
		g_factFbParam[i].base        = base;
		g_factFbParam[i].pitch       = 960;
		g_factFbParam[i].pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
		g_factFbParam[i].width       = 960;
		g_factFbParam[i].height      = 544;
	}

	ret = pdLibDispSetFrameBuf(&g_factFbParam[0], sizeof(SceDisplayFrameBuf),
	                           g_factFbParam[0].base, 960, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 434, "pdLibDispSetFrameBuf 0x%08x\n", ret);
		return ret;
	}

	ret = sceDisplaySetFrameBuf(&g_factFbParam[0], SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 441, "sceDisplaySetFrameBuf 0x%08x\n", ret);
		return ret;
	}

	if ((pdLibCommonGetHwType() & FACT_HW_DOLCE_MASK) != 0) {
		ret = pdLibDispEnableHead(0);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 449, "scePdDisplayEnableHead: 0x%08x\n", ret);
			return ret;
		}
	}
	return 0;
}

static int pdFactCloseInterface(void)
{
	int ret;

	sceKernelLockMutex(g_factChangingIfMutex, 1, SCE_NULL);
	{
		SceUInt8 prevIf = g_factInfo.current_interface;
		g_factInfo.current_interface = FACT_IF_NONE;
		ret = pdTestPacketClose();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 855, "pdTestPacketClose : 0x%08x\n", ret);
			sceKernelUnlockMutex(g_factChangingIfMutex, 1);
			return ret;
		}
		if (g_factInfo.next_interface == FACT_IF_NONE)
			g_factInfo.next_interface = prevIf;
	}
	sceKernelUnlockMutex(g_factChangingIfMutex, 1);
	return 0;
}

static int pdFactOpenInterface(void)
{
	SceUInt8 curIf;
	int ret;

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) != 0)
		g_factInfo.next_interface = FACT_IF_ETHER;

	sceKernelLockMutex(g_factChangingIfMutex, 1, SCE_NULL);
	curIf = g_factInfo.current_interface;
	sceKernelUnlockMutex(g_factChangingIfMutex, 1);

	PD_LOG_DBG("factTest.c", 773, "currentIf : 0x%08x\n", curIf);
	if (curIf != FACT_IF_NONE) {
		ret = pdTestDisplayInterfaceState(0);
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 778, "pdTestDisplayInterfaceState() : 0x%08x\n", ret);
		return ret;
	}

	PD_LOG_DBG("factTest.c", 784, "factInfo.next_interface : 0x%08x\n", g_factInfo.next_interface);
	if (g_factInfo.ifReopenFlag == 1) {
		pdTestReopenPrompt();
		g_factInfo.ifReopenFlag = 0;
	}

	sceKernelLockMutex(g_factChangingIfMutex, 1, SCE_NULL);
	ret = pdTestPacketOpen(g_factInfo.next_interface);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 795, "pdTestPacketOpen : 0x%08x\n", ret);
		sceKernelUnlockMutex(g_factChangingIfMutex, 1);
		return ret;
	}
	g_factInfo.current_interface = g_factInfo.next_interface;
	g_factInfo.next_interface = FACT_IF_NONE;
	sceKernelUnlockMutex(g_factChangingIfMutex, 1);
	return 0;
}

static void _factTestShutdown(void)
{
	int ret;

	ret = ScePdUart_7314701F(0);
	if (ret < 0)
		PD_LOG_ERR("factTest.c", 742, "scePdUartCtrlUart0 : 0x%08x\n", ret);

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0 &&
	    (pdLibCommonGetHwType() & FACT_HW_PORTABLE_MASK) != 0) {
		ret = pdTestAudioEnd();
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 316, "pdTestAudioEnd(), ret=0x%x\n", ret);
		ret = pdTestCameraTerm();
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 323, "_termCameraTest();, ret=0x%x\n", ret);
	}

	ret = pdLibCtrlDevTerm();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 333, "pdLibCtrlDevTerm(), ret=0x%08x\n", ret);
	} else {
		ret = pdLibCommonPowerUnlock();
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 340, "pdLibCommonPowerUnlock(), ret=0x%08x\n", ret);
		if (g_factChangingIfMutex >= 0)
			sceKernelDeleteMutex(g_factChangingIfMutex);
		if (g_factCurrentIfMutex >= 0)
			sceKernelDeleteMutex(g_factCurrentIfMutex);
	}

	PD_LOG_DBG("factTest.c", 747, "FactTest END\n");
	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0) {
		ret = vshLedSetModeWrapper(2, 1, SCE_NULL);
		if (ret < 0)
			PD_LOG_ERR("factTest.c", 1697, "ret=0x%08x\n", ret);
	}

	PD_LOG_DBG("factTest.c", 1700, "scePowerRequestStandby() start\n");
	ret = scePowerRequestStandby();
	if (ret >= 0)
		PD_LOG_DBG("factTest.c", 1705, "scePowerRequestStandby() end, ret=0x%08x\n", ret);
	else
		PD_LOG_ERR("factTest.c", 1703, "ret=0x%08x\n", ret);

	for (;;)
		sceKernelDelayThread(100000);
}

/* 0x810365ac: main() */
int main(int argc, char *argv[])
{
	int ret, hw, idx, i;
	const char *mediaRoot;

	(void)argc;
	(void)argv;

	pdDbgPrintInit(0);

	ret = pdLibCommonInit();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 541, "pdLibCommonInit(), nResult=0x%08x\n", ret);
		return ret;
	}

	memset(&g_factInfo, 0, sizeof(g_factInfo));
	hw = pdLibCommonGetHwType();
	g_factInfo.flags = ((hw & FACT_HW_DOLCE_MASK) != 0)
	                 ? FACT_FLAG_DEFAULT_DOLCE
	                 : FACT_FLAG_DEFAULT_VITA;
	g_factInfo.anadev_threshold           = 6144;
	g_factInfo.camera_display             = 0;
	g_factInfo.camera_autotest_pass       = 0;
	g_factInfo.tp_probe_range_left_front  = -1;
	g_factInfo.tp_probe_range_right_front = -1;
	g_factInfo.tp_probe_range_left_rear   = -1;
	g_factInfo.tp_probe_range_right_rear  = -1;
	g_factInfo.tp_probe_time              = -1;
	memset(&g_factInfo.wlan_scan_time_ms, 0xFF, 0x14u);
	g_factInfo.audio_hpJack_cnt           = 19;
	g_factInfo.audio_micDetect_cnt        = 2;
	g_factInfo.audio_micDetect_wait_cnt   = 1;

	pdLibCommonPowerLock();

	ret = _startUpLibrary();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 125, "_startUpLibrary = 0x%08x\n", ret);
		return ret;
	}

	g_factCurrentIfMutex = sceKernelCreateMutex("FactCurrentIFMutex", 0, 0, SCE_NULL);
	if (g_factCurrentIfMutex < 0) {
		PD_LOG_ERR("factTest.c", 135, "sceKernelCreateMutex(), ret=0x%08x\n", g_factCurrentIfMutex);
		return g_factCurrentIfMutex;
	}

	g_factChangingIfMutex = sceKernelCreateMutex("FactChangingCurrentI/FMutex", 0, 0, SCE_NULL);
	if (g_factChangingIfMutex < 0) {
		PD_LOG_ERR("factTest.c", 147, "sceKernelCreateMutex(), ret=0x%08x\n", g_factChangingIfMutex);
		return g_factChangingIfMutex;
	}

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0) {
		PD_LOG_DBG("factTest.c", 155, "PdLcd Initialize...\n");
		ret = _pdTestInitLcd();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 158, "_pdTestInitLcd = 0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("factTest.c", 161, "Lcd Initialize done...\n");

		ret = pdTestSetCurrentFrameBuffer(g_factFbParam[0].base);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 167, "pdTestSetCurrentFrameBuffer(), ret=0x%08x\n", ret);
			return ret;
		}

		if ((pdLibCommonGetHwType() & FACT_HW_PORTABLE_MASK) != 0) {
			ret = pdTestCameraInit();
			if (ret < 0) {
				PD_LOG_ERR("factTest.c", 176, "_initCameraTest(), ret=0x%x\n", ret);
				return ret;
			}
		}
	}

	ret = vshLedSetModeWrapper(((pdLibCommonGetHwType() & FACT_HW_DOLCE_MASK) != 0) ? 1 : 2, 1, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 190, "LED ON:vshLedSetMode(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = ScePdUart_8ACB80C1(1);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 198, "scePdUartCtrlUart0 : 0x%08x\n", ret);
		return ret;
	}

	ret = pdFactCheckMultiCnStart();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 206, "pdFactCheckMultiCnStart(), ret=0x%08x\n", ret);
		return ret;
	}

	if ((pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) != 0) {
		ret = pdLibCommonStartCheckSusRes();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 214, "pdLibCommonStartCheckSusRes(), ret=0x%08x\n", ret);
			return ret;
		}
		ret = pdFactDisplayMicroUsbStateStart();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 221, "pdFactDisplayMicroUsbStateStart() : 0x%08x\n", ret);
			return ret;
		}
	}

	ret = sceWlanSetConfiguration(1);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 229, "sceWlanSetConfiguration SCE_WLAN_CV_WLAN_ON 0x%08x\n", ret);
		return ret;
	}

	ret = sceWlanSetConfiguration(2);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 236, "sceWlanSetConfiguration SCE_WLAN_CV_FLIGHT_MODE_OFF 0x%08x\n", ret);
		return ret;
	}

	ret = pdFactStopPowerSaveTimerStart();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 243, "pdFactStopPowerSaveTimerStart(), ret=0x%08x\n", ret);
		return ret;
	}

	if ((pdLibCommonGetHwType() & FACT_HW_PORTABLE_MASK) != 0) {
		ret = pdTestMotionCalibInit();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 252, "_initMotionCalibInfo(), ret=0x%08x\n", ret);
			return ret;
		}
		ret = pdTestBarkleyErrataInit();
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 258, "_initBarkleyErrataDetectParam(), ret=0x%08x\n", ret);
			return ret;
		}
		ret = SceUdcd_FCD876FB(0);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 265, "sceUdcdSetChargeSetting(), ret=0x%08x\n", ret);
			return ret;
		}
	}

	ret = pdTestPowerInitArmCoreLoad();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 274, "_initPowerCtrlArmCoreLoad(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = pdLibCtrlDevInit();
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 281, "pdLibCtrlDevInit(), ret=0x%08x\n", ret);
		return ret;
	}

	pdTestStartSetFramebufThread();
	pdTestKeyInputStandbyStart();

	ret = powerGetVideoStreamOnMemory();
	if (ret < 0)
		PD_LOG_ERR("factTest.c", 563, "powerGetVideoStreamOnMemory(), ret=0x%08x\n", ret);

	ret = pdTestLoadConfig();
	if (ret < 0) {
		char errMsg[64];
		memset(errMsg, 0, sizeof(errMsg));
		PD_LOG_ERR("factTest.c", 573, "Config Error %08x\n", ret);
		snprintf(errMsg, sizeof(errMsg), "[Error] Invalid Config!:0x%08x", ret);
		pdTestDisplayMessage("Config Error", errMsg);
		pdTestDisplayErrorWait();
		_factTestShutdown();
	}

	PD_LOG_DBG("factTest.c", 618, "factInfo.current_interface 0x%02x\n", g_factInfo.current_interface);
	mediaRoot = pdFactGetMediaRoot();
	PD_LOG_DBG("factTest.c", 1849, "Device:%s\n", mediaRoot);

	ret = pdTestPupUpdateStart((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0,
	                           strncmp(mediaRoot, "sd0:", 4) == 0);
	if (ret < 0) {
		PD_LOG_ERR("factTest.c", 1856, "pdTestUpdateStartThread() failed. ret = %08x\n", ret);
		_factTestShutdown();
	}

	while (!pdTestPupUpdateIsReady())
		sceKernelDelayThread(10000);

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0 &&
	    (pdLibCommonGetHwType() & FACT_HW_PORTABLE_MASK) != 0) {
		ret = pdTestAudioInit(&g_factInfo.audio_hpJack_cnt);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 629, "pdTestAudioInit(), ret=0x%x\n", ret);
			return ret;
		}
	}

	ret = preCheckFactTest();
	if (ret < 0)
		PD_LOG_ERR("factTest.c", 638, "preCheckFactTest(), ret=0x%08x\n", ret);

	/* Main Factory Command Sequence Loop */
	for (idx = 0; idx < g_factInfo.cmdCount; idx++) {
		SceUInt8 cmdId = 0;
		int entryIdx = -1;
		SceUInt8 curIf;

		ret = pdTestGetCommandFromList(&cmdId);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 650, "getCommandList() : 0x%08x\n", ret);
		} else {
			for (i = 0; i < 29; i++) {
				if (s_factCmdTable[i].id == cmdId &&
				    (s_factCmdTable[i].preFunc != SCE_NULL || s_factCmdTable[i].jigFunc != SCE_NULL)) {
					entryIdx = i;
					g_factInfo.cmdIndex = idx;
					g_factInfo.cmdMode  = s_factCmdTable[i].mode;
					break;
				}
			}
		}

		pdTestAdvanceCommandList();

		sceKernelLockMutex(g_factChangingIfMutex, 1, SCE_NULL);
		curIf = g_factInfo.current_interface;
		sceKernelUnlockMutex(g_factChangingIfMutex, 1);

		PD_LOG_DBG("factTest.c", 818, "next_interface : %d\n", g_factInfo.next_interface);
		if (g_factInfo.cmdMode != 2) {
			int needClose = 0;
			if (g_factInfo.cmdMode == 0) {
				if (curIf != FACT_IF_NONE)
					needClose = 1;
			} else if (curIf != FACT_IF_NONE &&
			           (g_factInfo.ifReopenFlag == 1 ||
			            (g_factInfo.next_interface != FACT_IF_NONE &&
			             g_factInfo.next_interface != curIf))) {
				needClose = 1;
			}
			if (needClose) {
				ret = pdFactCloseInterface();
				if (ret < 0) {
					PD_LOG_ERR("factTest.c", 669, "pdFactCloseInterface : 0x%08x\n", ret);
					break;
				}
			}
		}

		ret = vshLedSetModeWrapper(((pdLibCommonGetHwType() & FACT_HW_DOLCE_MASK) != 0) ? 1 : 2, 1, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("factTest.c", 680, "[ERROR]PS/GC LED Control failure = 0x%x\n", ret);
			break;
		}

		if (entryIdx >= 0 && (g_factInfo.flags & FACT_FLAG_HEADLESS) == 0) {
			const FactCommandEntry *ent = &s_factCmdTable[entryIdx];
			if (ent->preFunc != SCE_NULL) {
				const char *tag, *modeStr;
				if (ent->id <= 0x1Fu) {
					ret = pdLibIdStorageWriteExecCnt(ent->id);
					if (ret < 0)
						PD_LOG_ERR("factTest.c", 693,
						           "pdLibIdStorageWriteExecCnt(), ret=0x%08x, id=%d\n", ret, ent->id);
				}
				if ((ent->id & 0x70u) != 0) {
					tag     = "++++++++++";
					modeStr = "change I/F";
				} else {
					tag     = "**********";
					modeStr = (ent->id & 0x80u) ? "change freerun mode" : "change normal command mode";
				}
				pdDbgPrint("%s %s = %02x %s\n", tag, modeStr, ent->id, tag);
				ret = ent->preFunc();
				if (ret < 0 && ent->id <= 0x1Fu) {
					int wret = pdLibIdStorageWriteErrorCode(ent->id, ret, 0xFFFFu);
					if (wret < 0)
						PD_LOG_ERR("factTest.c", 705,
						           "pdLibIdStorageWriteErrorCode(), ret=0x%08x\n", wret);
				}
			}
		}

		if (entryIdx >= 0 && g_factInfo.cmdMode == 1) {
			const FactCommandEntry *ent = &s_factCmdTable[entryIdx];
			ret = pdFactOpenInterface();
			if (ret < 0) {
				PD_LOG_ERR("factTest.c", 716, "pdFactOpenInterface : 0x%08x\n", ret);
				break;
			}
			if (ent->jigFunc != SCE_NULL) {
				SceInt32  errCode = 0;
				SceUInt16 errDetail = 0xFFFFu;
				ent->jigFunc(ent->arg, &errCode, &errDetail);
				if (errCode < 0 && ent->id <= 0x1Fu) {
					int wret = pdLibIdStorageWriteErrorCode(ent->id, errCode, errDetail);
					if (wret < 0)
						PD_LOG_ERR("factTest.c", 730,
						           "pdLibIdStorageWriteErrorCode(), ret=0x%08x\n", wret);
				}
			}
		}
	}

	_factTestShutdown();
	return 0;
}
