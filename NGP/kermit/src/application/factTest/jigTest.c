/*
 * NGP/kermit/src/application/factTest/jigTest.c
 *
 * Jig PC packet session management, command loop, interface switching, and
 * test-mode entry prompts for Sony's SDK 4.00 PlayStation Vita factory test.
 */

#include "factTest.h"

#define JIG_ERR_INVALID_ARG    ((int)0x80EE8401)
#define JIG_ERR_CANCELED       ((int)0x80EE8402)
#define JIG_ERR_TOUCH_MULTI    ((int)0x80EE84E0)
#define JIG_ERR_POST_TRIGGER   ((int)0x80EE70FF)
#define JIG_ERR_NOMEM          ((int)0x8001000C)
#define JIG_ERR_REOPEN_1       ((int)0x80010009)
#define JIG_ERR_REOPEN_2       ((int)0x80010013)
#define JIG_ERR_REOPEN_3       ((int)0x80EE6E05)
#define JIG_ERR_REOPEN_4       ((int)0x80410136)
#define JIG_ERR_REOPEN_5       ((int)0x80024501)
#define JIG_ERR_REOPEN_6       ((int)0x8002A004)
#define JIG_ERR_REOPEN_7       ((int)0x80EE6E03)
#define JIG_ERR_PKT_BASE_A     ((int)0x80EE6C04)
#define JIG_ERR_PKT_BASE_B     ((int)0x80EE6C07)

typedef struct IdStorageNetCfgRaw {
	SceUInt32 serverIp;
	SceUInt16 serverPort;
	SceUInt8  netmaskBit;
	SceUInt8  pad7;
	SceUInt32 clientIp;
	SceUInt32 defaultGw;
	char      essid[12];
	SceUInt8  encFormat;
	char      passPhrase[15];
} IdStorageNetCfgRaw;

static const char *const s_ifNameTable[5] = {
	"USB-Serial",
	"USB-Ether",
	"UART",
	"WLAN",
	"Unknown"
};

static char            s_netEssidBuf[16];
static char            s_netPassBuf[16];
static PdJigPacketObj *s_jigPacket = SCE_NULL;

/* Master command table populated by testCommand / idWrite / process / intg / libpd */
extern const PdJigCmdTableEntry g_factJigCmdTable[];
extern const SceUInt32          g_factJigCmdTableCount;

static int _loadJigNetConfig(int ifIdx, PdJigNetConfig *cfg)
{
	IdStorageNetCfgRaw raw;

	if (pdLibIdStorageGetNetConfig(ifIdx, &raw) != 0) {
		cfg->serverIp   = 0xC0A8000Au; /* 192.168.0.10 */
		cfg->serverPort = 0xCF8Fu;
		cfg->netmaskBit = 24;
		cfg->defaultGw  = 0xC0A80001u; /* 192.168.0.1 */
		cfg->clientIp   = 0xC0A80064u; /* 192.168.0.100 */
		cfg->essid      = (char *)"BB_TEST";
		cfg->encFormat  = 0;
		cfg->passPhrase = SCE_NULL;
	} else {
		cfg->serverIp   = raw.serverIp;
		cfg->serverPort = raw.serverPort;
		cfg->netmaskBit = raw.netmaskBit;
		cfg->defaultGw  = raw.defaultGw;
		cfg->clientIp   = raw.clientIp;
		memcpy(cfg->essid, raw.essid, 12u);
		cfg->encFormat  = raw.encFormat;
		memcpy(cfg->passPhrase, raw.passPhrase, 15u);
	}
	return 0;
}

static int _loadJigNetConfigIfNeeded(int ifIdx, PdJigNetConfig *cfg)
{
	if (ifIdx == 2 || ifIdx == 3)
		return _loadJigNetConfig(ifIdx, cfg);
	return 0;
}

static int _initDefaultJigNetConfig(PdJigNetConfig *cfg)
{
	cfg->serverIp   = 0xC0A8000Au;
	cfg->serverPort = 0xCF8Fu;
	cfg->netmaskBit = 24;
	cfg->defaultGw  = 0xC0A80001u;
	cfg->clientIp   = 0xC0A80064u;
	cfg->essid      = (char *)"BB_TEST";
	cfg->encFormat  = 0;
	cfg->passPhrase = SCE_NULL;
	return 0;
}

