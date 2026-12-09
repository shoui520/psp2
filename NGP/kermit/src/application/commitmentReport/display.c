/*
 * NGP/kermit/src/application/commitmentReport/display.c
 *
 * Double-buffered 960x544 SceDbgFont display thread and status/network/USB
 * overlay rendering for commitmentReport (0x81000CD8..0x81001608).
 */

#include "commitmentReport.h"

#define DISP_WIDTH              960
#define DISP_HEIGHT             544
#define DISP_PITCH              960
#define DISP_FB_SIZE            (DISP_PITCH * DISP_HEIGHT * 4u) /* 0x1FE000 */
#define DISP_MEMBLOCK_SIZE      0x00400000u
#define DISP_MEMBLOCK_TYPE      0x09408060u

#define DISP_ERR_INVAL          ((int)0x80010016u)
#define DISP_ERR_ALREADY        ((int)0x80010078u)
#define DISP_EVF_NOT_MET        ((int)0x800280E3u)

#define COLOR_WHITE             0x00FFFFFFu
#define COLOR_GREEN             0x0000FF00u
#define COLOR_YELLOW            0x0000FFFFu

#define KEY_OVERLAY_SHOW        0x00000311u
#define KEY_OVERLAY_HIDE        0x00000341u

typedef struct CommitDisplayState {
	void                 *fbBase[2];        /* +0x00 */
	SceInt32              fbIndex;          /* +0x08 */
	SceInt32              initialized;      /* +0x0C */
	SceDisplayFrameBuf    dispParam;        /* +0x10..+0x27 */
	SceDbgFontConfig      fontCfg;          /* +0x28 */
	SceDbgFontFrameBufInfo fontFb;          /* +0x2C..+0x3F */
	CommitmentDisplayInfo info;             /* +0x40..+0x5B */
	char                  ethLineBuf[32];   /* +0x5C..+0x7B */
	char                  netLineBuf[4][64];/* +0x7C..+0x17B */
	SceInt32              showOverlay;      /* +0x17C */
	char                  usbLineBuf[24];   /* +0x180..+0x197 */
} CommitDisplayState;

static const SceInt32 s_fontCharHeight[2] = { 8, 16 }; /* 0x8107A56C */

/* Handles initialized to -1 (0x810986CC..0x810986D8) */
static SceUID s_fbMemUid   = -1;
static SceUID s_dispMutex  = -1;
static SceUID s_dispThread = -1;
static SceUID s_dispEvf    = -1;

static CommitDisplayState s_disp;

/* 0x8100101C */
static int commitDisplayPrint(int x, int y, SceUInt32 color, const char *str)
{
	if (str == SCE_NULL)
		return DISP_ERR_INVAL;
	return sceDbgFontPrint(x, y, color, str);
}

/* 0x81001188 */
static int commitDisplayPrintCenter(int cx, int cy, SceUInt32 color, const char *str)
{
	int charW, charH, strW;

	if (str == SCE_NULL)
		return DISP_ERR_INVAL;

	if (s_disp.fontCfg.fontSize == SCE_DBGFONT_FONTSIZE_DEFAULT)
		charW = 8;
	else if (s_disp.fontCfg.fontSize == SCE_DBGFONT_FONTSIZE_LARGE)
		charW = 16;
	else
		return DISP_ERR_INVAL;

	strW = charW * (int)strlen(str);
	if (strW < 0)
		return strW;
	if ((SceUInt32)s_disp.fontCfg.fontSize > 1u)
		return DISP_ERR_INVAL;

	charH = s_fontCharHeight[s_disp.fontCfg.fontSize];
	if (charH < 0)
		return charH;

	return sceDbgFontPrint(cx - (strW / 2), cy - (charH / 2), color, str);
}

