/* SceDsi: the two MIPI DSI transmitters, head 0 for the built-in panel and
 * head 1 for HDMI. Private helper and context names are ours.
 */
#include "lowio_internal.h"
#include <intrmgr/intrmgr.h>
#include <sysmem/sysmem.h>
#include <sysmem/sysclib.h>
#include "dsi_regs.h"
#include <sysmem/sysevent.h>
#include <lowio/pervasive.h>

#define DSI_ERROR_HEAD		((int)0x803f0600)
#define DSI_ERROR_VIC		((int)0x803f0601)
#define DSI_ERROR_PARAM		((int)0x803f0602)
#define DSI_ERROR_DISABLED	((int)0x803f0603)

#define DSI_INTR_HEAD0		0xd5
#define DSI_INTR_HEAD1		0xd2

/* MIPI DSI data types; head 1 sends interlaced video on virtual channel 2, the
 * second field's vertical sync on channel 3. */
#define DSI_VSYNC_START			0x01
#define DSI_VSYNC_END			0x11
#define DSI_HSYNC_START			0x21
#define DSI_HSYNC_END			0x31
#define DSI_GENERIC_SHORT_WRITE_0	0x03
#define DSI_GENERIC_SHORT_WRITE_1	0x13
#define DSI_GENERIC_SHORT_WRITE_2	0x23
#define DSI_GENERIC_READ_0		0x04
#define DSI_GENERIC_READ_1		0x14
#define DSI_DCS_SHORT_WRITE_0		0x05
#define DSI_DCS_SHORT_WRITE_1		0x15
#define DSI_DCS_READ			0x06
#define DSI_SET_MAX_RETURN_SIZE		0x37
#define DSI_BLANKING			0x19
#define DSI_PIXELS_24			0x3e
#define DSI_PIXELS_30			0x29
#define DSI_CHANNEL(n)			((n) << 6)

/* DSI_CONTROL (0x40c) configuration words via DSI_CONFW (addr 0x03). */
#define DSI_CONTROL_COMMAND(lanes) \
	(SCE_DSI_CONTROL_PR_TO_EN | SCE_DSI_CONTROL_TA_TO_EN | \
	 SCE_DSI_CONTROL_LPRX_TO_EN | SCE_DSI_CONTROL_HSTX_TO_EN | \
	 SCE_DSI_CONTROL_HS_CLOCK_CONTINUOUS | SCE_DSI_CONTROL_NOL(lanes) | \
	 SCE_DSI_CONTROL_EOT_DISABLE)

#define DSI_SETUP_PANEL \
	SCE_DSI_PROGRAM_CFG_SET(SCE_DSI_CFG_CONTROL, \
		SCE_DSI_CONTROL_TX_HS | SCE_DSI_CONTROL_NOL(2))
#define DSI_SETUP_HDMI \
	SCE_DSI_PROGRAM_CFG_SET(SCE_DSI_CFG_CONTROL, \
		SCE_DSI_CONTROL_TX_HS | SCE_DSI_CONTROL_HS_CLOCK_CONTINUOUS | \
		SCE_DSI_CONTROL_NOL(2))
#define DSI_SETUP_HDMI_3LANE \
	SCE_DSI_PROGRAM_CFG_SET(SCE_DSI_CFG_CONTROL, \
		SCE_DSI_CONTROL_TX_HS | SCE_DSI_CONTROL_HS_CLOCK_CONTINUOUS | \
		SCE_DSI_CONTROL_NOL(3))
#define DSI_SETUP_COMMAND \
	SCE_DSI_PROGRAM_CFG_WRITE(SCE_DSI_CFG_CONTROL, DSI_CONTROL_COMMAND(2))
#define DSI_SETUP_COMMAND_3LANE \
	SCE_DSI_PROGRAM_CFG_WRITE(SCE_DSI_CFG_CONTROL, DSI_CONTROL_COMMAND(3))

typedef struct DsiContext {
	volatile SceDsiRegisters *registers;
	uint8_t continuousClock;
	uint8_t pixelSize;		/* 24 or 30 bits */
	uint8_t lanes;
	uint8_t output;			/* SceDsiForDriver_F2921E29: head 0 1 = LCD */
	uint32_t gapBeforeVic;
	uint32_t vic;
	const struct DsiVicMode *mode;
	int enabled;
	uint32_t framePixels;		/* hTotal * vTotal */
	uint32_t targetFramePixels;	/* framePixels scaled by SceDsiForDriver_8610B795 */
	uint64_t outputPixels;
	uint64_t targetPixels;
	uint32_t gapBeforeLock[2];
	SceKernelSpinlock lock;
	SceUID uid;
	int intrCode;
	uint32_t subIntrMask;
} DsiContext;

_Static_assert(sizeof(DsiContext) == 0x48, "DSI context layout");
static DsiContext s_dsi[2];

/* The mode and PHY tables, after the contexts: Sony's .bss holds s_dsi first. */
#include "dsi_data.h"

static int DsiSysEvent(int resume, int eventId, void *args, void *opt);
int SceDsiForDriver_F2921E29(unsigned head, unsigned output);
int sceDsiSetDisplayMode(unsigned head, unsigned lanes, unsigned pixelSize);

/* our name: interrupt option callback */
static int DsiIntrPending(int intrCode, int subIntr)
{
	DsiContext *ctx = intrCode == DSI_INTR_HEAD1 ? &s_dsi[1] : &s_dsi[0];

	return ctx->registers->interruptStatus >> (subIntr + 1) & 1;
}

