/*
 * SceCompatDiagTest (os0:kd/compat_diag.skprx, FW 1.000.000)
 *
 * ePSP (Kermit PspEmu) factory diagnostic test kernel module:
 *  - Allocates 16 MiB display framebuffer and 64 MiB ePSP main DRAM window.
 *  - Maps Kermit LCDDMA (0xE5071000), Mailbox (0xE5070000), and Shared SRAM
 *    (0xE8100000) MMIO regions.
 *  - Loads os0:kd/pcbc.skprx via SceSblFwLoader, boots compat_sm via F00D,
 *    copies the embedded mini-PSP flash0 and MIPS light.prx (Dolphin 3D demo)
 *    into ePSP DRAM, registers SceCompat0..15 IRQs, starts the Allegrex MIPS
 *    core, configures LCDDMA, performs the boot handshake, and forwards
 *    controller state to ePSP until SELECT is pressed.
 *  - Displays the factory OK / NG judgment menu via Lib-PSP2libdbgfont, writes
 *    the verdict into IDStorage leaf 0x102 (+0x18 = 8, +0x19 = 1/4), and
 *    places the console into standby.
 */

#include "compat_diag.h"

/* Initialized .data (4 bytes: 0xFFFFFFFF) */
static int g_compatMainResult = -1;

/* Uninitialized .bss globals */
static SceCompatLcdDmaRegs  *g_lcdDmaBase;
static uint8_t              *g_compatMainBase;
static uint8_t               g_idStorageLeafBuf[SCE_COMPAT_IDSTORAGE_SIZE];
static SceCompatSharedSram  *g_sharedSramBase;
static volatile int          g_compatMainDone;
static void                 *g_fbBase;
static SceCompatMailboxRegs *g_mailboxBase;

static const SceCompatIrqEntry g_compatIrqTable[SCE_COMPAT_IRQ_COUNT] = {
	{ 0x40U, "SceCompat0",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x41U, "SceCompat1",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x42U, "SceCompat2",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x43U, "SceCompat3",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x44U, "SceCompat4",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x45U, "SceCompat5",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x46U, "SceCompat6",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x47U, "SceCompat7",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x48U, "SceCompat8",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x49U, "SceCompat9",  SCE_COMPAT_IRQ_PRIORITY },
	{ 0x4AU, "SceCompat10", SCE_COMPAT_IRQ_PRIORITY },
	{ 0x4BU, "SceCompat11", SCE_COMPAT_IRQ_PRIORITY },
	{ 0x4CU, "SceCompat12", SCE_COMPAT_IRQ_PRIORITY },
	{ 0x4DU, "SceCompat13", SCE_COMPAT_IRQ_PRIORITY },
	{ 0x4EU, "SceCompat14", SCE_COMPAT_IRQ_PRIORITY },
	{ 0x4FU, "SceCompat15", SCE_COMPAT_IRQ_PRIORITY },
};

static const char *const g_okBanner[8] = {
	" ***  *   * ",
	"*   * *  *  ",
	"*   * * *   ",
	"*   * **    ",
	"*   * **    ",
	"*   * * *   ",
	"*   * *  *  ",
	" ***  *   * ",
};

static const char *const g_ngBanner[8] = {
	"*   *  **** ",
	"**  * *    *",
	"**  * *     ",
	"* * * *     ",
	"* * * *  ***",
	"*  ** *    *",
	"*  ** *   **",
	"*   *  *** *",
};

static inline void compatDmbSy(void)
{
	__asm__ volatile("dmb sy" ::: "memory");
}

