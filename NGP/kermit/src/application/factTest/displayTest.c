/*
 * NGP/kermit/src/application/factTest/displayTest.c
 *
 * Full IDA-faithful reimplementation of Sony's SDK 4.00 displayTest.c
 * (0x810014d4..0x81002d80, all 18 functions):
 *   - LED blink thread + charge LED control
 *   - Option mode handler (audio mixer / speaker / HDMI SPDIF & AKSV / power LED blink)
 *   - White / Black / Colorbar / VColorbar / Sweep2 / Checker / Border / Gradation
 *   - Camera capture slideshow viewer & HDMI output mode switching
 *   - Display blanking jig command
 */

#include "factTest.h"

static SceUID s_ledBlinkStopEvf = -1; /* 0x818EC0B0 */

typedef int (*DisplayPatternFn)(int mode, int opt);

typedef struct DisplayStepEntry {
	const char      *name;
	DisplayPatternFn fn;
	int              mode;
	int              opt;
} DisplayStepEntry;

/* 0x810014d4: _pdTestLedSetChargeLedCtrl */
static int _pdTestLedSetChargeLedCtrl(int on)
{
	int ret = ScePdPower_B0C1B6B8(on);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 337, "ret=0x%08x\n", ret);
	return ret;
}

/* 0x81001510: _pdTestLedBlink */
static int _pdTestLedBlink(SceSize args, void *argp)
{
	int step = 0;
	SceUInt32 outBits = 0;
	int ret, res;

	(void)args;
	(void)argp;
	PD_LOG_DBG("displayTest.c", 373, "_pdTestLedBlink Thread Start\n");

	ret = pdLibLedAllOn();
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 378, "pdLibLedAllOn 0x%08x\n", ret);
	} else {
		PD_LOG_DBG("displayTest.c", 381, "pdLibLedAllOn 0x%08x\n", ret);
		for (;;) {
			if ((pdLibCommonGetHwType() & 6) != 0) {
				if ((step & 1) != 0) {
					ret = pdLibLedSetPsOnOff(0);
					if (ret < 0) {
						PD_LOG_ERR("displayTest.c", 396, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
						break;
					}
					ret = _pdTestLedSetChargeLedCtrl(0);
					if (ret < 0) {
						PD_LOG_ERR("displayTest.c", 404, "_pdTestLedSetChargeLedCtrl(), ret=0x%08x\n", ret);
						break;
					}
				} else {
					ret = pdLibLedSetPsOnOff(1);
					if (ret < 0) {
						PD_LOG_ERR("displayTest.c", 412, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
						break;
					}
					ret = _pdTestLedSetChargeLedCtrl(1);
					if (ret < 0) {
						PD_LOG_ERR("displayTest.c", 420, "_pdTestLedSetChargeLedCtrl(), ret=0x%08x\n", ret);
						break;
					}
				}
			}

			step = (step == 7) ? 0 : (step + 1);

			{
				int pollRet = sceKernelPollEventFlag(s_ledBlinkStopEvf, 1u, 3u, &outBits);
				if (pollRet < 0 && pollRet != SCE_KERNEL_ERROR_EVF_COND) {
					PD_LOG_ERR("displayTest.c", 447, "sceKernelPollEventFlag(), ret=0x%08x\n", pollRet);
					ret = pollRet;
					break;
				}
				if (pollRet == 0) {
					ret = 0;
					break;
				}
			}
			sceKernelDelayThread(200000);
		}
	}

	res = pdLibLedSetPsOnOff(1);
	if (res < 0) {
		PD_LOG_ERR("displayTest.c", 470, "pdLibLedSetPsOnOff(), res=0x%08x\n", res);
		if (ret == 0)
			ret = res;
	}
	PD_LOG_DBG("displayTest.c", 475, "pdLibLedSetPsOnOff(), res=0x%08x\n", res);

	res = pdLibLedAllOff();
	if (res < 0) {
		PD_LOG_ERR("displayTest.c", 479, "pdLibLedAllOff(), res = 0x%08x\n", res);
		if (ret == 0)
			ret = res;
	}
	PD_LOG_DBG("displayTest.c", 484, "pdLibLedAllOff(), res = 0x%08x\n", res);

	if ((pdLibCommonGetHwType() & 6) != 0) {
		res = _pdTestLedSetChargeLedCtrl(0);
		if (res < 0) {
			if (ret == 0)
				ret = res;
			PD_LOG_ERR("displayTest.c", 491, "_pdTestLedSetChargeLedCtrl(), res=0x%08x\n", res);
		}
	} else if ((pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) != 0) {
		res = pdLibLedSetPowerLedBlink(4, 0, 0);
		if (res < 0) {
			PD_LOG_ERR("displayTest.c", 504, "pdLibLedSetPowerLedBlink() : 0x%08x\n", res);
			if (ret == 0)
				ret = res;
		}
	}

	PD_LOG_DBG("displayTest.c", 511, "_pdTestLedBlink Thread End, ret=0x%08x\n", ret);
	sceKernelExitThread(ret);
	return ret;
}

/* 0x8100183c: _setOptionMode */
static int _setOptionMode(int opt)
{
	int ret = 0;

	PD_LOG_DBG("displayTest.c", 945, "_setOptionMode() start, opt = 0x%08x\n", opt);
	if (opt == 0)
		return 0;

	if ((pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) != 0) {
		if ((opt & 0x14) != 0) {
			ret = pdTestAudioSpeakerStop();
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 960, "pdTestAudioSpeakerStop(), ret=0x%08x\n", ret);
				return ret;
			}
		} else if ((opt & 8) != 0) {
			ret = pdTestAudioSpeakerStart(0x0101);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 968, "pdTestAudioSpeakerStart(), ret=0x%08x\n", ret);
				return ret;
			}
		} else if ((opt & 0x20) != 0) {
			ret = pdTestAudioSpeakerStart(0x0202);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 976, "pdTestAudioSpeakerStart(), ret=0x%08x\n", ret);
				return ret;
			}
		} else {
			ret = FACT_ERR_INVALID_ARG;
		}
	} else {
		if ((opt & 0x20) != 0) {
			ret = pdLibAudioOutputVolumeMixer(0, 0);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 987, "pdLibAudioOutputVolumeMixer(), ret=0x%08x\n", ret);
				return ret;
			}
		} else if ((opt & 4) != 0) {
			ret = pdLibAudioOutputVolumeMixer(0x8000, 0);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 994, "pdLibAudioOutputVolumeMixer(), ret=0x%08x\n", ret);
				return ret;
			}
		} else if ((opt & 8) != 0) {
			ret = pdLibAudioOutputVolumeMixer(0, 0x8000);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 1001, "pdLibAudioOutputVolumeMixer(), ret=0x%08x\n", ret);
				return ret;
			}
		} else if ((opt & 0x10) != 0) {
			ret = pdLibAudioOutputVolumeMixer(0x8000, 0x8000);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 1008, "pdLibAudioOutputVolumeMixer(), ret=0x%08x\n", ret);
				return ret;
			}
		} else {
			ret = FACT_ERR_INVALID_ARG;
		}
	}

	if ((opt & 2) != 0) {
		ret = pdLibHdmiStartSpdif(3);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1019, "pdLibHdmiStartSpdif : 0x%08x\n", ret);
			return ret;
		}
		ret = pdTestHdmiStartSpdif();
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1025, "pdTestHdmiStartSpdif : 0x%08x\n", ret);
			return ret;
		}
	} else if ((opt & 1) != 0) {
		ret = pdLibHdmiCheckAKSV();
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1032, "pdLibHdmiCheckAKSV : 0x%08x\n", ret);
			return ret;
		}
	}

	if ((opt & 0x40) != 0) {
		ret = pdLibLedSetPowerLedBlink(1, 0xFFFF, 0);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1044, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("displayTest.c", 1047, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
		ret = pdLibLedSetPsOnOff(1);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 1052, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
		else
			PD_LOG_DBG("displayTest.c", 1055, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
	} else if ((opt & 0x80) != 0) {
		ret = pdLibLedSetPowerLedBlink(2, 0xFFFF, 0);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1064, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("displayTest.c", 1067, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
		ret = pdLibLedSetPsOnOff(1);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 1072, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
		else
			PD_LOG_DBG("displayTest.c", 1075, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
	} else if ((opt & 0x100) != 0) {
		ret = pdLibLedSetPowerLedBlink(0, 0, 0xFFFF);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1084, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("displayTest.c", 1087, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
		ret = pdLibLedSetPsOnOff(0);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 1092, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
		else
			PD_LOG_DBG("displayTest.c", 1095, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
	} else if ((opt & 0x200) != 0) {
		ret = pdLibLedSetPowerLedBlink(1, 0xFFFF, 0);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 1104, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("displayTest.c", 1107, "pdLibLedSetPowerLedBlink() : 0x%08x\n", ret);
		ret = pdLibLedSetPsOnOff(0);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 1112, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
		else
			PD_LOG_DBG("displayTest.c", 1115, "pdLibLedSetPsOnOff(), ret=0x%08x\n", ret);
	}

	return ret;
}

/* 0x8100275c: _setOutputMode */
static int _setOutputMode(int head, int mode, int flags)
{
	int ret;

	ret = ScePdDisplay_0997E86F();
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 905, "ret=0x%x\n", ret);
		return ret;
	}
	ret = ScePdDisplay_65E63975(head, mode, flags);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 910, "ret=0x%x\n", ret);
		return ret;
	}
	PD_LOG_DBG("displayTest.c", 913, "%s() OutputMode changed\n", "_setOutputMode");
	ret = ScePdDisplay_8B923A64(head);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 916, "ret=0x%x\n", ret);
	return ret;
}