/* our name: interrupt option callback */
static int DsiSetSubIntrHandler(int intrCode, int subIntr, void *handler)
{
	DsiContext *ctx = intrCode == DSI_INTR_HEAD1 ? &s_dsi[1] : &s_dsi[0];
	uint32_t intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	uint32_t mask;

	mask = (ctx->subIntrMask & ~(1U << subIntr)) | ((handler != NULL) << subIntr);
	ctx->subIntrMask = mask;
	if (ctx->enabled) {
		ctx->registers->interruptEnable = mask;
		(void)ctx->registers->interruptEnable;
		LowioDmb();
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* our name: interrupt option callback */
static int DsiSuspendSubIntr(int intrCode, int subIntr, uint32_t *enabled)
{
	DsiContext *ctx = intrCode == DSI_INTR_HEAD1 ? &s_dsi[1] : &s_dsi[0];
	uint32_t intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	uint32_t mask = ctx->subIntrMask;

	if (enabled != NULL)
		*enabled = (mask >> subIntr) & 1;
	mask &= ~(1U << subIntr);
	ctx->subIntrMask = mask;
	if (ctx->enabled) {
		ctx->registers->interruptEnable = mask;
		(void)ctx->registers->interruptEnable;
		LowioDmb();
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* Hand a command program to the transmitter and wait until it has run. */
static inline __attribute__((always_inline)) void DsiRunCommand(
	volatile SceDsiRegisters *regs, const uint32_t *program, unsigned count)
{
	regs->commandMode = 1;
	while (!(regs->status & SCE_DSI_STATUS_READY))
		;
	regs->dsiReset = SCE_DSI_RESET_BEFORE_COMMAND;
	(void)regs->dsiReset;
	LowioDsb();
	while (count--)
		regs->commandProgram = *program++;
	regs->dsiIntClear = regs->dsiInt;
	while (regs->dsiInt & SCE_DSI_INT_COMMAND_BUSY)
		;
	regs->commandMode = 0;
	while (!(regs->dsiInt & SCE_DSI_INT_COMMAND_BUSY))
		;
}

/* our name: sends one short packet to the panel */
static int DsiShortWrite(unsigned head, uint32_t packet)
{
	DsiContext *ctx;
	volatile SceDsiRegisters *regs;
	uint32_t program[63];
	uint32_t intr;

	if (head > 1)
		return DSI_ERROR_HEAD;
	ctx = &s_dsi[head];
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (!ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return DSI_ERROR_DISABLED;
	}
	regs = s_dsi[head].registers;
	program[0] = SCE_DSI_PROGRAM_CFG_WRITE(SCE_DSI_CFG_ACKERR_INTENA, 0x00bf7f);
	program[1] = SCE_DSI_PROGRAM_CFG_WRITE(SCE_DSI_CFG_RXERR_INTENA, 0x1affff);
	program[2] = SCE_DSI_PROGRAM_CFG_WRITE(SCE_DSI_CFG_ERR_INTENA, 0x0001ff);
	program[3] = SCE_DSI_PROGRAM_CFG_WRITE(SCE_DSI_CFG_INT_ENA, 0x043f0f);
	program[4] = ctx->lanes == 3 ? DSI_SETUP_COMMAND_3LANE : DSI_SETUP_COMMAND;
	program[5] = SCE_DSI_PROGRAM_SHORT(packet);
	program[6] = SCE_DSI_PROGRAM_LP_CMD(0, SCE_DSI_LP_BTA);
	program[7] = SCE_DSI_PROGRAM_END;
	DsiRunCommand(regs, program, 8);
	regs->dsiIntClear = SCE_DSI_INT_COMMAND_DONE;
	while (regs->dsiInt & SCE_DSI_INT_COMMAND_DONE)
		;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* our name: sends a read request and collects up to 32 response bytes */
static int DsiRead(unsigned head, uint32_t packet, uint8_t *data, int size)
{
	DsiContext *ctx;
	volatile SceDsiRegisters *regs;
	uint32_t program[63];
	uint32_t intr, word;
	int i;

	if (head > 1)
		return DSI_ERROR_HEAD;
	if ((unsigned)size > 32)
		return DSI_ERROR_PARAM;
	ctx = &s_dsi[head];
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (!ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return DSI_ERROR_DISABLED;
	}
	regs = s_dsi[head].registers;
	program[0] = ctx->lanes == 3 ? DSI_SETUP_COMMAND_3LANE : DSI_SETUP_COMMAND;
	program[1] = SCE_DSI_PROGRAM_SHORT(size << 8 | DSI_SET_MAX_RETURN_SIZE);
	program[2] = SCE_DSI_PROGRAM_SHORT(packet);
	program[3] = SCE_DSI_PROGRAM_END;
	DsiRunCommand(regs, program, 4);
	if (size > 0 && !(regs->status & SCE_DSI_STATUS_RX_EMPTY)) {
		i = 0;
		do {
			word = regs->rxFifo;
			data[i] = word;
			data[i + 1] = word >> 8;
			data[i + 2] = word >> 16;
			data[i + 3] = word >> 24;
			i += 4;
		} while (i < size && !(regs->status & SCE_DSI_STATUS_RX_EMPTY));
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* our name: acknowledges the pending interrupts and returns them */
static inline __attribute__((always_inline)) uint32_t DsiAckIntr(volatile SceDsiRegisters *regs)
{
	uint32_t status = regs->interruptStatus;

	regs->interruptStatus = status;
	LowioDmb();
	(void)regs->interruptStatus;
	LowioDsb();
	return status;
}

/* our name: paces HDMI frames to the target rate, one line at a time */
static int DsiIntrHandler(int intrCode, void *arg)
{
	DsiContext *ctx = arg;
	volatile SceDsiRegisters *regs = ctx->registers;
	const DsiVicMode *mode;
	uint64_t target, output;
	uint32_t intr, status, mask;
	unsigned i;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (!ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return -2;
	}
	status = DsiAckIntr(regs);
	if (status & 2) {
		mode = ctx->mode;
		target = ctx->targetPixels + ctx->targetFramePixels;
		ctx->targetPixels = target;
		output = ctx->outputPixels + ctx->framePixels;
		ctx->outputPixels = output;
		if (!mode->interlaced) {
			if (target - output >= mode->hTotal) {
				ctx->outputPixels = output + mode->hTotal;
				regs->vTotal = mode->vTotal + 1;
			} else {
				regs->vTotal = mode->vTotal;
			}
		}
	}
	LowioDmb();
	mask = ctx->subIntrMask;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	for (i = 0; i < 5; i++) {
		if ((status & (1U << i)) && (mask & (1U << i)))
			sceKernelCallSubIntrHandler(intrCode, i, (void *)i);
	}
	return -1;
}

/* our name: interrupt option callback */
static int DsiDisableSubIntr(int intrCode, int subIntr)
{
	DsiContext *ctx = intrCode == DSI_INTR_HEAD1 ? &s_dsi[1] : &s_dsi[0];
	uint32_t intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	uint32_t mask;

	mask = ctx->subIntrMask & ~(1U << subIntr);
	ctx->subIntrMask = mask;
	if (ctx->enabled) {
		ctx->registers->interruptEnable = mask;
		(void)ctx->registers->interruptEnable;
		LowioDmb();
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* our name: interrupt option callback */
static int DsiEnableSubIntr(int intrCode, int subIntr)
{
	DsiContext *ctx = intrCode == DSI_INTR_HEAD1 ? &s_dsi[1] : &s_dsi[0];
	uint32_t intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	uint32_t mask;

	mask = ctx->subIntrMask | 1U << subIntr;
	ctx->subIntrMask = mask;
	if (ctx->enabled) {
		ctx->registers->interruptEnable = mask;
		(void)ctx->registers->interruptEnable;
		LowioDmb();
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* SDK callback typedefs have an extra pointer indirection; retain the raw ABI. */
static const struct {
	uint32_t size;
	void *callbacks[9];
} s_dsiIntrHandlers = {
	0x28,
	{
		NULL,
		NULL,
		NULL,
		DsiDisableSubIntr,
		DsiEnableSubIntr,
		DsiDisableSubIntr,
		DsiSuspendSubIntr,
		DsiSetSubIntrHandler,
		DsiIntrPending,
	},
};

static const SceKernelIntrRegisterOpt s_dsiIntrOpt = {
	0x14,
	5,
	(void *)&s_dsiIntrHandlers,
	0,
	0,
};

static inline __attribute__((always_inline)) const DsiVicMode *DsiFindVic(unsigned vic)
{
	unsigned i;

	for (i = 0; i < 15; i++) {
		if (s_dsiVicTable[i].vic == vic)
			return s_dsiVicTable[i].mode;
	}
	return NULL;
}

static inline __attribute__((always_inline)) void DsiSetVic(unsigned head, unsigned vic)
{
	const DsiVicMode *mode = DsiFindVic(vic);

	if (mode != NULL) {
		s_dsi[head].vic = vic;
		s_dsi[head].mode = mode;
	}
}

/* our name */
static __attribute__((noinline)) int DsiInit(void)
{
	unsigned i;
	int ret;
	uint32_t revision;

	memset(s_dsi, 0, sizeof(s_dsi));
	for (i = 0; i < 2; i++) {
		SceKernelAllocMemBlockKernelOpt opt = {
			.size = sizeof(opt),
			.attr = 2,
		};
		void *base;
		if (i == 0) {
			opt.paddr = DSI_REG_BASE(0);
			ret = sceKernelAllocMemBlockForKernel("SceDsi0Reg", 0x20100806, 0x1000, &opt);
		} else {
			opt.paddr = DSI_REG_BASE(1);
			ret = sceKernelAllocMemBlockForKernel("SceDsi1Reg", 0x20100806, 0x1000, &opt);
		}
		if (ret < 0)
			return ret;
		s_dsi[i].uid = ret;
		sceKernelGetMemBlockBase(ret, &base);
		s_dsi[i].registers = base;
	}
	s_dsi[0].intrCode = DSI_INTR_HEAD0;
	s_dsi[1].intrCode = DSI_INTR_HEAD1;
	sceKernelRegisterIntrHandler(DSI_INTR_HEAD0, "SceDsi0", 0, DsiIntrHandler,
		&s_dsi[0], 0xa0, 0xf, &s_dsiIntrOpt);
	sceKernelRegisterIntrHandler(DSI_INTR_HEAD1, "SceDsi1", 0, DsiIntrHandler,
		&s_dsi[1], 0xa0, 0xf, &s_dsiIntrOpt);
	sceKernelRegisterSysEventHandler("SceDsi", DsiSysEvent, NULL);
	s_dsi[0].continuousClock = 0;
	s_dsi[1].continuousClock = 1;
	revision = ScePervasiveForDriver_714EEFB7();
	s_dsiPhyOledCurrent = (revision & 0x1ff00) <= 0xff ? s_dsiPhyOledEs : s_dsiPhyOled;
	s_dsi[0].output = 0;
	s_dsiVicTable[0].mode = &s_dsiModeOled60;
	s_dsiVicTable[1].mode = &s_dsiModeOled50;
	s_dsiVicTable[2].mode = &s_dsiModeOled48;
	sceDsiSetDisplayMode(0, 2, 24);
	sceDsiSetDisplayMode(1, 3, 24);
	SceDsiForDriver_F2921E29(1, 2);
	DsiSetVic(0, 0);
	DsiSetVic(1, 0x8300);
	return 0;
}

int LowioDsiInit(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (DsiInit() < 0)
		return 2;
	return 0;
}

int SceDsiForDriver_F2921E29(unsigned head, unsigned output)
{
	if (head > 1)
		return DSI_ERROR_HEAD;
	s_dsi[head].output = output;
	if (head == 0 && output == 0) {
		s_dsi[0].continuousClock = 0;
		s_dsiVicTable[0].mode = &s_dsiModeOled60;
		s_dsiVicTable[1].mode = &s_dsiModeOled50;
		s_dsiVicTable[2].mode = &s_dsiModeOled48;
	} else if (head == 0 && output == 1) {
		s_dsi[0].continuousClock = 0;
		s_dsiVicTable[0].mode = &s_dsiModeLcd60;
		s_dsiVicTable[1].mode = NULL;
		s_dsiVicTable[2].mode = NULL;
	} else if (head == 1 && output == 1) {
		s_dsi[1].continuousClock = 0;
		s_dsiVicTable[0].mode = NULL;
		s_dsiVicTable[1].mode = NULL;
		s_dsiVicTable[2].mode = NULL;
	}
	return 0;
}

int sceDsiSetDisplayMode(unsigned head, unsigned lanes, unsigned pixelSize)
{
	if (head > 1)
		return DSI_ERROR_HEAD;
	if (head == 0) {
		if (pixelSize != 24 || lanes != 2)
			return DSI_ERROR_PARAM;
	} else if (head == 1) {
		if ((pixelSize != 24 && pixelSize != 30) || lanes - 2 > 1)
			return DSI_ERROR_PARAM;
	}
	s_dsi[head].pixelSize = pixelSize;
	s_dsi[head].lanes = lanes;
	return 0;
}

int SceDsiForDriver_B3A70C05(unsigned vic, SceUInt32 *width, SceUInt32 *height)
{
	const DsiVicMode *mode = DsiFindVic(vic);
	int w;

	if (mode == NULL)
		return DSI_ERROR_VIC;
	if (width != NULL) {
		w = mode->hTotal - (mode->hFrontPorch + mode->hBackPorch) - mode->hSyncWidth;
		if (mode->flags & DSI_MODE_NARROW)
			w -= 2;
		*width = w;
	}
	if (height == NULL)
		return 0;
	if (mode->interlaced == 1)
		*height = mode->vTotal + 1 -
			2 * (mode->vSyncWidth + mode->vFrontPorch + mode->vBackPorch);
	else
		*height = mode->vTotal - (mode->vBackPorch + mode->vSyncWidth) -
			mode->vFrontPorch;
	return 0;
}

int SceDsiForDriver_97BFEA76(unsigned head, unsigned vic)
{
	const DsiVicMode *mode;

	if (head > 1)
		return DSI_ERROR_HEAD;
	mode = DsiFindVic(vic);
	if (mode == NULL)
		return DSI_ERROR_VIC;
	s_dsi[head].vic = vic;
	s_dsi[head].mode = mode;
	return 0;
}

int SceDsiForDriver_4DF9E924(unsigned head)
{
	const DsiVicMode *mode;

	if (head > 1)
		return DSI_ERROR_HEAD;
	mode = s_dsi[head].mode;
	if (mode == NULL)
		return DSI_ERROR_VIC;
	return s_dsi[head].pixelSize == 24 ? mode->pixelClock24 : mode->pixelClock30;
}

int SceDsiForDriver_8610B795(unsigned head, uint32_t numerator, uint32_t denominator)
{
	if (head > 1)
		return DSI_ERROR_HEAD;
	s_dsi[head].targetFramePixels =
		__aeabi_uidiv(numerator * s_dsi[head].framePixels, denominator);
	return 0;
}

/* The pixel stream packet for one line, by pixel size. */
static uint32_t *DsiEmitPixels(uint32_t *p,
	unsigned width, unsigned pixelSize, uint32_t channel)
{
	if (pixelSize == 24)
		*p++ = SCE_DSI_PROGRAM_LONG(DSI_PIXELS_24 | channel, width * 3);
	else
		*p++ = SCE_DSI_PROGRAM_LONG(DSI_PIXELS_30 | channel, width * 30 / 8);
	return p;
}

/* A horizontal blanking period: a blanking packet when the mode sends one
 * (bytes has bit 31 set), otherwise a wait for the given event. */
static inline __attribute__((always_inline)) uint32_t *DsiEmitBlank(uint32_t *p,
	uint32_t bytes, uint32_t events, uint32_t channel)
{
	if (bytes != 0)
		*p++ = SCE_DSI_PROGRAM_LONG(DSI_BLANKING | channel, bytes);
	else
		*p++ = SCE_DSI_PROGRAM_WAIT(events);
	return p;
}

/* Head 0: the panel's video program. */
static inline __attribute__((always_inline)) unsigned DsiPanelProgram(
	uint32_t *program, const DsiContext *ctx, const DsiVicMode *mode)
{
	uint32_t blank, width;

	width = mode->hTotal - (mode->hFrontPorch + mode->hSyncWidth);
	blank = ctx->output == 0 ? SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0xb40) :
		SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0xb78);
	program[0] = SCE_DSI_PROGRAM_REPEAT(7, 0xffff);
	program[1] = DSI_SETUP_PANEL;
	program[2] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC);
	program[3] = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_START);
	program[4] = blank;
	program[5] = SCE_DSI_PROGRAM_REPEAT(2, mode->vSyncWidth + mode->vBackPorch - 2);
	program[6] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[7] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[8] = blank;
	program[9] = SCE_DSI_PROGRAM_REPEAT(3, mode->vTotal - 1 - mode->vSyncWidth -
		mode->vBackPorch - mode->vFrontPorch);
	program[10] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[11] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[12] = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, mode->hBackPorch * 3 - 10);
	program[13] = SCE_DSI_PROGRAM_LONG(DSI_PIXELS_24, (width - mode->hBackPorch) * 3);
	program[14] = SCE_DSI_PROGRAM_REPEAT(2, mode->vFrontPorch - 1);
	program[15] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[16] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[17] = blank;
	program[18] = SCE_DSI_PROGRAM_END;
	return 19;
}

/* Head 1, output 1: a fixed-blanking program. */
static unsigned DsiFixedProgram(
	uint32_t *program, const DsiContext *ctx, const DsiVicMode *mode)
{
	uint32_t width, pixels;

	width = mode->hTotal - (mode->hBackPorch + mode->hSyncWidth) - mode->hFrontPorch;
	if (mode->flags & DSI_MODE_NARROW)
		width -= 2;
	pixels = SCE_DSI_PROGRAM_LONG(DSI_PIXELS_24, width * 3);
	program[0] = SCE_DSI_PROGRAM_REPEAT(14, 0xffff);
	program[1] = ctx->lanes == 3 ? DSI_SETUP_HDMI_3LANE : DSI_SETUP_HDMI;
	program[2] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC);
	program[3] = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_START);
	program[4] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[5] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[6] = SCE_DSI_PROGRAM_REPEAT(1, mode->vBackPorch + mode->vSyncWidth - 3);
	program[7] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[8] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[9] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[10] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[11] = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0x56);
	program[12] = pixels;
	program[13] = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0x150);
	program[14] = SCE_DSI_PROGRAM_REPEAT(3, mode->vTotal - 2 - mode->vSyncWidth -
		mode->vBackPorch - mode->vFrontPorch);
	program[15] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[16] = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0x56);
	program[17] = pixels;
	program[18] = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0x150);
	program[19] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[20] = SCE_DSI_PROGRAM_REPEAT(1, mode->vFrontPorch - 2);
	program[21] = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	program[22] = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	program[23] = SCE_DSI_PROGRAM_END;
	return 24;
}