static int compatMenuThread(SceSize arglen, void *argp)
{
	SceCtrlData ctrl;
	SceDbgFontConfig fontCfg;
	SceDbgFontFbInfo fbInfo;
	char resultText[256];
	uint32_t okColor;
	uint32_t ngColor;
	int selection;
	int row;

	(void)arglen;
	(void)argp;

	SceKernelSuspendForDriver_4DF40893(0);

	/* Wait for SELECT to exit the running ePSP 3D dolphin test */
	for (;;) {
		sceCtrlPeekBufferPositive(0, &ctrl, 1);
		if ((ctrl.buttons & SCE_CTRL_SELECT) != 0U)
			break;
		sceKernelPowerTick(0);
		sceDisplayWaitVblankStart();
	}

	fontCfg.mode = SCE_DBGFONT_MODE_16X16;
	sceDbgFontInit(&fontCfg);

	selection = 1;
	okColor = 0xFF00FF00U;
	ngColor = 0xFF808080U;

	fbInfo.base = g_fbBase;
	fbInfo.pitch = SCE_COMPAT_DISPLAY_PITCH;
	fbInfo.format = 0;
	fbInfo.width = SCE_COMPAT_DISPLAY_WIDTH;
	fbInfo.height = SCE_COMPAT_DISPLAY_HEIGHT;

	for (;;) {
		for (row = 0; row < 8; row++) {
			int y = 50 + row * 20;
			sceDbgFontPrint(20, y, okColor, g_okBanner[row]);
			sceDbgFontPrint(260, y, ngColor, g_ngBanner[row]);
		}

		if (g_compatMainDone != 0) {
			snprintf(resultText, sizeof(resultText), "0x%08x",
				 (unsigned int)g_compatMainResult);
			sceDbgFontPrint(292, 20, 0xFFFFFFFFU, resultText);
			g_compatMainDone = 0;
		}

		sceDbgFontFlush(&fbInfo);
		sceCtrlPeekBufferPositive(0, &ctrl, 1);

		if ((ctrl.buttons & SCE_CTRL_LEFT) != 0U) {
			selection = 1;
			okColor = 0xFF00FF00U;
			ngColor = 0xFF808080U;
		} else if ((ctrl.buttons & SCE_CTRL_RIGHT) != 0U) {
			selection = 2;
			okColor = 0xFF808080U;
			ngColor = 0xFF0000FFU;
		} else if ((ctrl.buttons & SCE_CTRL_CIRCLE) != 0U) {
			memset(g_idStorageLeafBuf, 0, sizeof(g_idStorageLeafBuf));
			if (sceIdStorageLookup(SCE_COMPAT_IDSTORAGE_LEAF, 0,
					       g_idStorageLeafBuf,
					       sizeof(g_idStorageLeafBuf)) >= 0) {
				g_idStorageLeafBuf[0x19] = (selection == 2) ? 4U : 1U;
				g_idStorageLeafBuf[0x18] = 8U;
				if (sceIdStorageUpdate(SCE_COMPAT_IDSTORAGE_LEAF, 0,
						       g_idStorageLeafBuf,
						       sizeof(g_idStorageLeafBuf)) >= 0 &&
				    sceIdStorageFlush() >= 0) {
					break;
				}
			}
		}

		sceKernelPowerTick(0);
		sceDisplayWaitVblankStart();
	}

	scePowerCancelRequest();
	SceKernelSuspendForDriver_2BB92967(0);
	scePowerRequestStandby();
	return 0;
}

static int compatIrqHandler(int irq, void *userCtx)
{
	int intrState;
	int ret;
	uint32_t idx;

	(void)userCtx;

	intrState = sceKernelCpuSuspendIntr();
	sceKernelDisableIntr(irq);

	idx = (uint32_t)irq - SCE_COMPAT_IRQ_BASE;
	g_mailboxBase->ack[idx] = 0xFFFFFFFFU;
	g_mailboxBase->send[idx] = 0xFFFFFFFFU;

	ret = sceKernelEnableIntr(irq);
	if (ret != 0)
		return ret;

	sceKernelCpuResumeIntr(intrState);
	return -1;
}