/* 0x81002834: pdTestDisplayWhiteEx */
int pdTestDisplayWhiteEx(int mode, int opt)
{
	PdDrawSurface surf;
	int ret;

	if (mode == 34304 || mode == 33536 || mode == 34048)
		_setOutputMode(1, mode, 0);

	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	ret = pdLibDrawPaint(&surf, 0x00FFFFFFu);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 544, "pdLibDrawPaint : 0x%08x\n", ret);
		return ret;
	}
	PD_LOG_DBG("displayTest.c", 547, "Finish drawing White Screen : 0x%08x\n", ret);
	ret = _setOptionMode(opt);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 552, "_setOptionMode : 0x%08x\n", ret);
	return ret;
}

/* 0x81001d14: pdTestDisplayBlackEx */
int pdTestDisplayBlackEx(int mode, int opt)
{
	PdDrawSurface surf;
	int ret;

	(void)mode;
	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	ret = pdLibDrawPaint(&surf, 0x00000000u);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 578, "pdLibDrawPaint : 0x%08x\n", ret);
		return ret;
	}
	PD_LOG_DBG("displayTest.c", 581, "Finish drawing Black Screen : 0x%08x\n", ret);
	ret = _setOptionMode(opt);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 586, "_setOptionMode : 0x%08x\n", ret);
	return ret;
}