/* Head 1: a progressive HDMI video program; returns the end of the program. */
static uint32_t *DsiProgressiveProgram(
	uint32_t *program, const DsiContext *ctx, const DsiVicMode *mode)
{
	uint32_t *p = program;
	uint32_t hfp, hsa, hbp, width, lines;
	unsigned pixelSize = ctx->pixelSize;

	width = mode->hTotal - (mode->hBackPorch + mode->hFrontPorch) - mode->hSyncWidth;
	lines = mode->vTotal - (mode->vFrontPorch + mode->vBackPorch) - mode->vSyncWidth;
	hfp = 0;
	if (mode->flags & DSI_MODE_HFP_BLANKING)
		hfp = ((mode->hFrontPorch * pixelSize >> 3) - 12) | 0x80000000;
	hsa = 0;
	if (mode->flags & DSI_MODE_HSA_BLANKING)
		hsa = ((mode->hSyncWidth * pixelSize >> 3) - 10) | 0x80000000;
	hbp = 0;
	if (mode->flags & DSI_MODE_HBP_BLANKING)
		hbp = ((mode->hBackPorch * pixelSize >> 3) - 10) | 0x80000000;

	*p++ = hfp ? SCE_DSI_PROGRAM_REPEAT(0x17, 0xffff) : SCE_DSI_PROGRAM_REPEAT(0xd, 0xffff);
	*p++ = ctx->lanes == 3 ? DSI_SETUP_HDMI_3LANE : DSI_SETUP_HDMI;
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_START);
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vSyncWidth - 2);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC_END);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_END);
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vBackPorch - 2);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
	if (!hfp) {
		*p++ = SCE_DSI_PROGRAM_REPEAT(5, lines - 1);
		*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
		p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
		p = DsiEmitBlank(p, hbp, SCE_DSI_WAIT_ACTIVE_END, 0);
		p = DsiEmitPixels(p, width, pixelSize, 0);
		*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vFrontPorch - 1);
		*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
		p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
	} else {
		*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
		p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
		p = DsiEmitBlank(p, hbp, SCE_DSI_WAIT_ACTIVE_END, 0);
		p = DsiEmitPixels(p, width, pixelSize, 0);
		*p++ = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, hfp);
		*p++ = SCE_DSI_PROGRAM_REPEAT(5, lines - 2);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
		p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
		p = DsiEmitBlank(p, hbp, SCE_DSI_WAIT_ACTIVE_END, 0);
		p = DsiEmitPixels(p, width, pixelSize, 0);
		*p++ = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, hfp);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
		p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
		*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vFrontPorch - 2);
		*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START);
		p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, 0);
		*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END);
	}
	*p++ = SCE_DSI_PROGRAM_END;
	return p;
}