int pdTestPacketClose(void)
{
	int ret = 0;
	if (s_jigPacket != SCE_NULL && s_jigPacket->close != SCE_NULL)
		ret = s_jigPacket->close(s_jigPacket);
	pdLibJigPacketDelete(s_jigPacket);
	s_jigPacket = SCE_NULL;
	return ret;
}

static int _showConnectJigPrompt(const char *title)
{
	PdPoint p0, p1, p2;
	char msg[260];

	pdLibSetPoint(&p0, 480, 200);
	pdLibSetPoint(&p1, 480, 230);
	pdLibSetPoint(&p2, 480, 260);
	memset(msg, 0, 256u);
	strcpy(msg, "Please connect Jig PC!");
	pdTestDisplayMessage(title, msg);
	return 0;
}

int pdTestStartTouchTest(void)
{
	pdDbgPrint("%s:%d: debug: Called %s\n", "jigTest.c", 273, "pdTestStartTouchTest");
	return _showConnectJigPrompt("Touch");
}

int pdTestStartTouchTestMain(void)
{
	pdDbgPrint("%s:%d: debug: Called %s\n", "jigTest.c", 299, "pdTestStartTouchTestMain");
	return _showConnectJigPrompt("Touch");
}

int pdTestJigPreTouchAudio(void) { return pdTestStartTouchTest(); }
int pdTestJigPreCamera(void)     { return _showConnectJigPrompt("Camera"); }
int pdTestJigPreAudio(void)      { return _showConnectJigPrompt("Audio"); }
int pdTestJigPreMotion(void)     { pdTestDisplayStartTitle("Motion Calib"); return 0; }
int pdTestJigPreAnadev(void)     { return _showConnectJigPrompt("AnalogPad Calib"); }
int pdTestJigPreNoop(void)       { return -1; }
int pdTestJigPreIdWrite(void)    { return _showConnectJigPrompt("ID Write"); }
int pdTestJigPreCom(void)        { return _showConnectJigPrompt("COM Test"); }
int pdTestJigPrePad(void)        { return _showConnectJigPrompt("Pad Test"); }
int pdTestJigPreCmdMode(void)    { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreSmt(void)        { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreFatp(void)       { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreAging(void)      { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreProcess(void)    { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreDolce1(void)     { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreDolce2(void)     { return _showConnectJigPrompt("Command Mode"); }
int pdTestJigPreIntg(void)       { return _showConnectJigPrompt("Command Mode"); }

int pdTestJigPreRf(void)
{
	int keyRet, testRet, resRet;

	for (;;) {
		for (;;) {
			keyRet = pdTestDisplayStartTitleWithCtrl("WLAN/BT", 7);
			if (keyRet == 2) {
				testRet = JIG_ERR_CANCELED;
				pdDbgPrint("%s:%d: debug: WLAN Test SKIP\n", "jigTest.c", 435);
				pdLibIdStorageWriteTestResult(4, 3);
				pdLibIdStorageWriteTestResult(5, 3);
				break;
			}
			if (keyRet == 1) {
				testRet = pdTestBtWlan();
				break;
			}
		}

		resRet = pdTestDisplayResultWithCtrl("WLAN/BT", testRet, 7);
		if (resRet != 4)
			break;
		pdLibIdStorageWriteTestResult(4, 2);
		pdLibIdStorageWriteTestResult(5, 2);
	}

	if (resRet < 0 && testRet >= 0)
		return resRet;
	return testRet;
}

int pdTestJigPreBtTarget(void)
{
	pdTestDisplayStartTitleWithCtrl("BT Target Device", 7);
	return pdTestBtTargetDevice();
}

int pdTestJigCmdChangeInterface(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "jigTest.c", 928);
		return JIG_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "jigTest.c", 935);
		*prmLen = 0;
		return JIG_ERR_INVALID_ARG;
	}

	ret = pdTestValidateInterfaceId(prmBuf[0]);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdTestCheckDefineIf(), ret=0x%08x\n", "jigTest.c", 943, ret);
	} else {
		if (prmBuf[0] == 5u) {
			g_factInfo.ifReopenFlag = 1;
		} else {
			g_factInfo.next_interface = prmBuf[0];
		}
		pdDbgPrint("%s:%d: debug: _cmdChangeInterface(), next Interface =0x%x\n",
		           "jigTest.c", 954, g_factInfo.next_interface);
	}
	*prmLen = 0;
	return ret;
}

int pdTestDisplayInterfaceState(int state)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	char msg[32];
	int idx, ret;

	if ((g_factInfo.flags & FACT_FLAG_HEADLESS) != 0u)
		return 0;

	surf.fb = g_factFbParam[0].base;
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 0;
	style.fgColor = 0x00FFFFFFu;
	style.bgColor = 0;
	memset(msg, 0, sizeof(msg));
	pdLibSetPoint(&pt, 480, 260);

	switch (g_factInfo.jigPacketIfType) {
	case 0:  idx = 0; break;
	case 2:  idx = 1; break;
	case 1:  idx = 2; break;
	case 3:  idx = 3; break;
	default: idx = 4; break;
	}

	if (state == 0) {
		ret = 0;
		sprintf(msg, "  Ready (%s)  ", s_ifNameTable[idx]);
	} else if (state == 1) {
		ret = 0;
		sprintf(msg, "Not Ready (%s)", s_ifNameTable[idx]);
	} else {
		ret = JIG_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: Parameter error\n", "jigTest.c", 1003);
	}

	pdLibFontDrawCenter(&surf, &pt, msg, &style);
	return ret;
}

int pdTestPacketOpen(SceUInt8 iface)
{
	PdJigNetConfig cfg;
	int ifType;
	int ret;

	memset(s_netEssidBuf, 0, sizeof(s_netEssidBuf));
	memset(s_netPassBuf, 0, sizeof(s_netPassBuf));
	memset(&cfg, 0, sizeof(cfg));
	cfg.essid = s_netEssidBuf;
	cfg.passPhrase = s_netPassBuf;

	switch (iface) {
	case 1:
		ifType = 0;
		g_factInfo.jigPacketIfType = 0;
		break;
	case 2:
		ifType = 2;
		g_factInfo.jigPacketIfType = 2;
		_loadJigNetConfig(2, &cfg);
		pdDbgPrint("%s:%d: debug: ---------- Interface Change Info ----------\n", "jigTest.c", 99);
		pdDbgPrint("%s:%d: debug: interface  = 0x%x\n", "jigTest.c", 100, 2);
		pdDbgPrint("%s:%d: debug: serverIp   = 0x%08lx\n", "jigTest.c", 101, (unsigned long)cfg.serverIp);
		pdDbgPrint("%s:%d: debug: serverPort = 0x%08x\n", "jigTest.c", 102, cfg.serverPort);
		pdDbgPrint("%s:%d: debug: netmaskBit = 0x%08x\n", "jigTest.c", 103, cfg.netmaskBit);
		pdDbgPrint("%s:%d: debug: clientIp   = 0x%08lx\n", "jigTest.c", 104, (unsigned long)cfg.clientIp);
		pdDbgPrint("%s:%d: debug: defaultGw  = 0x%08lx\n", "jigTest.c", 105, (unsigned long)cfg.defaultGw);
		pdDbgPrint("%s:%d: debug: essid      = %s\n", "jigTest.c", 106, cfg.essid);
		pdDbgPrint("%s:%d: debug: encFormat  = 0x%08x\n", "jigTest.c", 107, cfg.encFormat);
		pdDbgPrint("%s:%d: debug: passPhrase = %s\n", "jigTest.c", 108, cfg.passPhrase);
		break;
	case 3:
		ifType = 1;
		g_factInfo.jigPacketIfType = 1;
		break;
	case 4:
		ifType = 3;
		g_factInfo.jigPacketIfType = 3;
		_loadJigNetConfig(3, &cfg);
		pdDbgPrint("%s:%d: debug: ---------- Interface Change Info ----------\n", "jigTest.c", 117);
		pdDbgPrint("%s:%d: debug: interface  = 0x%x\n", "jigTest.c", 118, 4);
		pdDbgPrint("%s:%d: debug: serverIp   = 0x%08lx\n", "jigTest.c", 119, (unsigned long)cfg.serverIp);
		pdDbgPrint("%s:%d: debug: serverPort = 0x%08x\n", "jigTest.c", 120, cfg.serverPort);
		pdDbgPrint("%s:%d: debug: netmaskBit = 0x%08x\n", "jigTest.c", 121, cfg.netmaskBit);
		pdDbgPrint("%s:%d: debug: clientIp   = 0x%08lx\n", "jigTest.c", 122, (unsigned long)cfg.clientIp);
		pdDbgPrint("%s:%d: debug: defaultGw  = 0x%08lx\n", "jigTest.c", 123, (unsigned long)cfg.defaultGw);
		pdDbgPrint("%s:%d: debug: essid      = %s\n", "jigTest.c", 124, cfg.essid);
		pdDbgPrint("%s:%d: debug: encFormat  = 0x%08x\n", "jigTest.c", 125, cfg.encFormat);
		pdDbgPrint("%s:%d: debug: passPhrase = %s\n", "jigTest.c", 126, cfg.passPhrase);
		break;
	default:
		ifType = 1;
		g_factInfo.jigPacketIfType = 1;
		break;
	}

	s_jigPacket = pdLibJigPacketNew(ifType, &cfg);
	if (s_jigPacket == SCE_NULL) {
		pdDbgPrint("%s:%d: error: pdLibJigPacketNew() failed\n", "jigTest.c", 137);
		return JIG_ERR_NOMEM;
	}

	ret = pdTestDisplayInterfaceState(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdTestDisplayInterfaceState() : 0x%08x\n", "jigTest.c", 145, ret);
		return ret;
	}

	while (s_jigPacket->open(s_jigPacket) < 0) {
		pdDbgPrint("%s:%d: error: Open failed\n", "jigTest.c", 153);
		ret = pdTestDisplayInterfaceState(1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdTestDisplayInterfaceState() : 0x%08x\n", "jigTest.c", 157, ret);
			return ret;
		}
	}

	ret = pdTestDisplayInterfaceState(0);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdTestDisplayInterfaceState() : 0x%08x\n", "jigTest.c", 164, ret);
		return ret;
	}

	if (iface == 3u && (ScePdPower_0C1BD4E1() & 8) != 0) {
		SceUInt32 sysInfo = 0;
		ScePdSyscon_96F943D0(&sysInfo);
		if ((sysInfo & 0xFF00u) == 0x0400u) {
			static const SceUInt8 s_uartWakeSeq[3] = { 0x0D, 0x0A, 0x00 };
			ScePdSyscon_A71C4DCC(2);
			if (s_jigPacket->serial != SCE_NULL && s_jigPacket->serial->ops != SCE_NULL &&
			    s_jigPacket->serial->ops->write != SCE_NULL) {
				s_jigPacket->serial->ops->write(s_uartWakeSeq, 3);
			}
		}
	}
	return ret;
}