int pdTestDisplayBlack(void)
{
	return pdTestDisplayBlackEx(0, 0);
}

/* 0x81002924: pdTestDisplayColorbarEx */
int pdTestDisplayColorbarEx(int mode, int opt)
{
	PdDrawSurface surf;
	SceDisplayFrameBuf fbParam;
	int ret;

	if (mode != 0) {
		ret = ScePdDisplay_7237387A(1, 0, 64);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 610, "scePdDisplaySetScaleConf : 0x%08x\n", ret);
			return ret;
		}
		if (mode == 34304 || mode == 33536 || mode == 34048) {
			ret = _setOutputMode(1, mode, 0);
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 619, "_setOutputMode : 0x%08x\n", ret);
				return ret;
			}
		}
	}

	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	if ((pdLibCommonGetHwType() & FACT_HW_MICROUSB_MASK) != 0) {
		ret = pdLibDrawVColorbar(&surf);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 652, "pdLibDrawVColorbar() : 0x%08x\n", ret);
			return ret;
		}
	} else {
		ret = pdLibDrawColorbar(&surf);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 658, "pdLibDrawColorbar : 0x%08x\n", ret);
			return ret;
		}
	}

	PD_LOG_DBG("displayTest.c", 662, "Finish drawing Colorbar : 0x%08x\n", ret);
	ret = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), surf.fb, 960, 0);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 667, "pdLibDispSetFrameBuf : 0x%08x\n", ret);
		return ret;
	}
	ret = _setOptionMode(opt);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 674, "_setOptionMode : 0x%08x\n", ret);
		return ret;
	}
	if (mode != 0) {
		PD_LOG_DBG("displayTest.c", 679, "wait 4 seconds\n");
		sceKernelDelayThread(4000000);
	}
	return ret;
}