/* Head 1: an interlaced HDMI video program, both fields; returns its end. */
static uint32_t *DsiInterlacedProgram(
	uint32_t *program, const DsiContext *ctx, const DsiVicMode *mode)
{
	uint32_t *p = program;
	uint32_t hsa, hbp, width, lines;
	unsigned pixelSize = ctx->pixelSize;

	lines = mode->vTotal + 1 - 2 * (mode->vSyncWidth + mode->vFrontPorch +
		mode->vBackPorch);
	lines >>= 1;
	width = mode->hTotal - (mode->hSyncWidth + mode->hBackPorch) - mode->hFrontPorch;
	hsa = 0;
	if (mode->flags & DSI_MODE_HSA_BLANKING)
		hsa = ((mode->hSyncWidth * pixelSize >> 3) - 10) | 0x80000000;
	hbp = 0;
	if (mode->flags & DSI_MODE_HBP_BLANKING)
		hbp = ((mode->hBackPorch * pixelSize >> 3) - 10) | 0x80000000;

	*p++ = SCE_DSI_PROGRAM_REPEAT(0x15, 0xffff);
	*p++ = ctx->lanes == 3 ? DSI_SETUP_HDMI_3LANE : DSI_SETUP_HDMI;
	/* first field */
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_SECOND_FIELD | SCE_DSI_WAIT_VSYNC |
		SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vSyncWidth - 2);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC_END);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_END | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vBackPorch - 3);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_REPEAT(5, lines - 1);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hbp, SCE_DSI_WAIT_ACTIVE_END, DSI_CHANNEL(2));
	p = DsiEmitPixels(p, width, pixelSize, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vFrontPorch);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	/* second field */
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_START | DSI_CHANNEL(3));
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vSyncWidth - 1);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_VSYNC_END);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_VSYNC_END | DSI_CHANNEL(3));
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vBackPorch - 2);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_REPEAT(5, lines - 1);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hbp, SCE_DSI_WAIT_ACTIVE_END, DSI_CHANNEL(2));
	p = DsiEmitPixels(p, width, pixelSize, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_REPEAT(3, mode->vFrontPorch - 1);
	*p++ = SCE_DSI_PROGRAM_WAIT(SCE_DSI_WAIT_HSYNC);
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_START | DSI_CHANNEL(2));
	p = DsiEmitBlank(p, hsa, SCE_DSI_WAIT_HSYNC_END, DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_SHORT(DSI_HSYNC_END | DSI_CHANNEL(2));
	*p++ = SCE_DSI_PROGRAM_END;
	return p;
}