void pdTestJigCmdLoop(SceUInt32 modeArg, SceInt32 *outErr, SceUInt16 *outDetail)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint ptCmd, ptRes, ptInfo, ptMiniCmd, ptMiniRes;
	char msg[256];
	PdJigCommandObj *cmdObj;
	int postAction = 0;
	int ret = 0;

	surf.fb = SCE_NULL;
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 0;
	style.fgColor = 0x00FFFFFFu;
	style.bgColor = 0;

	pdLibSetPoint(&ptCmd, 480, 200);
	pdLibSetPoint(&ptRes, 480, 230);
	pdLibSetPoint(&ptInfo, 480, 260);
	pdLibSetPoint(&ptMiniCmd, 830, 10);
	pdLibSetPoint(&ptMiniRes, 830, 30);

	memset(msg, 0, sizeof(msg));
	g_factJigStopFlag = 0;
	strcpy(msg, "Please connect Jig PC!");
	if (modeArg == 2u)
		pdTestDisplayMessage("Motion Calib", msg);

	cmdObj = pdLibJigCommandNew(g_factJigCmdTable, g_factJigCmdTableCount);
	if (cmdObj == SCE_NULL) {
		pdDbgPrint("%s:%d: error: failed pdLibJigCommandNew\n", "jigTest.c", 667);
		return;
	}

	for (;;) {
		int ledIdle = ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) ? 1 : 0;
		int ledBusy = !ledIdle;
		int recvRet;

		ret = vshLedSetModeWrapper(1, ledIdle, SCE_NULL);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: [ERROR]PS/GC LED Control OFF failure = 0x%x\n", "jigTest.c", 681, ret);
			break;
		}

		recvRet = (s_jigPacket != SCE_NULL && s_jigPacket->recv != SCE_NULL)
		        ? s_jigPacket->recv(s_jigPacket) : 0;
		if (recvRet == 0) {
			sceKernelDelayThread(50000);
			continue;
		}

		if (recvRet < 0) {
			ret = vshLedSetModeWrapper(1, ledBusy, SCE_NULL);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: [ERROR]GC LED Control failure = 0x%x\n", "jigTest.c", 698, ret);
				break;
			}

			if (recvRet == JIG_ERR_REOPEN_1 || recvRet == JIG_ERR_REOPEN_2 ||
			    recvRet == JIG_ERR_REOPEN_3 || recvRet == JIG_ERR_REOPEN_4 ||
			    recvRet == JIG_ERR_REOPEN_5 || recvRet == JIG_ERR_REOPEN_6 ||
			    recvRet == JIG_ERR_REOPEN_7) {
				int savedIf, reopenRet;
				pdDbgPrint("%s:%d: error: Recv failed (%08x)\n", "jigTest.c", 709, recvRet);
				if (pdTestDisplayInterfaceState(1) < 0)
					pdDbgPrint("%s:%d: error: pdTestDisplayInterfaceState() : 0x%08x\n",
					           "jigTest.c", 713, ret);
				sceKernelLockMutex(g_factChangingIfMutex, 1, SCE_NULL);
				savedIf = pdFactGetCurrentInterface();
				pdFactSetCurrentInterface(0);
				s_jigPacket->close(s_jigPacket);
				reopenRet = s_jigPacket->open(s_jigPacket);
				pdFactSetCurrentInterface((SceUInt8)savedIf);
				sceKernelUnlockMutex(g_factChangingIfMutex, 1);
				pdDbgPrint("%s:%d: debug: Re-open : 0x%08x\n", "jigTest.c", 724, reopenRet);
				if (reopenRet >= 0) {
					if (pdTestDisplayInterfaceState(0) < 0)
						pdDbgPrint("%s:%d: error: pdTestDisplayInterfaceState() : 0x%08x\n",
						           "jigTest.c", 729, ret);
				}
				sceKernelDelayThread(1000000);
				continue;
			}

			if ((SceUInt32)(recvRet - JIG_ERR_PKT_BASE_A) <= 1u ||
			    (SceUInt32)(recvRet - JIG_ERR_PKT_BASE_B) <= 1u) {
				int sendRet;
				pdDbgPrint("%s:%d: error: packet error (%08x)\n", "jigTest.c", 741, recvRet);
				s_jigPacket->hdr->dataLen = 0;
				if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0u) {
					surf.fb = pdTestGetCurrentFrameBuffer();
					pdLibFontDrawCenter(&surf, &ptCmd, "Command = ------", &style);
					style.fgColor = 0x000000FFu;
					sprintf(msg, " Result = 0x%08x", recvRet);
					pdLibFontDrawCenter(&surf, &ptRes, msg, &style);
				}
				memcpy(s_jigPacket->dataBuf, &recvRet, 4u);
				s_jigPacket->hdr->dataLen += 4u;
				sendRet = s_jigPacket->send(s_jigPacket);
				if (sendRet < 0) {
					pdDbgPrint("%s:%d: error: Send failed\n", "jigTest.c", 755);
					if (sendRet == JIG_ERR_REOPEN_2)
						continue;
				}
			} else {
				pdDbgPrint("%s:%d: error: Recv() failed : 0x%08x\n", "jigTest.c", 762, recvRet);
			}
			sceKernelDelayThread(50000);
			continue;
		}

		/* Valid packet received */
		ret = vshLedSetModeWrapper(1, ledBusy, SCE_NULL);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: [ERROR]GC LED Control failure = 0x%x\n", "jigTest.c", 772, ret);
			break;
		}

		if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0u) {
			surf.fb = pdTestGetCurrentFrameBuffer();
			if (modeArg == 0u) {
				style.fgColor = 0x00FFFFFFu;
				memset(msg, 0, sizeof(msg));
				sprintf(msg, "Command = 0x%04x", s_jigPacket->hdr->cmdId);
				pdLibFontDrawCenter(&surf, &ptCmd, msg, &style);
				strcpy(msg, " Result = ----------");
				pdLibFontDrawCenter(&surf, &ptRes, msg, &style);
			} else if (modeArg == 3u) {
				style.fgColor = 0x00FFFFFFu;
				style.sizeOrAlign = 1;
				memset(msg, 0, sizeof(msg));
				sprintf(msg, "Command = 0x%04x ", s_jigPacket->hdr->cmdId);
				pdLibFontDrawCenter(&surf, &ptMiniCmd, msg, &style);
				strcpy(msg, " Result = ---------- ");
				pdLibFontDrawCenter(&surf, &ptMiniRes, msg, &style);
			}
			pdTestDisplayMicroUsbState(g_factInfo.microUsbInfo);
		}

		{
			SceInt32 cmdRet = cmdObj->exec(cmdObj, s_jigPacket->hdr->cmdId,
			                               s_jigPacket->dataBuf, &s_jigPacket->hdr->dataLen,
			                               g_factInfo.flags);
			SceUInt32 respCode = (SceUInt32)cmdRet;

			if (cmdRet == JIG_ERR_POST_TRIGGER) {
				respCode = 0;
				postAction = 1;
			} else if (s_jigPacket->hdr->cmdId == 0x4E01u && s_jigPacket->dataBuf[4] == 7u) {
				pdDbgPrint("%s:%d: debug: Wait Update Disp Off\n", "jigTest.c", 821);
				postAction = 2;
				pdLibJigCmdPupUpdateWaitStatus(9, 10);
			} else if (cmdRet < 0) {
				if (cmdRet != JIG_ERR_TOUCH_MULTI)
					pdDbgPrint("%s:%d: error: cmd exec failed (%08x)\n", "jigTest.c", 825, cmdRet);
				s_jigPacket->hdr->dataLen = 0;
				if (outErr != SCE_NULL)
					*outErr = cmdRet;
				if (outDetail != SCE_NULL)
					*outDetail = s_jigPacket->hdr->cmdId;
			}

			s_jigPacket->dataBuf[0] = (SceUInt8)(respCode & 0xFFu);
			s_jigPacket->dataBuf[1] = (SceUInt8)((respCode >> 8) & 0xFFu);
			s_jigPacket->dataBuf[2] = (SceUInt8)((respCode >> 16) & 0xFFu);
			s_jigPacket->dataBuf[3] = (SceUInt8)((respCode >> 24) & 0xFFu);
			s_jigPacket->hdr->dataLen += 4u;

			if ((g_factInfo.flags & FACT_FLAG_HEADLESS) == 0u) {
				surf.fb = pdTestGetCurrentFrameBuffer();
				if (modeArg == 0u) {
					style.fgColor = 0x00FFFFFFu;
					sprintf(msg, "Command = 0x%04x", s_jigPacket->hdr->cmdId);
					pdLibFontDrawCenter(&surf, &ptCmd, msg, &style);
					style.fgColor = ((SceInt32)respCode >= 0) ? 0x0000FF00u : 0x000000FFu;
					sprintf(msg, " Result = 0x%08x", respCode);
					pdLibFontDrawCenter(&surf, &ptRes, msg, &style);
				} else if (modeArg == 3u) {
					style.fgColor = 0x00FFFFFFu;
					sprintf(msg, "Command = 0x%04x ", s_jigPacket->hdr->cmdId);
					pdLibFontDrawCenter(&surf, &ptMiniCmd, msg, &style);
					style.fgColor = ((SceInt32)respCode >= 0) ? 0x0000FF00u : 0x000000FFu;
					style.sizeOrAlign = 1;
					sprintf(msg, " Result = 0x%08x ", respCode);
					pdLibFontDrawCenter(&surf, &ptMiniRes, msg, &style);
				}
				pdTestDisplayMicroUsbState(g_factInfo.microUsbInfo);
			}
		}

		ret = s_jigPacket->send(s_jigPacket);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: Send failed\n", "jigTest.c", 883);
			if (ret == JIG_ERR_REOPEN_2)
				continue;
		}

		if (postAction == 1) {
			postAction = 0;
			pdTestPostCmdExecTrigger();
		} else if (postAction == 2) {
			postAction = 0;
			pdDbgPrint("%s:%d: debug: Send Cmd Res (Update Finish)\n", "jigTest.c", 894);
			pdLibJigCmdPupUpdateFinishNotify(10);
		}

		if (g_factJigStopFlag == 1) {
			pdDbgPrint("%s:%d: debug: Test End!\n", "jigTest.c", 899);
			sceKernelDelayThread(1000000);
			break;
		}
		sceKernelDelayThread(50000);
	}

	pdLibJigCommandDelete(cmdObj);
}

int pdTestJigCmdEndTest(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "jigTest.c", 1027);
		if (prmLen != SCE_NULL) *prmLen = 0;
		return JIG_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter length error\n", "jigTest.c", 1034);
		ret = JIG_ERR_INVALID_ARG;
	} else {
		g_factJigStopFlag = 1;
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}