/* 0x81001ddc: pdTestDisplaySweep2Ex */
int pdTestDisplaySweep2Ex(int mode, int opt)
{
	PdDrawSurface surf;
	int ret;

	(void)mode;
	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	ret = pdLibDrawSweep2(&surf);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 784, "pdLibDrawSweep2 : 0x%08x\n", ret);
		return ret;
	}
	PD_LOG_DBG("displayTest.c", 787, "Finish drawing Sweep2 : 0x%08x\n", ret);
	ret = _setOptionMode(opt);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 792, "_setOptionMode : 0x%08x\n", ret);
	return ret;
}

int pdTestDisplaySweep2(void)
{
	return pdTestDisplaySweep2Ex(0, 0);
}

/* 0x810023ec: pdTestDisplayCheckerEx */
int pdTestDisplayCheckerEx(int mode, int opt)
{
	PdDrawSurface surf;
	int ret;

	(void)mode;
	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	ret = pdLibDrawChecker(&surf);
	if (ret >= 0) {
		ret = _setOptionMode(opt);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 706, "_setOptionMode : 0x%08x\n", ret);
	}
	return ret;
}

/* 0x8100246c: pdTestDisplayBorderMute */
int pdTestDisplayBorderMute(void)
{
	PdDrawSurface surf;
	int ret;

	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	ret = pdLibDrawBorder(&surf, 0x00FFFFFFu, 0x00000000u);
	if (ret >= 0) {
		ret = pdLibAudioOutputVolumeMixer(0, 0);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 734, "pdLibAudioOutputVolumeMixer(), ret=0x%x\n", ret);
	}
	return ret;
}

/* 0x810024f4: pdTestDisplayGradationLeft */
int pdTestDisplayGradationLeft(void)
{
	PdDrawSurface surf;
	int ret;

	surf.fb     = g_factFbParam[0].base;
	surf.height = 544;
	surf.width  = 960;
	surf.pitch  = 960;
	ret = pdLibDrawGradation(&surf);
	if (ret >= 0) {
		ret = pdLibAudioOutputVolumeMixer(0x8000, 0);
		if (ret < 0)
			PD_LOG_ERR("displayTest.c", 762, "pdLibAudioOutputVolumeMixer(), ret=0x%x\n", ret);
	}
	return ret;
}