/* Lane setting for later SoC revisions (revision bits 8..16 nonzero). */
static inline void DsiSetLaneConfig(volatile SceDsiRegisters *regs,
	const DsiContext *ctx)
{
	regs->laneConfig[0] = (regs->laneConfig[0] & ~3U) | 2;
	regs->laneConfig[1] = (regs->laneConfig[1] & ~3U) | 2;
	regs->laneConfig[2] = (regs->laneConfig[2] & ~3U) | 2;
	if (ctx->lanes == 3)
		regs->laneConfig[3] = (regs->laneConfig[3] & ~3U) | 2;
}

static int DsiBuildHdmiProgram(uint32_t *program, const DsiContext *ctx,
	const DsiVicMode *mode)
{
	if (ctx->output == 1)
		return DsiFixedProgram(program, ctx, mode);
	if (mode->interlaced)
		return DsiInterlacedProgram(program, &s_dsi[1], mode) - program;
	return DsiProgressiveProgram(program, &s_dsi[1], mode) - program;
}

int sceDsiStartMaster(unsigned head)
{
	DsiContext *ctx;
	volatile SceDsiRegisters *regs;
	const DsiVicMode *mode;
	const DsiPhyTiming *phy;
	uint32_t program[63];
	uint32_t intr;
	int count, i;

	if (head > 1)
		return DSI_ERROR_HEAD;
	ctx = &s_dsi[head];
	ScePervasiveForDriver_350BF570(head);
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return 0;
	}
	regs = s_dsi[head].registers;
	mode = ctx->mode;
	regs->interruptEnable = 0;
	regs->dsiStart = 1;
	if (((uint32_t)ScePervasiveForDriver_714EEFB7() & 0x1ff00) > 0xff)
		DsiSetLaneConfig(regs, ctx);
	regs->lanePower[0] = 0x200;
	regs->lanePower[1] = 0x200;
	regs->lanePower[2] = 0x200;
	if (ctx->lanes == 3)
		regs->lanePower[3] = 0x200;
	phy = ctx->pixelSize == 24 ? mode->phy24 : mode->phy30;
	if (phy != NULL) {
		for (i = 0; i < 9; i++)
			regs->phyTiming[i] = phy->timing[i];
		regs->btaControl = phy->timing[1] | phy->timing[1] << 16;
	}
	if (head == 1) {
		regs->laneEnable = 0xf;
		regs->continuousClock = 0;
		regs->phyReset = 1;
		regs->programReset = 0xffffffff;
		count = DsiBuildHdmiProgram(program, ctx, mode);
	} else {
		regs->laneEnable = 7;
		regs->continuousClock = 0;
		regs->phyReset = 1;
		regs->programReset = 0xffffffff;
		count = DsiPanelProgram(program, ctx, mode);
	}
	for (i = 0; i < count; i++)
		regs->dsiConfw = program[i];
	regs->commandMode = 1;
	ctx->enabled = 1;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	sceKernelEnableIntr(ctx->intrCode);
	return 0;
}