/* 0x8100103C */
static void commitDisplayDrawEthInfo(void)
{
	SceNetIfInfo ifInfo;
	char ipStr[20];
	int ret;

	memset(s_disp.ethLineBuf, 0, sizeof(s_disp.ethLineBuf));
	memset(ipStr, 0, sizeof(ipStr));

	ret = sceNetShowIfconfig(1, &ifInfo, 1);
	if (ret < 0) {
		memcpy(s_disp.ethLineBuf, "ETH0 none", 10u);
		commitDisplayPrint(480, 355, COLOR_YELLOW, s_disp.ethLineBuf);
		return;
	}

	snprintf(s_disp.ethLineBuf, sizeof(s_disp.ethLineBuf), "ifname: %s", ifInfo.ifName);
	commitDisplayPrint(480, 325, COLOR_YELLOW, s_disp.ethLineBuf);

	snprintf(s_disp.ethLineBuf, sizeof(s_disp.ethLineBuf), "flags : %08x",
	         (unsigned int)(ifInfo.flags & 0x41u));
	commitDisplayPrint(480, 355, COLOR_YELLOW, s_disp.ethLineBuf);

	if ((ifInfo.flags & 0x40u) != 0u) {
		(void)sceNetHtonl(ifInfo.ipAddr);
		sceNetInetNtop(2, &ifInfo.ipAddr, ipStr, sizeof(ipStr));
		snprintf(s_disp.ethLineBuf, sizeof(s_disp.ethLineBuf), "ipaddr: %s", ipStr);
		commitDisplayPrint(480, 385, COLOR_YELLOW, s_disp.ethLineBuf);
	}
}

/* 0x81001224 */
static void commitDisplayRender(void)
{
	char textBuf[256];
	const char *title;
	const PdJigNetConfig *netCfg;
	SceUInt32 ifType;

	if (sceKernelLockMutex(s_dispMutex, 1, SCE_NULL) < 0)
		return;

	title = (s_disp.info.title != SCE_NULL) ? s_disp.info.title : "Unkown";
	snprintf(textBuf, sizeof(textBuf), "[ %s TEST ]", title);
	commitDisplayPrintCenter(480, 100, COLOR_WHITE, textBuf);

	if (s_disp.info.statusMsg != SCE_NULL) {
		snprintf(textBuf, sizeof(textBuf), "%s", s_disp.info.statusMsg);
		commitDisplayPrintCenter(480, 200, COLOR_WHITE, textBuf);
	} else {
		snprintf(textBuf, sizeof(textBuf), "Command = 0x%04x    ", (unsigned int)s_disp.info.cmdId);
		commitDisplayPrintCenter(480, 200, COLOR_WHITE, textBuf);

		if (s_disp.info.isRunning != 0) {
			memcpy(textBuf, "Result  = --------", 19u);
		} else {
			snprintf(textBuf, sizeof(textBuf), "Result  = 0x%08x",
			         (unsigned int)s_disp.info.result);
		}
		commitDisplayPrintCenter(480, 230, COLOR_GREEN, textBuf);
	}

	netCfg = s_disp.info.netCfg;
	ifType = s_disp.info.ifType;
	if (netCfg != SCE_NULL) {
		memset(s_disp.netLineBuf, 0, sizeof(s_disp.netLineBuf));
		if (ifType >= COMMIT_IF_USB_ETHER && ifType <= COMMIT_IF_USB_ETHER_DOLCE) {
			SceUInt32 cip = netCfg->clientIp;
			SceUInt32 sip = netCfg->serverIp;

			memcpy(s_disp.netLineBuf[0], "--- NETWORK info ---", 21u);
			snprintf(s_disp.netLineBuf[1], sizeof(s_disp.netLineBuf[1]),
			         "client: %ld.%ld.%ld.%ld",
			         (long)((cip >> 24) & 0xFFu),
			         (long)((cip >> 16) & 0xFFu),
			         (long)((cip >> 8) & 0xFFu),
			         (long)(cip & 0xFFu));
			snprintf(s_disp.netLineBuf[2], sizeof(s_disp.netLineBuf[2]),
			         "server: %ld.%ld.%ld.%ld:%d",
			         (long)((sip >> 24) & 0xFFu),
			         (long)((sip >> 16) & 0xFFu),
			         (long)((sip >> 8) & 0xFFu),
			         (long)(sip & 0xFFu),
			         (int)netCfg->serverPort);
			snprintf(s_disp.netLineBuf[3], sizeof(s_disp.netLineBuf[3]),
			         "ESSID : %s",
			         (netCfg->essid != SCE_NULL) ? netCfg->essid : "");

			commitDisplayPrint(480, 415, COLOR_WHITE, s_disp.netLineBuf[0]);
			commitDisplayPrint(480, 445, COLOR_WHITE, s_disp.netLineBuf[1]);
			commitDisplayPrint(480, 475, COLOR_WHITE, s_disp.netLineBuf[2]);
			commitDisplayPrint(480, 505, COLOR_WHITE, s_disp.netLineBuf[3]);
		}
	}

	sceKernelUnlockMutex(s_dispMutex, 1);
}