/* 0x81002574: pdTestDisplayCameraCaptures */
int pdTestDisplayCameraCaptures(int unused, int opt)
{
	int capNum = 0, idx = 0, fbIdx = 0;
	int ret;
	SceUInt32 buttons = 0;
	SceDisplayFrameBuf fbParam;

	(void)unused;
	pdTestStopSetFramebufThread();
	ret = cameraTestGetCaptureNum(&capNum);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 818, "cameraTestGetCaptureNum: 0x%08x\n", ret);
		pdTestStartSetFramebufThread();
		return ret;
	}
	if (capNum <= 0) {
		pdTestStartSetFramebufThread();
		return 0;
	}

	memset(g_factFbParam[0].base, 0, 0x1FE000u);
	memset(g_factFbParam[1].base, 0, 0x1FE000u);

	while (idx < capNum) {
		void *dstFb;
		fbIdx ^= 1;
		dstFb = g_factFbParam[fbIdx].base;
		ret = cameraTestGetCaptureInfo(idx, dstFb, 960);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 846, "cameraTestGetCaptureInfo: 0x%08x\n", ret);
			break;
		}
		ret = pdLibDispSetFrameBuf(&fbParam, sizeof(fbParam), dstFb, 960, 0);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 852, "pdLibDispSetFrameBuf : 0x%08x\n", ret);
			break;
		}
		ret = _setOptionMode(opt);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 859, "_setOptionMode : 0x%08x\n", ret);
			break;
		}

		for (;;) {
			ret = pdLibCtrlDevWaitInputKey(&buttons);
			if (ret < 0)
				goto done;
			if ((buttons & SCE_CTRL_CIRCLE) != 0) {
				idx++;
				break;
			}
			if ((buttons & SCE_CTRL_LEFT) != 0) {
				if (idx > 0)
					idx--;
				break;
			}
		}
	}

done:
	if (fbIdx != 0)
		memset(g_factFbParam[0].base, 0, 0x1FE000u);
	pdTestStartSetFramebufThread();
	return ret;
}

/* 0x81001ea4: pdTestDisplayLoop */
int pdTestDisplayLoop(int hdmiMode)
{
	static const DisplayStepEntry s_normalSteps[4] = {
		{ "White",     pdTestDisplayWhiteEx,    0, 68  },
		{ "Black",     pdTestDisplayBlackEx,    0, 136 },
		{ "Colorbar",  pdTestDisplayColorbarEx, 0, 272 },
		{ "Gradation", pdTestDisplaySweep2Ex,   0, 544 }
	};
	static const DisplayStepEntry s_hdmiSteps[2] = {
		{ "Colorbar",  pdTestDisplayColorbarEx, 33536, 1 },
		{ "Colorbar",  pdTestDisplayColorbarEx, 34304, 2 }
	};
	const DisplayStepEntry *steps = hdmiMode ? s_hdmiSteps : s_normalSteps;
	int count = hdmiMode ? 2 : 4;
	int idx = 0, ret = 0;
	SceUInt32 buttons = 0;

	while (idx < count) {
		ret = steps[idx].fn(steps[idx].mode, steps[idx].opt);
		sceKernelDelayThread(500000);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 97, "0x%08x\n", ret);
			return ret;
		}
		for (;;) {
			ret = pdLibCtrlDevWaitInputKey(&buttons);
			if (ret < 0)
				return ret;
			if ((buttons & SCE_CTRL_CIRCLE) != 0) {
				idx++;
				break;
			}
			if ((buttons & SCE_CTRL_LEFT) != 0) {
				if (idx > 0)
					idx--;
				break;
			}
		}
	}
	return ret;
}

/* 0x81001fb8: pdTestDisplayLoopMain */
int pdTestDisplayLoopMain(void)
{
	int ret = pdTestDisplayLoop(0);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 136, "pdTestDisplayLoop 0x%08x\n", ret);
	return ret;
}

