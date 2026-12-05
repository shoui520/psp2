/* MIPI DSI transmitters: SceDsi0Reg (physical 0xe5050000) drives the built-in
 * OLED or LCD panel, SceDsi1Reg (0xe5060000) the HDMI bridge. Sony names none
 * of the registers; names follow the henkaku wiki's DSI Registers page, the
 * Toshiba TC358768AXBG Functional Specification (section 5.2), and what lowio's
 * SceDsiForDriver exports write to each word:
 *   0x000..0x078  Sony timing generator
 *   0x40c..0x518  TC358768AXBG DSI-TX block (0x40c..0x518), with Sony's
 *                 program-engine extensions on 0x500 (DSI_CONFW) and 0x510..0x51c
 *   0x804..0x83c  TC358768AXBG PPI-TX block (0x204..0x23c, +0x600)
 *   0x900..0x94c  TC358768AXBG D-PHY lane control (0x100..0x14c, +0x800)
 *
 * The timing words take the video mode in transmitter clocks (clocks per
 * pixel: 6 on two lanes, 4 at 24 bits per pixel, 5 at 30). The transmitter
 * runs two programs of 32-bit words: the video program (fed to dsiConfw
 * once per enable, repeated every frame) and command programs (fed to
 * commandProgram for one panel command), both built from SCE_DSI_PROGRAM_*.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>

#define DSI_REG_BASE(head)		(0xe5050000 + (head) * 0x10000)

typedef struct SceDsiRegisters {
	volatile uint32_t control;		/* 0x000: start mode; 0 stops output */
	volatile uint32_t videoMode;		/* 0x004: bits 0-1: 3 interlaced; bit 8: phase adjust */
	volatile uint32_t hTotal;		/* 0x008: (htotal * clocks) >> 1 */
	volatile uint32_t vTotal;		/* 0x00c: stepped by one line to pace HDMI frames */
	volatile uint32_t hStart;		/* 0x010: 0x10001 */
	volatile uint32_t hActive;		/* 0x014: active start << 16 | active end + 1 */
	volatile uint32_t hActiveAdjust;	/* 0x018: 30-bit three-lane 480p and 720p only */
	volatile uint32_t vActive;		/* 0x01c: sync + back porch << 16 | vtotal + 1 - front porch */
	volatile uint32_t vActiveEven;		/* 0x020: second field */
	volatile uint32_t hSync;		/* 0x024: sync width << 16 | 1 */
	volatile uint32_t hSyncAdjust;		/* 0x028: 30-bit three-lane 480p and 720p only */
	volatile uint32_t vStart;		/* 0x02c: 0x10001 */
	volatile uint32_t vSync;		/* 0x030: sync width << 16 | hTotal */
	volatile uint32_t vSyncEven;		/* 0x034: second field */
	volatile uint32_t vSyncEvenEnd;		/* 0x038 */
	volatile uint32_t timingEnable;		/* 0x03c: 1 */
	volatile uint32_t lineInterrupt;	/* 0x040: the lines the frame interrupt fires on */
	volatile uint32_t gapBeforePending;
	volatile uint32_t pending;		/* 0x048: bits 0-3: video program words still queued */
	volatile uint32_t position;		/* 0x04c: bits 16-28: current line + 1 */
	volatile uint32_t interruptStatus;	/* 0x050: write back to acknowledge */
	volatile uint32_t interruptEnable;	/* 0x054: one bit per sub-interrupt */
	volatile uint32_t gapBeforeFieldStart;
	volatile uint32_t fieldStart;		/* 0x05c */
	volatile uint32_t activeStart;		/* 0x060 */
	volatile uint32_t fieldStartEven;	/* 0x064 */
	volatile uint32_t activeStartEven;	/* 0x068 */
	volatile uint32_t fieldControl;		/* 0x06c */
	volatile uint32_t fieldControlEven;	/* 0x070 */
	volatile uint32_t phaseAdjust[2];	/* 0x074: 30-bit three-lane 480p and 720p only */
	volatile uint32_t gapBeforeDsiControl[228];
	volatile uint32_t dsiControl;		/* 0x40c: DSI_CONTROL (RO; indirect addr 0x03) */
	volatile uint32_t status;		/* 0x410: DSI_STATUS (SCE_DSI_STATUS_*) */
	volatile uint32_t dsiInt;		/* 0x414: DSI_INT (SCE_DSI_INT_*) */
	volatile uint32_t dsiIntEnable;		/* 0x418: DSI_INT_ENA (indirect addr 0x06) */
	volatile uint32_t gapBeforeRxFifo[5];
	volatile uint32_t rxFifo;		/* 0x430: DSICMD_RDFIFO, four bytes a word */
	volatile uint32_t ackErr;		/* 0x434: DSI_ACKERR (cleared on read) */
	volatile uint32_t ackErrIntEnable;	/* 0x438: DSI_ACKERR_INTENA (indirect addr 0x0e) */
	volatile uint32_t ackErrHalt;		/* 0x43c: DSI_ACKERR_HALT (indirect addr 0x0f) */
	volatile uint32_t rxErr;		/* 0x440: DSI_RXERR (cleared on read) */
	volatile uint32_t rxErrIntEnable;	/* 0x444: DSI_RXERR_INTENA (indirect addr 0x11) */
	volatile uint32_t rxErrHalt;		/* 0x448: DSI_RXERR_HALT (indirect addr 0x12) */
	volatile uint32_t dsiErr;		/* 0x44c: DSI_ERR (cleared on read) */
	volatile uint32_t dsiErrIntEnable;	/* 0x450: DSI_ERR_INTENA (indirect addr 0x14) */
	volatile uint32_t dsiErrHalt;		/* 0x454: DSI_ERR_HALT (indirect addr 0x15) */
	volatile uint32_t gapBeforeDsiConfw[42];
	volatile uint32_t dsiConfw;		/* 0x500: DSI_CONFW / LP cmd / video program queue */
	volatile uint32_t dsiReset;		/* 0x504: DSI_RESET (SCE_DSI_RESET_*) */
	volatile uint32_t videoProgramStart;	/* 0x508: all ones: run the video program */
	volatile uint32_t dsiIntClear;		/* 0x50c: DSI_INT_CLR (write DSI_INT bits to clear) */
	volatile uint32_t commandProgram;	/* 0x510: command program queue */
	volatile uint32_t programReset;		/* 0x514: all ones: drop queued program words */
	volatile uint32_t dsiStart;		/* 0x518: DSI_START (bit 0: supply DSI-TX clock) */
	volatile uint32_t commandMode;		/* 0x51c: 1 while a command program runs */
	volatile uint32_t gapBeforePhyReset[185];
	volatile uint32_t phyReset;		/* 0x804: PHY_RESET (TC358768 0x204 STARTCNTRL) */
	volatile uint32_t phyStatus;		/* 0x808: TC358768 0x208 STATUS (bit 0: BUSY) */
	volatile uint32_t gapBeforePhyTiming;
	volatile uint32_t phyTiming[9];		/* 0x810..0x830: TC358768 0x210..0x230 timing regs */
	volatile uint32_t laneEnable;		/* 0x834: TC358768 0x234 HSTXVREGEN (clk + data) */
	volatile uint32_t continuousClock;	/* 0x838: TC358768 0x238 TXOPTIONCNTRL (CONTCLKMODE) */
	volatile uint32_t btaControl;		/* 0x83c: TC358768 0x23c BTACNTRL1 (TXTAGO|RXTASURE) */
	volatile uint32_t gapBeforeLaneConfig[48];
	volatile uint32_t laneConfig[4];	/* 0x900..0x90c: TC358768 0x100..0x10c DPHYCONTTX */
	volatile uint32_t gapBeforeLanePower[12];
	volatile uint32_t lanePower[4];		/* 0x940..0x94c: TC358768 0x140..0x14c CNTRL (0x200 on, 1 off) */
	volatile uint32_t gapAfterLanePower[428];
} SceDsiRegisters;