static int compatMainThread(SceSize arglen, void *argp)
{
	SceKernelAllocMemBlockOpt opt;
	SceKernelIntrOptParam intrOpt;
	SceCtrlData ctrl;
	SceUID uidLcdDma = -1;
	SceUID uidMailbox = -1;
	SceUID uidSharedSram = -1;
	SceUID uidMain;
	uint32_t pa = 0;
	SceSize fwOutSize = 0;
	volatile uint32_t *handshake;
	uint32_t i;
	int ret = -1;

	(void)arglen;
	(void)argp;

	/* Map SceCompatLCDDMA (0xE5071000) */
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_PADDR;
	opt.paddr = SCE_COMPAT_LCDDMA_PADDR;
	uidLcdDma = sceKernelAllocMemBlockForKernel("SceCompatLCDDMA",
						    SCE_KERNEL_MEMBLOCK_TYPE_DEVICE_RW_NC,
						    0x1000U, &opt);
	if (uidLcdDma < 0 ||
	    sceKernelGetMemBlockBase(uidLcdDma, (void **)&g_lcdDmaBase) < 0) {
		if (uidLcdDma > 0)
			sceKernelFreeMemBlock(uidLcdDma);
		goto done;
	}

	/* Map SceCompatMailbox (0xE5070000) */
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_PADDR;
	opt.paddr = SCE_COMPAT_MAILBOX_PADDR;
	uidMailbox = sceKernelAllocMemBlockForKernel("SceCompatMailbox",
						     SCE_KERNEL_MEMBLOCK_TYPE_DEVICE_RW_SO,
						     0x1000U, &opt);
	if (uidMailbox < 0 ||
	    sceKernelGetMemBlockBase(uidMailbox, (void **)&g_mailboxBase) < 0) {
		if (uidMailbox > 0)
			sceKernelFreeMemBlock(uidMailbox);
		sceKernelFreeMemBlock(uidLcdDma);
		goto done;
	}

	/* Map SceCompatSharedSram (0xE8100000) */
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_PADDR;
	opt.paddr = SCE_COMPAT_SHARED_SRAM_PADDR;
	uidSharedSram = sceKernelAllocMemBlockForKernel("SceCompatSharedSram",
							SCE_KERNEL_MEMBLOCK_TYPE_DEVICE_RW_NC,
							0x1000U, &opt);
	if (uidSharedSram < 0 ||
	    sceKernelGetMemBlockBase(uidSharedSram, (void **)&g_sharedSramBase) < 0) {
		if (uidSharedSram > 0)
			sceKernelFreeMemBlock(uidSharedSram);
		sceKernelFreeMemBlock(uidMailbox);
		sceKernelFreeMemBlock(uidLcdDma);
		goto done;
	}

	/* Allocate 64 MiB contiguous ePSP DRAM window */
	uidMain = sceKernelAllocMemBlockForKernel("sceCompatMain",
						  SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW_CONTIG,
						  SCE_COMPAT_MAIN_SIZE, NULL);
	if (uidMain < 0 ||
	    sceKernelGetMemBlockBase(uidMain, (void **)&g_compatMainBase) != 0) {
		goto done;
	}

	/* Load PSP compatibility boot firmware (os0:kd/pcbc.skprx) into +0x600000 */
	fwOutSize = 0;
	if (sceSblFwLoaderSetPath("os0:kd/pcbc.skprx", 0) == 0) {
		sceSblFwLoaderLoad(1, g_compatMainBase + SCE_COMPAT_PCBC_OFFSET,
				   SCE_COMPAT_PCBC_MAX_SIZE, &fwOutSize);
		sceSblFwLoaderClose();
	}

	ret = scePowerSetCompatClockFrequency(333);
	if (ret < 0)
		goto done;

	ret = SceGrabForDriver_072B8D93(1);
	if (ret < 0)
		goto done;

	ret = compatSmInit(0);
	if (ret < 0)
		goto done;

	/* Configure 4 x 16 MiB Grab bus windows and copy embedded flash0 + DATA.PSP */
	if (sceKernelVAtoPA(g_compatMainBase, &pa) >= 0) {
		size_t flash0Size = (size_t)(g_compatFlash0End - g_compatFlash0Start);
		size_t appSize = (size_t)(g_compatLightPrxEnd - g_compatLightPrxStart);
		uint32_t *appSizeSlot = (uint32_t *)(void *)(g_compatMainBase +
							     SCE_COMPAT_APP_SIZE_OFFSET);

		SceGrabForDriver_E9C25A28(0, pa | 1U);
		SceGrabForDriver_E9C25A28(1, (pa + 0x01000000U) | 1U);
		SceGrabForDriver_E9C25A28(2, (pa + 0x02000000U) | 1U);
		SceGrabForDriver_E9C25A28(3, (pa + 0x03000000U) | 1U);

		if (flash0Size > 0U) {
			memcpy(g_compatMainBase + SCE_COMPAT_FLASH0_OFFSET,
			       g_compatFlash0Start, flash0Size);
		}
		*appSizeSlot = (uint32_t)appSize;
		if (appSize > 0U) {
			memcpy(g_compatMainBase + SCE_COMPAT_APP_DATA_OFFSET,
			       g_compatLightPrxStart, appSize);
		}
	}

	/* Register ePSP mailbox IRQ handlers (skipping 0x41 and 0x4E; IRQ 0x40 disabled) */
	for (i = 0; i < SCE_COMPAT_IRQ_COUNT; i++) {
		uint32_t irq = g_compatIrqTable[i].irq;
		if (irq == SCE_COMPAT_IRQ_SKIP_1 || irq == SCE_COMPAT_IRQ_SKIP_14)
			continue;

		intrOpt.size = sizeof(intrOpt);
		intrOpt.num = 0;
		intrOpt.opt = NULL;
		intrOpt.flags = 1;
		intrOpt.sensitivity = 3;

		sceKernelRegisterIntrHandler((int)irq, g_compatIrqTable[i].name, 0,
					     compatIrqHandler, NULL,
					     (int)g_compatIrqTable[i].priority,
					     1, &intrOpt);
		if (i == 0U)
			ret = sceKernelDisableIntr((int)irq);
		else
			ret = sceKernelEnableIntr((int)irq);

		if (ret < 0)
			goto done;
	}

	/* Release ePSP Allegrex MIPS core from reset */
	ret = SceGrabForDriver_379130B2();
	if (ret != 0)
		goto done;

	/* Configure LCDDMA blitter to target Vita's 480x272 framebuffer */
	ret = sceKernelVAtoPA(g_fbBase, &pa);
	if (ret < 0)
		goto done;

	g_lcdDmaBase->intrMask = 0x00FF0000U;
	g_lcdDmaBase->intrStatus = 0U;
	compatDmbSy();

	if ((g_lcdDmaBase->dmaControl & 0x01000000U) == 0U &&
	    (g_lcdDmaBase->busyStatus & 0x3U) == 0U) {
		g_lcdDmaBase->width = SCE_COMPAT_DISPLAY_WIDTH;
		g_lcdDmaBase->srcOffsetX = 0U;
		g_lcdDmaBase->height = SCE_COMPAT_DISPLAY_HEIGHT;
		g_lcdDmaBase->srcOffsetY = 0U;
		g_lcdDmaBase->fbPaddr = pa;
		g_lcdDmaBase->dstOffsetX = 0U;
		g_lcdDmaBase->dstOffsetY = 0U;
		g_lcdDmaBase->fbPitchBytes = SCE_COMPAT_DISPLAY_STRIDE;
		g_lcdDmaBase->pixelFormat = 2U;
		g_lcdDmaBase->enable = 1U;
		g_lcdDmaBase->dmaControl = 0x01000000U;
		g_lcdDmaBase->kick = 1U;
		compatDmbSy();
	}

	/* Handshake with ePSP boot code at +0x2178000 (1 -> smStart -> 2 -> wait 3 -> 0) */
	handshake = (volatile uint32_t *)(void *)(g_compatMainBase + SCE_COMPAT_HANDSHAKE_OFFSET);
	while (*handshake != 1U)
		sceKernelDelayThread(100U);

	compatSmStart();

	/*
	 * Acknowledge pending ePSP->ARM mailbox slots (0x80..0xF4).
	 * Note: Sony's original 1.00 binary iterated 32 entries skipping 0x41/0x4E
	 * (clearing 30 sequential mailbox ack registers); we clear all 30 slots
	 * cleanly without reading past the 16-entry IRQ table.
	 */
	{
		uint32_t ackIdx = 0U;
		for (i = 0U; i < SCE_COMPAT_IRQ_COUNT; i++) {
			uint32_t irq = g_compatIrqTable[i].irq;
			if (irq != SCE_COMPAT_IRQ_SKIP_1 && irq != SCE_COMPAT_IRQ_SKIP_14)
				g_mailboxBase->ack[ackIdx++] = 0xFFFFFFFFU;
		}
		while (ackIdx < 30U)
			g_mailboxBase->ack[ackIdx++] = 0xFFFFFFFFU;
	}

	*handshake = 2U;
	while (*handshake != 3U)
		sceKernelDelayThread(100U);
	*handshake = 0U;

	/* Forward Vita controller state to ePSP shared SRAM until SELECT is pressed */
	for (;;) {
		uint32_t seq;
		uint16_t analogXY;

		sceCtrlPeekBufferPositive(0, &ctrl, 1);

		seq = g_sharedSramBase->seqBegin + 1U;
		g_sharedSramBase->seqBegin = seq;
		g_sharedSramBase->timeStampLo = (uint32_t)ctrl.timeStamp;
		g_sharedSramBase->buttons = ctrl.buttons;
		analogXY = (uint16_t)(((uint16_t)ctrl.ly << 8) | (uint16_t)ctrl.lx);
		g_sharedSramBase->analogXY = analogXY;
		g_sharedSramBase->seqEnd = seq;
		SceCpuForDriver_E813EBB2();

		if ((ctrl.buttons & SCE_CTRL_SELECT) != 0U)
			break;

		sceDisplayWaitVblankStart();
	}

	SceGrabForDriver_F13C63DD();
	ret = scePowerSetCompatClockFrequency(0);

done:
	g_compatMainResult = ret;
	g_compatMainDone = 1;
	return 0;
}