/* 0x81001ff8: pdTestDisplayManualCycle */
int pdTestDisplayManualCycle(void)
{
	static const DisplayStepEntry s_steps[4] = {
		{ "White",     pdTestDisplayWhiteEx,    0, 0 },
		{ "Black",     pdTestDisplayBlackEx,    0, 0 },
		{ "Colorbar",  pdTestDisplayColorbarEx, 0, 0 },
		{ "Gradation", pdTestDisplaySweep2Ex,   0, 0 }
	};
	int backAtStartCount = 0;
	int idx = 0;
	int ret = 0;
	SceUInt32 buttons = 0;

	while (idx < 4) {
		ret = s_steps[idx].fn(0, 0);
		sceKernelDelayThread(500000);
		if (ret < 0) {
			PD_LOG_ERR("displayTest.c", 168, "0x%08x\n", ret);
			return ret;
		}
		for (;;) {
			ret = pdLibCtrlDevWaitInputKey(&buttons);
			if (ret < 0)
				return ret;
			if ((buttons & SCE_CTRL_CIRCLE) != 0) {
				idx++;
				break;
			}
			if ((buttons & SCE_CTRL_LEFT) != 0) {
				if (idx == 0) {
					if (++backAtStartCount == 5)
						return FACT_ERR_DISPLAY_RETRY_OVER;
				} else {
					idx--;
				}
				break;
			}
		}
	}
	return ret;
}

/* 0x810020f0: pdTestLedBlinkStart */
int pdTestLedBlinkStart(SceUID *outTid)
{
	SceUID evf, tid;
	int ret;

	if (s_ledBlinkStopEvf >= 0) {
		PD_LOG_ERR("displayTest.c", 211, "LedBlinkStopEvent Already Started ...\n");
		return FACT_ERR_LED_BLINK_ALREADY_STARTED;
	}

	evf = sceKernelCreateEventFlag("_pdFactLedBlinkStopFlag", 0, 0, SCE_NULL);
	if (evf < 0) {
		PD_LOG_ERR("displayTest.c", 222, "sceKernelCreateEventFlag(), ret=0x%08x\n", evf);
		return evf;
	}
	s_ledBlinkStopEvf = evf;

	tid = sceKernelCreateThread("led_blink_thread", _pdTestLedBlink,
	                            FACT_THREAD_PRIO_LOW, 0x1000u, 0,
	                            FACT_CPU_AFFINITY_ALL, SCE_NULL);
	if (tid < 0) {
		PD_LOG_ERR("displayTest.c", 239, "sceKernelCreateThread(), ret=0x%08x\n", tid);
		return tid;
	}
	if (outTid != SCE_NULL)
		*outTid = tid;

	ret = sceKernelStartThread(tid, 0, SCE_NULL);
	if (ret < 0)
		PD_LOG_ERR("displayTest.c", 249, " Cannot work thread! (0x%08x)\n", ret);
	return ret;
}

/* 0x81002238: pdTestLedBlinkStop */
int pdTestLedBlinkStop(SceUID *tid)
{
	int ret, stat = FACT_ERR_INVALID_ARG;
	SceUInt32 timeout = 5000000;

	if (s_ledBlinkStopEvf < 0) {
		PD_LOG_ERR("displayTest.c", 270, "LedBlinkStopEvent Already Terminated ...\n");
		return FACT_ERR_LED_BLINK_ALREADY_STOPPED;
	}

	ret = sceKernelSetEventFlag(s_ledBlinkStopEvf, 1u);
	if (ret < 0) {
		PD_LOG_ERR("displayTest.c", 277, "sceKernelSetEventFlag(), ret=0x%08x\n", ret);
		return ret;
	}

	if (tid != SCE_NULL && *tid != -1) {
		int wret = sceKernelWaitThreadEnd(*tid, &stat, &timeout);
		if (wret < 0) {
			PD_LOG_ERR("displayTest.c", 286, "sceKernelWaitThreadEnd(), ret=0x%08x\n", wret);
			ret = wret;
			if (sceKernelDeleteThread(*tid) >= 0)
				*tid = -1;
		} else {
			int dret = sceKernelDeleteThread(*tid);
			if (dret < 0) {
				PD_LOG_ERR("displayTest.c", 294, "sceKernelDeleteThread(), ret=0x%08x\n", dret);
				ret = dret;
			} else {
				*tid = -1;
				if (stat < 0) {
					PD_LOG_ERR("displayTest.c", 302, "_pdTestLedBlink(), ret=0x%08x\n", stat);
					ret = stat;
				}
			}
		}
	}

	if (s_ledBlinkStopEvf != -1) {
		int eret = sceKernelDeleteEventFlag(s_ledBlinkStopEvf);
		if (eret < 0) {
			if (ret >= 0) {
				PD_LOG_ERR("displayTest.c", 313, "sceKernelDeleteEventFlag(), ret=0x%08x\n", eret);
				return eret;
			}
		} else {
			s_ledBlinkStopEvf = -1;
		}
	}
	return ret;
}