_Static_assert(offsetof(SceDsiRegisters, vSync) == 0x30, "DSI vertical sync");
_Static_assert(offsetof(SceDsiRegisters, interruptStatus) == 0x50, "DSI interrupt status");
_Static_assert(offsetof(SceDsiRegisters, fieldStart) == 0x5c, "DSI field start");
_Static_assert(offsetof(SceDsiRegisters, phaseAdjust) == 0x74, "DSI phase adjust");
_Static_assert(offsetof(SceDsiRegisters, dsiControl) == 0x40c, "DSI control");
_Static_assert(offsetof(SceDsiRegisters, status) == 0x410, "DSI status");
_Static_assert(offsetof(SceDsiRegisters, dsiInt) == 0x414, "DSI interrupt status");
_Static_assert(offsetof(SceDsiRegisters, dsiIntEnable) == 0x418, "DSI interrupt enable");
_Static_assert(offsetof(SceDsiRegisters, rxFifo) == 0x430, "DSI read FIFO");
_Static_assert(offsetof(SceDsiRegisters, ackErrIntEnable) == 0x438, "DSI ACKERR int enable");
_Static_assert(offsetof(SceDsiRegisters, rxErrIntEnable) == 0x444, "DSI RXERR int enable");
_Static_assert(offsetof(SceDsiRegisters, dsiErrIntEnable) == 0x450, "DSI ERR int enable");
_Static_assert(offsetof(SceDsiRegisters, dsiConfw) == 0x500, "DSI CONFW / video program");
_Static_assert(offsetof(SceDsiRegisters, dsiReset) == 0x504, "DSI reset");
_Static_assert(offsetof(SceDsiRegisters, dsiIntClear) == 0x50c, "DSI interrupt clear");
_Static_assert(offsetof(SceDsiRegisters, dsiStart) == 0x518, "DSI start");
_Static_assert(offsetof(SceDsiRegisters, commandMode) == 0x51c, "DSI command mode");
_Static_assert(offsetof(SceDsiRegisters, phyReset) == 0x804, "DSI PHY reset");
_Static_assert(offsetof(SceDsiRegisters, phyTiming) == 0x810, "DSI PHY timing");
_Static_assert(offsetof(SceDsiRegisters, btaControl) == 0x83c, "DSI BTA control");
_Static_assert(offsetof(SceDsiRegisters, laneConfig) == 0x900, "DSI lane config");
_Static_assert(offsetof(SceDsiRegisters, lanePower) == 0x940, "DSI lane power");
_Static_assert(sizeof(SceDsiRegisters) == 0x1000, "DSI register page");

