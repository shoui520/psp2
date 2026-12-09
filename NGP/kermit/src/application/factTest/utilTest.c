/*
 * NGP/kermit/src/application/factTest/utilTest.c
 *
 * Framebuffer state, command sequence queue (IDStorage / factTest command list),
 * status banner UI, button-wait helpers, and framebuffer refresh thread.
 */

#include "factTest.h"

static void   *s_currentFb       = SCE_NULL;
static SceUID  s_setFbThreadId   = -1;
static volatile int s_setFbRun   = 0;
static int     s_cmdListCursor   = 0;

int pdTestSetCurrentFrameBuffer(void *fbBase)
{
	if (fbBase == SCE_NULL)
		return -1;
	s_currentFb = fbBase;
	return 0;
}

void *pdTestGetCurrentFrameBuffer(void)
{
	return s_currentFb;
}

int pdTestInitCommandList(void)
{
	memset(g_factInfo.cmdList, 0, sizeof(g_factInfo.cmdList));
	g_factInfo.cmdCount = 0;
	g_factInfo.cmdIndex = 0;
	s_cmdListCursor = 0;
	return 0;
}

int pdTestLoadCommandList(void)
{
	SceUInt8 leaf[512];
	int ret, i;

	memset(leaf, 0, sizeof(leaf));
	ret = pdLibLeaf0118Read(leaf, sizeof(leaf));
	if (ret >= 0 && leaf[0] > 0 && leaf[0] <= 44) {
		g_factInfo.cmdCount = (SceInt32)leaf[0];
		for (i = 0; i < g_factInfo.cmdCount; i++)
			g_factInfo.cmdList[i] = leaf[1 + i];
	} else {
		/* Fallback default: launch manual menu (command 0x00) */
		g_factInfo.cmdList[0] = 0x00;
		g_factInfo.cmdCount = 1;
	}
	s_cmdListCursor = 0;
	return 0;
}

int pdTestGetCommandFromList(SceUInt8 *outCmdId)
{
	if (outCmdId == SCE_NULL)
		return -1;
	if (s_cmdListCursor < 0 || s_cmdListCursor >= g_factInfo.cmdCount)
		return -2;
	*outCmdId = g_factInfo.cmdList[s_cmdListCursor];
	return 0;
}

int pdTestAdvanceCommandList(void)
{
	s_cmdListCursor++;
	return 0;
}

int pdTestDisplayMessage(const char *title, const char *msg)
{
	if (s_currentFb == SCE_NULL)
		return 0;

	pdLibDispFillColor(s_currentFb, 960, 544, 960, 0xFF001028u);
	if (title != SCE_NULL)
		pdLibFontDrawString(s_currentFb, 48, 64, 0xFF00FFFFu, title);
	if (msg != SCE_NULL)
		pdLibFontDrawString(s_currentFb, 48, 128, 0xFFFFFFFFu, msg);
	sceDisplayWaitVblankStart();
	return 0;
}

int pdTestDisplayErrorWait(void)
{
	if (s_currentFb != SCE_NULL) {
		pdLibFontDrawString(s_currentFb, 48, 460, 0xFF0000FFu, "O : Push Start");
		sceDisplayWaitVblankStart();
	}
	return pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
}

int pdTestDisplayMicroUsbState(SceUInt32 microUsbInfo)
{
	char buf[64];

	if (s_currentFb == SCE_NULL)
		return 0;
	snprintf(buf, sizeof(buf), "MicroUsbInfo 0x%08x", (unsigned)microUsbInfo);
	pdLibFontDrawString(s_currentFb, 560, 16, 0xFFFFFF00u, buf);
	return 0;
}

int pdTestReopenPrompt(void)
{
	pdTestDisplayMessage("INTERFACE REOPEN", "Reconnect cable and press O");
	return pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
}

int pdTestWaitKeyCtrlNum(SceUInt32 mask, int count)
{
	SceCtrlData pad;
	SceUInt32 prev = 0;
	int hits = 0;

	PD_LOG_DBG("utilTest.c", 220, "Called %s\n", "pdTestWaitKeyCtrlNum");
	if (count <= 0)
		count = 1;

	while (hits < count) {
		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0) {
			SceUInt32 trig = pad.buttons & ~prev;
			prev = pad.buttons;
			if ((trig & mask) != 0)
				hits++;
		}
		sceDisplayWaitVblankStart();
	}
	return 0;
}

int pdTestWaitKeyCtrlNum2(SceUInt32 mask, int count)
{
	PD_LOG_DBG("utilTest.c", 248, "Called %s\n", "pdTestWaitKeyCtrlNum2");
	return pdTestWaitKeyCtrlNum(mask, count);
}

int pdTestWaitKeyRetry(SceUInt32 okMask, SceUInt32 retryMask)
{
	SceCtrlData pad;
	SceUInt32 prev = 0;

	PD_LOG_DBG("utilTest.c", 260, "Called %s\n", "pdTestWaitKeyRetry");
	for (;;) {
		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0) {
			SceUInt32 trig = pad.buttons & ~prev;
			prev = pad.buttons;
			if ((trig & okMask) != 0)
				return 0;
			if ((trig & retryMask) != 0)
				return 1;
		}
		sceDisplayWaitVblankStart();
	}
}

static int _setFramebufThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;

	while (s_setFbRun) {
		if (g_factFbParam[0].base != SCE_NULL)
			sceDisplaySetFrameBuf(&g_factFbParam[0], SCE_DISPLAY_SETBUF_NEXTFRAME);
		sceDisplayWaitVblankStart();
	}
	return 0;
}

int pdTestStartSetFramebufThread(void)
{
	if (s_setFbThreadId >= 0)
		return 0;
	s_setFbRun = 1;
	s_setFbThreadId = sceKernelCreateThread("factSetFbThread", _setFramebufThread,
	                                        0x70, 0x4000, 0, 0, SCE_NULL);
	if (s_setFbThreadId < 0)
		return s_setFbThreadId;
	return sceKernelStartThread(s_setFbThreadId, 0, SCE_NULL);
}

int pdTestStopSetFramebufThread(void)
{
	if (s_setFbThreadId < 0)
		return 0;
	s_setFbRun = 0;
	sceKernelWaitThreadEnd(s_setFbThreadId, SCE_NULL, SCE_NULL);
	sceKernelDeleteThread(s_setFbThreadId);
	s_setFbThreadId = -1;
	return 0;
}