int sceDsiStopMaster(unsigned head)
{
	DsiContext *ctx;
	volatile SceDsiRegisters *regs;
	uint32_t intr;

	if (head > 1)
		return DSI_ERROR_HEAD;
	ctx = &s_dsi[head];
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (!ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return 0;
	}
	ctx->enabled = 0;
	sceKernelDisableIntr(ctx->intrCode);
	regs = s_dsi[head].registers;
	while (regs->pending & 0xf)
		;
	regs->programReset = 0xffffffff;
	regs->lanePower[0] = 1;
	regs->lanePower[1] = 1;
	regs->lanePower[2] = 1;
	if (ctx->lanes == 3)
		regs->lanePower[3] = 1;
	regs->laneEnable = 0;
	regs->phyReset = 1;
	(void)regs->status;
	LowioDsb();
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	ScePervasiveForDriver_F1908D3C(head);
	return 0;
}

static const uint32_t s_dsiStartModes[4] = {2, 2, 3, 4};

int sceDsiStartDisplay(unsigned head, unsigned start)
{
	DsiContext *ctx;
	volatile SceDsiRegisters *regs;
	const DsiVicMode *mode;
	uint32_t intr, hTotal, vTotal, interlaced, vfp, vsw, vbp, clocks;
	uint32_t hBlank, width, field, hHalf, vBlank, control;

	if (head > 1)
		return DSI_ERROR_HEAD;
	if (start > 4)
		return DSI_ERROR_PARAM;
	ctx = &s_dsi[head];
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (!ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return DSI_ERROR_VIC;
	}
	mode = ctx->mode;
	regs = s_dsi[head].registers;
	hTotal = mode->hTotal;
	hBlank = mode->hSyncWidth + mode->hBackPorch;
	vTotal = mode->vTotal;
	width = hTotal - hBlank - mode->hFrontPorch;
	if (mode->flags & DSI_MODE_NARROW)
		width -= 2;
	vfp = mode->vFrontPorch;
	vsw = mode->vSyncWidth;
	vbp = mode->vBackPorch;
	interlaced = mode->interlaced;
	regs->videoMode = interlaced == 1 ? 3 : 0;
	if (ctx->lanes == 2)
		clocks = 6;
	else if (ctx->pixelSize == 24)
		clocks = 4;
	else
		clocks = 5;
	regs->hTotal = hTotal * clocks >> 1;
	if (interlaced == 1) {
		field = (vTotal + 1) >> 1;
		hHalf = hTotal * clocks >> 2;
		regs->vTotal = (vTotal << 16 & 0x1fff0000) | (field & 0x1fff);
		regs->hStart = 0x10001;
		regs->hActive = ((((width + hBlank) * clocks >> 1) + 1) & 0xffff) |
			(hBlank * clocks >> 1) << 16;
		regs->vActive = ((vsw + vbp - 1) << 16 & 0x1fff0000) | ((field - vfp) & 0x1fff);
		regs->vActiveEven = ((vsw + vbp + ((vTotal - 1) >> 1)) << 16 & 0x1fff0000) |
			((vTotal + 1 - vfp) & 0x1fff);
		regs->hSync = (mode->hSyncWidth * clocks >> 1) << 16 | 1;
		regs->vStart = 0x10001;
		regs->vSync = (vsw << 16 & 0x1fff0000) | ((hTotal * clocks >> 1) & 0xffff);
		regs->vSyncEven = (field << 16 & 0x1fff0000) | ((hHalf + 1) & 0xffff);
		regs->vSyncEvenEnd = ((vsw + field) << 16 & 0x1fff0000) | (hHalf & 0xffff);
	} else {
		regs->vTotal = vTotal;
		field = (vTotal + 1) >> 1;
		regs->hStart = 0x10001;
		regs->hActive = ((((width + hBlank) * clocks >> 1) + 1) & 0xffff) |
			(hBlank * clocks >> 1) << 16;
		regs->vActive = ((vTotal + 1 - vfp) & 0x1fff) |
			((vsw + vbp) << 16 & 0x1fff0000);
		regs->hSync = (mode->hSyncWidth * clocks >> 1) << 16 | 1;
		regs->vStart = 0x10001;
		regs->vSync = ((hTotal * clocks >> 1) & 0xffff) | (vsw << 16 & 0x1fff0000);
	}
	if (s_dsi[head].lanes == 3 && s_dsi[head].pixelSize == 30) {
		if (vTotal == 525) {
			regs->hActive = 0x130083a;
			regs->hActiveAdjust = 0x131083a;
			regs->hSync = 0x9a0001;
			regs->hSyncAdjust = 0x9b0861;
			regs->phaseAdjust[0] = 0x440;
			regs->phaseAdjust[1] = 4;
			regs->videoMode |= 0x100;
		} else if (vTotal == 750) {
			regs->hActive = 0x28a0f0b;
			regs->hActiveAdjust = 0x2890f0b;
			regs->hSync = 0x640001;
			regs->hSyncAdjust = 0x63101d;
			regs->phaseAdjust[0] = 0;
			regs->phaseAdjust[1] = 0x444;
			regs->videoMode |= 0x100;
		}
	}
	regs->timingEnable = 1;
	vBlank = vsw + vbp;
	regs->lineInterrupt = ((field + vBlank - 8) << 16 & 0x1fff0000) |
		((vBlank - 8) & 0x1fff);
	if (interlaced == 1) {
		regs->fieldStart = (field << 16 & 0x1fff0000) | 1;
		regs->activeStart = ((vBlank + ((vTotal - 1) >> 1)) << 16 & 0x1fff0000) | 1;
		regs->fieldControl = ((vTotal + 1) << 14 & 0x1fff0000) | 0x40000001;
		regs->fieldStartEven = (vTotal << 16 & 0x1fff0000) | 1;
		regs->activeStartEven = ((vBlank - 1) << 16 & 0x1fff0000) | 1;
		regs->fieldControlEven = ((vTotal + 1) * 0xc000 & 0x1fff0000) | 0x40000001;
	} else {
		regs->fieldStart = 0x10001;
		regs->activeStart = (vBlank << 16 & 0x1fff0000) | 1;
		regs->fieldControl = ((vBlank + (vTotal >> 1)) << 16 & 0x1fff0000) | 0x40000001;
		regs->fieldControlEven = 0;
	}
	regs->interruptStatus = regs->interruptStatus;
	regs->interruptEnable = ctx->subIntrMask;
	if (ctx->continuousClock)
		regs->continuousClock = 1;
	else
		regs->continuousClock = 0;
	regs->videoProgramStart = 0xffffffff;
	ctx->targetPixels = 0;
	ctx->framePixels = hTotal * vTotal;
	ctx->targetFramePixels = hTotal * vTotal;
	ctx->outputPixels = 0;
	if ((start == 1 && head == 0) || (start == 2 && head == 1) || start - 1 > 3)
		control = 1;
	else
		control = s_dsiStartModes[start - 1];
	regs->control = control;
	LowioDmb();
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* our name: blanks the panel and stops the lanes */
static void DsiStopDisplaySequence(unsigned head, DsiContext *ctx)
{
	volatile SceDsiRegisters *regs = s_dsi[head].registers;

	regs->dsiReset = SCE_DSI_RESET_BEFORE_BLANK;
	(void)regs->dsiReset;
	LowioDmb();
	regs->dsiIntClear = regs->dsiInt;
	while (regs->dsiInt & SCE_DSI_INT_BLANKED)
		;
	regs->dsiConfw = ctx->lanes == 3 ? DSI_SETUP_HDMI_3LANE : DSI_SETUP_HDMI;
	regs->dsiConfw = SCE_DSI_PROGRAM_LONG(DSI_BLANKING, 0);
	/* transition active lanes (clock + data 0..1 or 0..2) to LP stop */
	regs->dsiConfw = ctx->lanes == 3 ?
		SCE_DSI_PROGRAM_LP_CMD(0xf, SCE_DSI_LP_ENTER_STOP) :
		SCE_DSI_PROGRAM_LP_CMD(0x7, SCE_DSI_LP_ENTER_STOP);
	regs->dsiConfw = SCE_DSI_PROGRAM_CFG_SET(SCE_DSI_CFG_INT_ENA, 0x2000);
	regs->dsiConfw = 0x18000001;	/* Vita stop-blanking trigger (not in TC358768) */
	regs->videoProgramStart = 0xffffffff;
	LowioDmb();
	while (!(regs->dsiInt & SCE_DSI_INT_BLANKED))
		;
	regs->programReset = 0xffffffff;
	regs->dsiIntClear = SCE_DSI_INT_BLANKED;
	regs->dsiReset = SCE_DSI_RESET_BEFORE_BLANK;
	(void)regs->dsiReset;
	LowioDmb();
	regs->control = 0;
	(void)regs->control;
	LowioDmb();
}

int sceDsiStopDisplay(unsigned head)
{
	DsiContext *ctx;
	uint32_t intr;

	if (head > 1)
		return DSI_ERROR_HEAD;
	ctx = &s_dsi[head];
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&ctx->lock);
	if (!ctx->enabled) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
		return 0;
	}
	DsiStopDisplaySequence(head, ctx);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&ctx->lock, intr);
	return 0;
}