/* DSI_STATUS (0x410) */
#define SCE_DSI_STATUS_HALTED		0x00000001	/* Hlt: stopped on error or pause */
#define SCE_DSI_STATUS_RX_EMPTY		0x00000020	/* RxEm: receive FIFO empty (Vita polarity) */
#define SCE_DSI_STATUS_RX_ALMOST_EMPTY	0x00000040	/* RxAE */
#define SCE_DSI_STATUS_RX_ALMOST_FULL	0x00000080	/* RxAF */
#define SCE_DSI_STATUS_RX_ACTIVE	0x00000100	/* RxAct */
#define SCE_DSI_STATUS_TX_ACTIVE	0x00000200	/* TxAct */
#define SCE_DSI_STATUS_READY		0x00100000	/* Vita: command program may start */

/* DSI_INT (0x414), DSI_INT_ENA (0x418) and DSI_INT_CLR (0x50c) */
#define SCE_DSI_INT_ACKERR		0x00000001	/* IntAkEr */
#define SCE_DSI_INT_RXERR		0x00000002	/* IntRxEr */
#define SCE_DSI_INT_ERR			0x00000004	/* IntEr */
#define SCE_DSI_INT_HALTED		0x00000008	/* IntHlt */
#define SCE_DSI_INT_COMMAND_DONE	0x00001000	/* Vita: command program done */
#define SCE_DSI_INT_ACK			0x00040000	/* IntAck: acknowledge trigger received */
#define SCE_DSI_INT_BLANKED		0x01000000	/* Vita: stop blanking program ran */
#define SCE_DSI_INT_COMMAND_BUSY \
	(SCE_DSI_INT_ACKERR | SCE_DSI_INT_RXERR | SCE_DSI_INT_ERR | \
	 SCE_DSI_INT_COMMAND_DONE | SCE_DSI_INT_ACK)

/* DSI_RESET (0x504) */
#define SCE_DSI_RESET_MODULE		0x01		/* RstMdl: reset DSI layer */
#define SCE_DSI_RESET_CONFIG		0x02		/* RstCnf: reset configuration */
#define SCE_DSI_RESET_BEFORE_COMMAND	0x08		/* Vita: written before command program */
#define SCE_DSI_RESET_BEFORE_BLANK	0x0c		/* Vita: written around stop blanking */
#define SCE_DSI_RESET_RX_FIFO		0x10		/* RstRxF: reset receive FIFO */