/* 0x81001490: pdSetFrameBufThread */
static int _pdSetFrameBufThread(SceSize args, void *argp)
{
	SceUInt32 outBits = 0;
	SceCtrlData pad;
	int ret;

	(void)args;
	(void)argp;

	for (;;) {
		sceDisplayWaitVblankStart();

		ret = sceKernelPollEventFlag(s_dispEvf, 1u, 3u, &outBits);
		if ((ret >= 0 || ret == DISP_EVF_NOT_MET) && (outBits & 1u) != 0u)
			break;

		s_disp.fbIndex ^= 1;
		s_disp.dispParam.base = s_disp.fbBase[s_disp.fbIndex];
		s_disp.fontFb.base    = s_disp.fbBase[s_disp.fbIndex];

		commitDisplayClear();
		commitDisplayRender();

		if (sceCtrlPeekBufferPositive(0, &pad, 1) >= 0) {
			if ((pad.buttons & KEY_OVERLAY_SHOW) == KEY_OVERLAY_SHOW)
				s_disp.showOverlay = 1;
			if ((pad.buttons & KEY_OVERLAY_HIDE) == KEY_OVERLAY_HIDE)
				s_disp.showOverlay = 0;
		}

		if (s_disp.showOverlay != 0) {
			if ((pdLibCommonGetHwType() & 0x10F) != 0) {
				int usbState;
				memset(s_disp.usbLineBuf, 0, sizeof(s_disp.usbLineBuf));
				usbState = SceUsbDevSerial_C0FDECAF();
				snprintf(s_disp.usbLineBuf, sizeof(s_disp.usbLineBuf),
				         "usbstate:%08x", (unsigned int)usbState);
				commitDisplayPrint(480, 355, COLOR_YELLOW, s_disp.usbLineBuf);
			}
			commitDisplayDrawEthInfo();
		}

		sceDbgFontFlush(&s_disp.fontFb);
		sceDisplaySetFrameBuf(&s_disp.dispParam, 1);
	}

	sceKernelExitThread(ret);
	return ret;
}

/* 0x81000CD8 */
int commitDisplayClear(void)
{
	if (s_fbMemUid < 0)
		return DISP_ERR_INVAL;
	memset(s_disp.fbBase[s_disp.fbIndex], 0, DISP_FB_SIZE);
	return 0;
}