/* our name */
static int DsiSysEvent(int resume, int eventId, void *args, void *opt)
{
	(void)args;
	(void)opt;
	switch (resume) {
	case 0:
		switch (eventId) {
		case 0x4004:
			sceDsiStopDisplay(0);
			sceDsiStopDisplay(1);
			sceDsiStopMaster(0);
			sceDsiStopMaster(1);
			break;
		}
		break;
	}
	return 0;
}

int SceDsiForDriver_6F8029A1(unsigned head)
{
	if (head > 1)
		return DSI_ERROR_HEAD;
	if (!s_dsi[head].enabled)
		return DSI_ERROR_DISABLED;
	return (s_dsi[head].registers->position >> 16 & 0x1fff) - 1;
}

int SceDsiForDriver_89C00D2F(unsigned head, int parameter0, int parameter1)
{
	uint32_t packet;

	if (parameter0 < 0)
		packet = DSI_GENERIC_SHORT_WRITE_0;
	else if (parameter1 < 0)
		packet = (parameter0 << 8 & 0xffff) | DSI_GENERIC_SHORT_WRITE_1;
	else
		packet = (parameter0 << 8 & 0xffff) | (parameter1 << 16 & 0xff0000) |
			DSI_GENERIC_SHORT_WRITE_2;
	return DsiShortWrite(head, packet);
}

int SceDsiForDriver_BA6BC89F(unsigned head, int command, int parameter)
{
	uint32_t packet;

	if (parameter < 0)
		packet = (command << 8 & 0xffff) | DSI_DCS_SHORT_WRITE_0;
	else
		packet = (command << 8 & 0xffff) | DSI_DCS_SHORT_WRITE_1 |
			(parameter << 16 & 0xff0000);
	return DsiShortWrite(head, packet);
}

int SceDsiForDriver_98120684(unsigned head, int parameter, void *data, unsigned size)
{
	uint32_t packet;

	if (parameter < 0)
		packet = DSI_GENERIC_READ_0;
	else
		packet = (parameter << 8 & 0xffff) | DSI_GENERIC_READ_1;
	return DsiRead(head, packet, data, size);
}

int SceDsiForDriver_3FB0DF1F(unsigned head, int command, void *data, unsigned size)
{
	return DsiRead(head, (command << 8 & 0xffff) | DSI_DCS_READ, data, size);
}