int module_start(SceSize arglen, const void *argp)
{
	SceDisplayFrameBuf fb;
	SceUID fbUid;
	SceUID mainThid;
	SceUID menuThid;

	(void)arglen;
	(void)argp;

	fbUid = sceKernelAllocMemBlockForKernel("sceCompatFrameBuffer",
						SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW_CONTIG,
						SCE_COMPAT_FB_SIZE, NULL);
	if (fbUid < 0)
		return SCE_KERNEL_START_NO_RESIDENT;

	if (sceKernelGetMemBlockBase(fbUid, &g_fbBase) != 0)
		return SCE_KERNEL_START_NO_RESIDENT;

	fb.size = 24U;
	fb.base = g_fbBase;
	fb.pitch = SCE_COMPAT_DISPLAY_PITCH;
	fb.pixelformat = 0U;
	fb.width = SCE_COMPAT_DISPLAY_WIDTH;
	fb.height = SCE_COMPAT_DISPLAY_HEIGHT;
	fb.reserved = 0U;
	sceDisplaySetFrameBuf(&fb, 1);

	mainThid = sceKernelCreateThread("CompatMain", compatMainThread, 96, 0x2000U,
					 0U, 0x10000, NULL);
	if (mainThid <= 0 || sceKernelStartThread(mainThid, 0U, NULL) != 0)
		return SCE_KERNEL_START_NO_RESIDENT;

	menuThid = sceKernelCreateThread("CompatMenu", compatMenuThread, 96, 0x2000U,
					 0U, 0x10000, NULL);
	if (menuThid <= 0 || sceKernelStartThread(menuThid, 0U, NULL) != 0)
		return SCE_KERNEL_START_NO_RESIDENT;

	return SCE_KERNEL_START_SUCCESS;
}