/* DSI_CONTROL (0x40c, written via DSI_CONFW addr 0x03) */
#define SCE_DSI_CONTROL_EOT_DISABLE		(1U << 0)
#define SCE_DSI_CONTROL_NOL(lanes)		((((lanes) - 1) & 3U) << 1)
#define SCE_DSI_CONTROL_HS_CLOCK_CONTINUOUS	(1U << 5)
#define SCE_DSI_CONTROL_CRC_DISABLE		(1U << 6)
#define SCE_DSI_CONTROL_TX_HS			(1U << 7)
#define SCE_DSI_CONTROL_ECC_DISABLE		(1U << 8)
#define SCE_DSI_CONTROL_CONTENTION_DISABLE	(1U << 9)
#define SCE_DSI_CONTROL_HSTX_TO_EN		(1U << 10)
#define SCE_DSI_CONTROL_LPRX_TO_EN		(1U << 11)
#define SCE_DSI_CONTROL_TA_TO_EN		(1U << 12)
#define SCE_DSI_CONTROL_PR_TO_EN		(1U << 13)

/* Indirect register addresses for DSI_CONFW (register at 0x400 + addr * 4) */
#define SCE_DSI_CFG_CONTROL		0x03
#define SCE_DSI_CFG_INT_ENA		0x06
#define SCE_DSI_CFG_ACKERR_INTENA	0x0e
#define SCE_DSI_CFG_ACKERR_HALT		0x0f
#define SCE_DSI_CFG_RXERR_INTENA	0x11
#define SCE_DSI_CFG_RXERR_HALT		0x12
#define SCE_DSI_CFG_ERR_INTENA		0x14
#define SCE_DSI_CFG_ERR_HALT		0x15

/* LP commands (DSI_LPCMD, bits 31:24 = 0x30) */
#define SCE_DSI_LP_ENTER_ULPS		0
#define SCE_DSI_LP_ENTER_STOP		1
#define SCE_DSI_LP_RESET_TRIGGER	2
#define SCE_DSI_LP_BTA			3

/* Program words (DSI_CONFW / DSI_LPCMD + Sony packet and sequencing opcodes).
 * A packet carries a MIPI DSI data type (bits 0-5) and virtual channel (bits 6-7):
 * 0x01 vsync start, 0x11 vsync end, 0x21 hsync start, 0x31 hsync end,
 * 0x19 blanking, 0x3e 24-bit pixels, 0x29 30-bit pixels.
 * WAIT holds the lanes until the timing generator reaches the events in its
 * mask; REPEAT runs the next `words` words `count` times (0xffff: forever).
 * CFG_WRITE (mode 4, Sony 24-bit extension), CFG_SET (mode 5) and CFG_CLEAR
 * (mode 6) update indirect registers at 0x400 + addr * 4.
 */
#define SCE_DSI_PROGRAM_REPEAT(words, count) \
	(0x04000000 | (words) << 16 | ((count) & 0xffff))
#define SCE_DSI_PROGRAM_END		0x0c000000
#define SCE_DSI_PROGRAM_SHORT(type)	(0x10000000 | (type))
#define SCE_DSI_PROGRAM_WAIT(events)	(0x28000000 | (events))
#define SCE_DSI_PROGRAM_LP_CMD(lanes, code) \
	(0x30000000 | (((lanes) & 0x1f) << 3) | ((code) & 7))
#define SCE_DSI_PROGRAM_LONG(type, count) \
	(0x40000000 | (((count) * 0x100) & 0xffff00) | (type))
#define SCE_DSI_PROGRAM_CFG_WRITE(addr, data) \
	(0x80000000 | (((addr) & 0x1f) << 24) | ((data) & 0xffffff))
#define SCE_DSI_PROGRAM_CFG_SET(addr, data) \
	(0xa0000000 | (((addr) & 0x1f) << 24) | ((data) & 0xffffff))
#define SCE_DSI_PROGRAM_CFG_CLEAR(addr, data) \
	(0xc0000000 | (((addr) & 0x1f) << 24) | ((data) & 0xffffff))

#define SCE_DSI_WAIT_HSYNC		0x1
#define SCE_DSI_WAIT_HSYNC_END		0x2
#define SCE_DSI_WAIT_VSYNC		0x4
#define SCE_DSI_WAIT_VSYNC_END		0x8
#define SCE_DSI_WAIT_ACTIVE_END		0x10
#define SCE_DSI_WAIT_SECOND_FIELD	0x800000