/* 0x81002bb4: pdTestDisplayBlankCmd */
int pdTestDisplayBlankCmd(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		PD_LOG_ERR("displayTest.c", 1139, "invalid argument ret=0x%08x\n", FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}

	if (*prmLen != 4u) {
		PD_LOG_ERR("displayTest.c", 1146, "invalid argument ret=0x%08x *prmLen=%ld\n",
		           FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}

	{
		SceUInt32 mode = (SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
		                 ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24);
		if (mode == 0u) {
			ret = pdTestStartSetFramebufThread();
			if (ret < 0)
				PD_LOG_ERR("displayTest.c", 1160, "pdTestStartSetFramebufThread(), ret=0x%08x\n", ret);
		} else if (mode == 1u) {
			ret = pdTestStopSetFramebufThread();
			if (ret < 0) {
				PD_LOG_ERR("displayTest.c", 1167, "pdTestStopSetFramebufThread(), ret=0x%08x\n", ret);
			} else {
				PdDrawSurface surf;
				surf.fb     = g_factFbParam[1].base;
				surf.height = 544;
				surf.width  = 960;
				surf.pitch  = 960;
				ret = pdLibDrawPaint(&surf, 0x00FFFFFFu);
				if (ret < 0) {
					PD_LOG_ERR("displayTest.c", 1178, "pdLibDrawPaint(), ret=0x%08x\n", ret);
				} else {
					SceDisplayFrameBuf fb;
					fb.size        = sizeof(fb);
					fb.base        = g_factFbParam[1].base;
					fb.pitch       = 960;
					fb.pixelformat = 0;
					fb.width       = 960;
					fb.height      = 544;
					ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
					if (ret < 0)
						PD_LOG_ERR("displayTest.c", 1192, "sceDisplaySetFrameBuf(), ret=0x%08x\n", ret);
				}
			}
		} else {
			ret = FACT_ERR_INVALID_ARG;
		}
	}

	*prmLen = 0;
	return ret;
}

int pdTestDisplayPattern(int patternId)
{
	void *fb = pdTestGetCurrentFrameBuffer();
	if (fb == SCE_NULL)
		return FACT_ERR_INVALID_ARG;
	return pdLibPatternDraw(fb, patternId, 0);
}

int pdTestDisplayColorCheck(void)
{
	return pdTestDisplayManualCycle();
}

int pdTestDisplayJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                        SceUInt8 *outBuf, SceSize *outLen)
{
	static SceUID s_jigLedTid = -1;
	int ret = 0;

	(void)outBuf;
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01: ret = pdTestDisplayBlackEx(0, 0); break;
	case 0x02: ret = pdTestDisplayWhiteEx(0, 0); break;
	case 0x03: ret = pdTestDisplayColorbarEx(0, 0); break;
	case 0x04: ret = pdTestDisplaySweep2Ex(0, 0); break;
	case 0x05: ret = pdTestDisplayCheckerEx(0, 0); break;
	case 0x06: ret = pdTestLedBlinkStart(&s_jigLedTid); break;
	case 0x07: ret = pdTestLedBlinkStop(&s_jigLedTid); break;
	case 0x08: {
		SceUInt8 tmp[8];
		SceUInt32 len = (SceUInt32)inLen;
		if (len > sizeof(tmp)) len = sizeof(tmp);
		if (inBuf != SCE_NULL && len > 0) memcpy(tmp, inBuf, len);
		ret = pdTestDisplayBlankCmd(tmp, &len);
		break;
	}
	default:
		ret = FACT_ERR_INVALID_ARG;
		break;
	}
	return ret;
}