/* 0x81000D24 */
int commitDisplayInit(void)
{
	int ret;

	if (s_disp.initialized != 0)
		return DISP_ERR_ALREADY;

	ret = sceKernelAllocMemBlock("FrameBuffer", DISP_MEMBLOCK_TYPE, DISP_MEMBLOCK_SIZE, SCE_NULL);
	if (ret < 0)
		return ret;
	s_fbMemUid = ret;

	ret = sceKernelGetMemBlockBase(s_fbMemUid, &s_disp.fbBase[0]);
	if (ret < 0)
		return ret;

	s_disp.fbBase[1] = (SceUInt8 *)s_disp.fbBase[0] + 0x200000u;
	memset(s_disp.fbBase[0], 0, DISP_MEMBLOCK_SIZE);

	s_disp.fbIndex               = 0;
	s_disp.dispParam.size        = sizeof(SceDisplayFrameBuf);
	s_disp.dispParam.base        = s_disp.fbBase[0];
	s_disp.dispParam.pitch       = DISP_PITCH;
	s_disp.dispParam.pixelformat = 0u;
	s_disp.dispParam.width       = DISP_WIDTH;
	s_disp.dispParam.height      = DISP_HEIGHT;

	s_disp.fontCfg.fontSize      = SCE_DBGFONT_FONTSIZE_LARGE;
	s_disp.fontFb.base           = s_disp.fbBase[0];
	s_disp.fontFb.pitch          = DISP_PITCH;
	s_disp.fontFb.pixelFormat    = SCE_DBGFONT_PIXELFORMAT_A8B8G8R8;
	s_disp.fontFb.width          = DISP_WIDTH;
	s_disp.fontFb.height         = DISP_HEIGHT;

	ret = sceDbgFontInit(&s_disp.fontCfg);
	if (ret < 0)
		return ret;

	ret = commitDisplayClear();
	if (ret < 0)
		return ret;

	s_dispMutex = -1;
	ret = sceKernelCreateMutex("ScePdCommitDIspMutex", 0x2000u, 0, SCE_NULL);
	if (ret < 0)
		return ret;
	s_dispMutex = ret;

	if (s_dispThread != -1)
		return DISP_ERR_ALREADY;

	ret = sceKernelCreateEventFlag("pdSetFrameBufEvent", 0, 0, SCE_NULL);
	if (ret < 0)
		return ret;
	s_dispEvf = ret;

	ret = sceKernelCreateThread("pdSetFrameBufThread", _pdSetFrameBufThread,
	                            0x10000100, 0x40000u, 0, 0x70000, SCE_NULL);
	if (ret < 0)
		return ret;
	s_dispThread = ret;

	ret = sceKernelStartThread(s_dispThread, 0, SCE_NULL);
	if (ret >= 0)
		s_disp.initialized = 1;
	return ret;
}

/* 0x81000EC0 */
int commitDisplayTerm(void)
{
	SceUInt32 timeout = 1000000u;
	int ret;

	if (s_dispThread == -1)
		return DISP_ERR_ALREADY;

	ret = sceKernelSetEventFlag(s_dispEvf, 1u);
	if (ret < 0)
		return ret;

	ret = sceKernelWaitThreadEnd(s_dispThread, SCE_NULL, &timeout);
	if (ret < 0)
		return ret;

	ret = sceKernelDeleteThread(s_dispThread);
	if (ret < 0)
		return ret;

	ret = sceKernelDeleteEventFlag(s_dispEvf);
	if (ret < 0)
		return ret;

	s_dispEvf    = -1;
	s_dispThread = -1;

	sceDbgFontExit();

	if (s_fbMemUid >= 0) {
		ret = sceKernelFreeMemBlock(s_fbMemUid);
		if (ret < 0)
			return ret;
		s_fbMemUid = -1;
	}

	ret = sceKernelDeleteMutex(s_dispMutex);
	if (ret < 0)
		return ret;

	s_dispMutex = -1;
	s_disp.initialized = 0;
	return ret;
}

/* 0x81000FA4 */
int commitDisplayUpdateInfo(const CommitmentDisplayInfo *info)
{
	int ret;

	ret = sceKernelLockMutex(s_dispMutex, 1, SCE_NULL);
	if (ret < 0)
		return ret;

	s_disp.info = *info;
	return sceKernelUnlockMutex(s_dispMutex, 1);
}
