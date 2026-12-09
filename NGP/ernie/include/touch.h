/*
 * The touch panels (app/touch.c): two maXTouch controllers on the CSI10 link (app/csi10.c),
 * whose registers are addressed through each controller's object table. Each frame holds both
 * panels' reports, which the host reads through streams 0x0300-0x0302.
 */
#ifndef ERNIE_TOUCH_H
#define ERNIE_TOUCH_H

#include "ernie.h"
#include "board.h"

/* the touch lines (in a file with #pragma sfr): the panels' selects and presence, and the slim's
   mode pin; DOL-1001 has none (boardDummyPin) */
/* USS-1001's rear panel is on IICA1 (iica1.c), DOL-1001's panel 1 on the SPI link as the fat
   models' */
#define TOUCH_PANEL1_IICA1	(BOARD_USS1001 && !SOURCE_0102)
/* the slim's 0x0105 (USS-1002): the rear panel may be one of several controllers on IICA1
   (touchRearControllers), found by touchProbeController */
#define TOUCH_0105		(BOARD_USS1001 && SOURCE_0104)
#if TOUCH_0105
/* a frame reads the rear panel: while its controller reports */
#define TOUCH_REAR_READ		(touch.flags & TOUCH_PANEL1 && touch.panel[1].controllerStatus == 0)
/* the controllers a panel's controller field indexes: 0 a maXTouch, 1 a maXTouch in its
   bootloader, 2 and 3 the other controller (3 when its information block reads 0xff); the
   rear's are probed in this order at their IICA1 addresses */
struct TouchRearController {
	unsigned char	id;
	unsigned char	value;		/* touchGetController's answer */
	unsigned char	address;
	unsigned char	reserved;
};
extern const struct TouchRearController touchRearControllers[4];
#else
#define TOUCH_REAR_READ		(touch.flags & TOUCH_PANEL1)
#endif

#if BOARD_DOL1001
#define TOUCH_SELECT0		boardDummyPin
#define TOUCH_SELECT1		boardDummyPin
#define TOUCH_PRESENT0		boardDummyPin
#define TOUCH_PRESENT1		boardDummyPin
#define TOUCH_MODE_PIN		boardDummyPin
#elif SOURCE_0103 || SOURCE_0102
#define TOUCH_SELECT0		P12.6
#define TOUCH_SELECT1		P12.7	/* 0x00801000's panel 1 on the SPI link */
#define TOUCH_PRESENT0		P4.1
#define TOUCH_PRESENT1		P4.2
#define TOUCH_MODE_PIN		P3.2
#else
/* the fat models' */
#define TOUCH_SELECT0		P0.1
#define TOUCH_SELECT1		P0.0
#define TOUCH_PRESENT0		P0.6
#define TOUCH_PRESENT1		P0.5
#endif

#define TOUCH_FRAMES		2

/* a panel's part of a frame: its controller's report, then bytes of the touch module's
   (0x00090804: the report alone, Touch.state after both parts) */
#if FW_SINCE(0x00090903)
#define TOUCH_REPORT_SIZE	0x34
#else
#define TOUCH_REPORT_SIZE	0x3c	/* the streams then write over its bytes 0x34-0x36 */
#endif
#define TOUCH_PANEL_AGE		0x34	/* the frame's age when its stream sent it (TCR02 counts
					   down), least significant byte first */
#define TOUCH_PANEL_STATE	0x36	/* Touch.state when its command went out */
#if FW_SINCE(0x00090903)
#define TOUCH_PANEL_STATUS	0x37	/* its status (TOUCH_STATUS0, TOUCH_STATUS1) */
#endif
#define TOUCH_PANEL_SIZE	0x3c

/* a frame: panel 0's part, panel 1's, and TCR02 at each one's command */
struct TouchFrame {
	unsigned char	panel[2][TOUCH_PANEL_SIZE];
	unsigned int	time0;
	unsigned int	time1;
#if FW_SINCE(0x00090804) && !FW_SINCE(0x00090903)
	unsigned char	state0;		/* Touch.state at panel 0's command */
	unsigned char	state1;		/* and at panel 1's */
#endif
};

/* Touch.state at panel p's command, in frame f (0x00090206 keeps none) */
#if FW_SINCE(0x00090903)
#define TOUCH_FRAME_STATE(f, p)	touchFrames[f].panel[p][TOUCH_PANEL_STATE]
#else
#define TOUCH_FRAME_STATE(f, p)	touchFrames[f].state##p
#endif

/* a controller's information block, at its address 0: family, variant, firmware version and
   build, matrix size X and Y, then the object table's entries */
#define TOUCH_INFO_SIZE		7
#define TOUCH_INFO_VERSION	2
#define TOUCH_INFO_BUILD	3
#define TOUCH_INFO_OBJECTS	6
#define TOUCH_OBJECTS_MAX	0x2e	/* USS-1001 reads no longer object table */

/* an entry of the object table, which follows the information block */
struct TouchObject {
	unsigned char	type;		/* the object's number, Tn */
	unsigned char	addressLow;
	unsigned char	addressHigh;
	unsigned char	size;		/* less one */
	unsigned char	instances;	/* less one */
	unsigned char	reportIds;
};

/* the registers the module uses, from the object table (report and status already shifted
   for the link, bit 0 the read bit); 0x00080504 reads no object table: its three are fixed by
   the controller's firmware version (touchIdentify0) */
#if SOURCE_0104
/* 0x0104: no BACKUPNV (T6's RESET + 1), and T60, T100 and the touch threshold's register */
struct TouchObjects {
	unsigned int	report;		/* T34's byte 0x0e: what a frame reads */
	unsigned int	numTouch;	/* T9's NUMTOUCH (byte 14), T100's NUMRPT (byte 6) */
	unsigned int	reset;		/* T6 (command processor): its RESET */
	unsigned int	power;		/* T7 (power configuration) */
	unsigned int	selfTest;	/* T25 */
	unsigned int	userData;	/* T38 */
	unsigned int	t34;
	unsigned int	noise;		/* T22 (noise suppression) */
	unsigned int	touchScreen;	/* T9 (multiple touch screen) or T100 */
	unsigned int	t51;
	unsigned int	grip;		/* T20 (grip and face suppression) */
	unsigned int	cte;		/* T28 (CTE configuration) */
	unsigned int	comms;		/* T18 (communications configuration) */
	unsigned int	t60;
	unsigned int	threshold;	/* the touch threshold: T9's TCHTHR (byte 7), T100's
					   (byte 30) */
};

/* a controller's family and variant as one word, as the information block holds them */
#define TOUCH_ID(family, variant)	((unsigned int)(variant) << 8 | (family))
#define TOUCH_PANEL_ID(p)		(*(unsigned int *)&touch.panel[p].family)
#else
struct TouchObjects {
	unsigned int	report;		/* T34's byte 0x0e: what a frame reads */
	unsigned int	numTouch;	/* T9's NUMTOUCH (byte 14): the touches reported */
	unsigned int	reset;		/* T6 (command processor): its RESET */
#if FW_SINCE(0x00090006)
	unsigned int	backup;		/* T6's BACKUPNV */
	unsigned int	power;		/* T7 (power configuration) */
#endif
#if FW_SINCE(0x00090502)	/* 0x00090206 keeps only the five above */
	unsigned int	selfTest;	/* T25 */
	unsigned int	userData;	/* T38 */
	unsigned int	t34;
	unsigned int	noise;		/* T22 (noise suppression) */
	unsigned int	touchScreen;	/* T9 (multiple touch screen) */
	unsigned int	t51;
#endif
#if FW_SINCE(0x00090903)
#if !SOURCE_0103
	unsigned int	status;		/* T34's byte 0x54: read after a frame's report */
#endif
	unsigned int	grip;		/* T20 (grip and face suppression) */
#endif
#if FW_SINCE(0x01000109)
	unsigned int	cte;		/* T28 (CTE configuration) */
#endif
#if SOURCE_0103
	unsigned int	comms;		/* T18 (communications configuration) */
#endif
};
#endif

#if SOURCE_0103
/* touchReadObjects' record of the objects a table had, by the controller's family and variant:
   all of them for 0x800a; the others need no T20, T22 or T28 */
#define TOUCH_FOUND_RESET	0x0001
#define TOUCH_FOUND_POWER	0x0002
#define TOUCH_FOUND_TOUCH	0x0004
#define TOUCH_FOUND_GRIP	0x0008
#define TOUCH_FOUND_NOISE	0x0010
#define TOUCH_FOUND_SELF_TEST	0x0020
#define TOUCH_FOUND_CTE		0x0040
#define TOUCH_FOUND_REPORT	0x0080
#define TOUCH_FOUND_USER_DATA	0x0100
#define TOUCH_FOUND_T51		0x0200
#define TOUCH_FOUND_COMMS	0x0400
#define TOUCH_FOUND_ALL		0x07ff
#define TOUCH_FOUND_REAR	0x07a7
#if SOURCE_0104
#define TOUCH_FOUND_T100	0x0800
#define TOUCH_FOUND_T60		0x1000
#define TOUCH_FOUND_T100_OLD	0x0ba3	/* 0x82 0x34 before version 0x11 */
#define TOUCH_FOUND_T100_ALL	0x1fa3
#define TOUCH_FOUND_REAR_T60	0x17a7	/* 0x82 0x3a but version 9 build 0 */
#endif
#endif

/* a set of the controller's settings (touchSetMode) */
struct TouchMode {
	unsigned char	t51;		/* T51's byte 3 */
	unsigned char	threshold;	/* T9's TCHTHR (byte 7) */
	unsigned char	hysteresis;	/* T9's byte 31 */
	unsigned char	noiseThreshold;	/* T22's NOISETHR (byte 8) */
	unsigned char	mergeThreshold;	/* T9's MRGTHR (byte 16) */
#if FW_SINCE(0x01000109)
	unsigned char	frequency[4];	/* T22's bytes 12-15 */
	unsigned char	gcafDepth;	/* T28's ACTVGCAFDEPTH (byte 4) */
#endif
#if !FW_SINCE(0x00090903)
	unsigned char	reserved;
#endif
};

/* the modes a panel keeps (before 0x01000109 two, mode 1 from the user data), and the bytes of
   a mode the user data holds */
#if FW_SINCE(0x01000109)
#define TOUCH_MODES		3
#define TOUCH_MODE_SIZE		10
#else
#define TOUCH_MODES		2
#define TOUCH_MODE_SIZE		5
#endif

#if SOURCE_0104
/* what a controller has, by its family, variant and version (touchSetFeatures) */
union TouchFeatures {
	unsigned char	value;
	struct {
		unsigned char	noModes:1;	/* no modes: touchSetMode and touchReadModes
						   pass it by */
		unsigned char	family82:1;	/* a 0x82 controller (0x8227, 0x822b, 0x8234, 0x823a):
						   its report has a status byte more (csi10Interrupt) */
		unsigned char	t51Settings:1;	/* T51's bytes 4-6 and 9-10 */
		unsigned char	gripInUserData:1;	/* the grip edges in the user data (bytes
							   20-23), not T20 */
		unsigned char	reserved:4;
	} bits;
};
#endif

/* a panel's controller: mode 0 is what the controller had, modes 1 and 2 come from its user
   data */
struct TouchPanel {
	unsigned char	family;		/* the information block's first bytes (0xff: none) */
	unsigned char	variant;
	unsigned char	version;
	unsigned char	build;
#if FW_SINCE(0x01000104)
	unsigned int	configVersion;	/* T38's first two bytes, big-endian */
#endif
#if FW_SINCE(0x0100060B)
	unsigned int	gripEdges[2];	/* T20's bytes 1-4 (XLOGRIP, XHIGRIP, YLOGRIP, YHIGRIP),
					   as touchReadGripEdges last read them */
#endif
	struct TouchObjects objects;
#if FW_SINCE(0x00090502)	/* 0x00090206 has no modes */
	struct TouchMode modes[TOUCH_MODES];
#endif
#if SOURCE_0103
	unsigned char	objectsUnread:1;	/* touchIdentify could not read the object table: read it again */
	unsigned char	modesUnread:1;	/* a read of the modes failed: touchReadConfigVersion reads
					   them again */
#endif
#if SOURCE_0104
	union TouchFeatures features;
#endif
#if TOUCH_0105
	unsigned char	controller;	/* the controller found (touchProbeController): panel 0's
					   0 or 1 in its bootloader, the rear's its
					   touchRearControllers entry; 0xff none */
	unsigned char	controllerStatus;	/* 0: its reports are read; reported for
						   controller 2 */
	unsigned char	controllerActive;	/* the rear's controller 2: 1 active, 0 idle,
						   0xff when the last command failed */
	unsigned char	controllerWasActive;	/* controllerActive when touchRearBegin ran */
#endif
};

/* Touch.flags: which panels a frame reads, and its end */
#define TOUCH_PANEL0		0x01
#define TOUCH_PANEL1		0x02
#define TOUCH_STATUS0		0x04	/* panel 0's status too */
#define TOUCH_STATUS1		0x08	/* panel 1's status too */
#define TOUCH_BUSY		0x10	/* a command has the link: no frame starts */
#define TOUCH_RUNNING		0x20	/* USS-1001: a frame is being read */
#define TOUCH_FRAME		0x80	/* a frame is complete */

/* Touch.state, copied into each panel's part of a frame */
union TouchState {
	unsigned char	value;
	struct {
#if FW_SINCE(0x01000109)
		unsigned char	mode:2;		/* the panels' settings (touchSetMode) */
		unsigned char	reserved:2;
#else
		unsigned char	mode:1;
		unsigned char	reserved:3;
#endif
		unsigned char	input0:1;	/* input1Bit0Active() */
		unsigned char	input5:1;	/* input1Bit5Active() */
		unsigned char	input3:1;	/* input1Bit3Active() */
		unsigned char	power:1;	/* AC or charging (PCH-1000; 1 on the others) */
	} bits;
};

/* the touch module's state */
struct Touch {
	unsigned char	flags;			/* TOUCH_* */
	unsigned char	frame;			/* the frame being filled */
	unsigned char	setting[2];		/* each panel's, 1-8, from the host (8 at start) */
	unsigned char	rate;			/* the frame rate TDR04 runs (0: none) */
#if TOUCH_0105
	unsigned char	rearShort;		/* the rear controller 2's report is 0x18 bytes,
						   not 0x20 */
#endif
	union TouchState state;
	struct TouchPanel panel[2];
};

/* where a controller's bootloader answers, in place of the objects; what the host sends it is
   gathered in touchBuffer */
#define TOUCH_BOOTLOADER	0x7f80
#define TOUCH_BUFFER_SIZE	0x114

struct TouchBuffer {
	unsigned int	frame;			/* the host's number for the frame gathered */
	unsigned int	end;			/* where the data ends */
	unsigned char	*data;
};

/* the link's delays, in NOPs (from the settings block; since 0x01000306) */
struct TouchDelays {
	unsigned char	select;			/* after a chip select */
	unsigned char	byte;			/* after each byte */
	unsigned char	deselect;		/* before a deselect */
#if SOURCE_0103
	unsigned char	writeByte;		/* after each byte written */
	unsigned char	release;		/* after a deselect */
#endif
};

/* what goes to a panel and what comes back: an address in it (bit 0 set: a read), then the
   data written or read there */
struct TouchPacket {
	unsigned int	address;
#if SOURCE_0103
	unsigned char	data[0x114];
#else
	unsigned char	data[0x112];
#endif
};

#define TOUCH_READ		0x0001
#define TOUCH_STATUS_LENGTH	3	/* a status read: the address, then the status */

#if SOURCE_0103
/*
 * The rear panel's report, read on IICA1 into the frame's panel 1: its first touch (4 bytes)
 * and status come at TOUCH_REAR_REPORT_OLD for the controller's version 9 before build 0x12,
 * at TOUCH_REAR_REPORT otherwise, and TOUCH_REAR_LENGTH_OLD or TOUCH_REAR_LENGTH bytes are read.
 */
#define TOUCH_REAR_REPORT_OLD	0x0c
#define TOUCH_REAR_REPORT	0x18
#define TOUCH_REAR_LENGTH_OLD	0x12
#define TOUCH_REAR_LENGTH	0x1e
#define TOUCH_REAR_TOUCH	0x30
#define TOUCH_REAR_TOUCH_SIZE	4

extern unsigned char touchRearStatus;	/* the frame's IICA1 transfer: 0 when it is done */
#endif
extern struct TouchFrame touchFrames[TOUCH_FRAMES];
extern struct TouchPacket touchCommand;
extern struct TouchPacket touchReply;
extern struct Touch touch;
extern struct TouchBuffer touchBuffer;
#if FW_SINCE(0x01000306)
extern struct TouchDelays touchDelays;
#endif

/* the link's delays, in NOPs: the settings block's since 0x01000306, fixed before, with no
   delay before a deselect */
#if FW_SINCE(0x01000306)
#define TOUCH_DELAY_SELECT	touchDelays.select
#define TOUCH_DELAY_BYTE	touchDelays.byte
#else
#define TOUCH_DELAY_SELECT	40
#define TOUCH_DELAY_BYTE	3
#endif

#if TOUCH_0105
/* the rear's controllers 2 and 3: a command, the register's address and the bytes written */
struct TouchRearCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	data[4];
};

struct TouchRearLongCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	data[10];
};

struct TouchRearMemoryCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	data[8];
};

/* a memory write: the command's header, then the page, length, 0, index, the bytes,
   touchRearWriteKey and the CRC */
struct TouchRearWriteCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	prefix;		/* 0x2f */
	unsigned char	zero;
	unsigned char	command;	/* 0x23 */
	unsigned char	data[0x79];
};

/* the checked form: 0x40, the command's four bytes, their CRC (touchRearCrc) and 0x17 */
struct TouchRearCheckedCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	prefix;		/* 0x40 */
	unsigned char	zero;
	unsigned char	mode;		/* 1: where the CRC starts */
	unsigned char	code;		/* the command */
	unsigned int	value;
	unsigned char	crc[2];
	unsigned char	end;		/* 0x17 */
};

/* the checked form's page write (command 0x39), touchBuffer's: the page's 0x80 bytes after a
   zero and its address, which the host gives (0x03c3) */
struct TouchRearPageCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	prefix;		/* 0x40 */
	unsigned char	zero;
	unsigned char	mode;
	unsigned char	code;		/* 0x39 */
	unsigned int	value;
	unsigned char	pageZero;	/* 0 */
	unsigned char	pageLow;	/* the page's address */
	unsigned char	pageHigh;
	unsigned char	data[0x80];
};

/* and the keyed write (command 0x48, page 0x01ff): touchRearWriteKey, then the 0x80 bytes */
struct TouchRearKeyCommand {
	unsigned int	address;
	unsigned int	length;
	unsigned char	prefix;		/* 0x40 */
	unsigned char	zero;
	unsigned char	mode;
	unsigned char	code;		/* 0x48 */
	unsigned int	value;
	unsigned char	key[8];
	unsigned char	data[0x80];
};

/* touchBuffer's checked writes */
union TouchRearBufferCommand {
	struct TouchRearPageCommand	page;
	struct TouchRearKeyCommand	key;
};

/* the rear's controller 2: a register written alone */
struct TouchRearShortCommand {
	unsigned int	address;
	unsigned char	data[2];
};

/* touchRearIdentify's modes: what it copies */
#define TOUCH_REAR_ALL		0	/* the identity, configuration version, grip edges and 8
					   bytes more */
#define TOUCH_REAR_INFO		1	/* family, variant, version and build */
#define TOUCH_REAR_VERSION	2	/* the configuration version */
#define TOUCH_REAR_GRIP		3	/* the grip edges */
#define TOUCH_REAR_EXTRA	4	/* the 8 bytes after the grip edges */

/* panel n's family and variant as one word (family low) */
#define TOUCH_PANEL_ID(n)	(*(unsigned int *)&touch.panel[n].family)

extern void touchProbeController(char panel);
extern unsigned char touchWriteRead(unsigned char *tx, unsigned int txCount, unsigned char *rx,
				    unsigned int rxCount, char panel, unsigned int delay);
extern unsigned char touchRearReadInfo(unsigned char *data, char panel);
extern unsigned char touchRearIdentify(unsigned char *out, unsigned char mode, char panel);
extern unsigned char touchRearSetStatus(unsigned char mode, unsigned char *out, char panel);
extern unsigned char touchGetController(unsigned char *out, char panel);
extern unsigned char touchRearEnterBootloader(char panel);
extern unsigned char touchRearSetActive(char panel);
extern unsigned char touchRearSetIdle(char panel);
extern unsigned char touchRearReadBlock(unsigned char index, unsigned char *out, char panel);
extern unsigned char touchRearWriteBlock(unsigned char index, unsigned char length,
					 unsigned char *data, unsigned char *out, char panel);
extern unsigned char touchRearRead(unsigned char index, unsigned char *out, char panel);
extern unsigned char touchRearReadMemory(unsigned char index, unsigned int address,
					 unsigned char length, unsigned char *data, char panel);
extern unsigned char touchRearWriteMemory(unsigned char index, unsigned int address,
					  unsigned char length, unsigned char *data,
					  unsigned char *out, char panel);
extern unsigned char touchRearReadRange(unsigned char index, unsigned int address,
					unsigned int length, unsigned char *data, char panel);
extern unsigned char touchRearGetState(unsigned char index, unsigned char *out, char panel);
extern unsigned char touchRearReadRange2(unsigned char index, unsigned int address,
					 unsigned int length, unsigned char *data, char panel);
extern unsigned char touchRearCommand28(unsigned char index, char panel);
extern unsigned char touchRearCommand29(unsigned char index, char panel);
extern unsigned char touchRearCommand2a(char panel);
extern unsigned char touchRearReadWords(unsigned char index, unsigned int address,
					unsigned int count, unsigned char *data, char panel);
extern unsigned char touchRearSetReportShort(unsigned char rearShort, char panel);
extern unsigned char touchRearCommand72(unsigned char *data, char panel);
extern unsigned char touchRearCommand31(unsigned char *out, char panel);
extern unsigned char touchRearCommand38(unsigned char *out, char panel);
extern unsigned char touchRearCommand39(unsigned char *out, char panel);
extern unsigned char touchRearCommand3b(unsigned char *out, char panel);
extern unsigned int touchRearCrc(unsigned char length, unsigned char *data);
extern unsigned char touchRearCommand48(unsigned int address, unsigned char *out, char panel);
extern unsigned char touchRearBegin(char panel);
extern unsigned char touchRearEnd(char panel);
#endif
extern void touchClearPanels(void);
#if SOURCE_0104
/* 0x0104: one function for both panels (or links), the panel (or link) its last argument */
extern void touchOpen(unsigned char link);
extern void touchClose(unsigned char link);
extern void touchClearFrames(char panel);
extern void touchStartFrame(void);
extern void touchStartFrameNoLock(void);
extern void touchEnable(char panel);
extern void touchDisable(char panel);
extern void touchSelectLink(char panel);
extern void touchReleaseLink(char panel);
extern unsigned char touchLinkTransfer(char panel);
extern unsigned char touchWrite(unsigned int address, unsigned char *data, unsigned int length,
				char panel);
extern unsigned char touchRead(unsigned int address, unsigned char *data, unsigned int length,
			       char panel);
extern unsigned char touchWriteVerified(unsigned int address, unsigned char *data,
					unsigned int length, char panel);
extern unsigned char touchIdentify(char panel);
extern void touchSetFeatures(char panel);
extern unsigned char touchBootloaderStatus(unsigned char *status, char panel);
extern unsigned char touchEnterBootloader(char panel);
extern unsigned char touchBootloaderUnlock(char panel);
extern unsigned char touchBackup(char panel);
extern unsigned char touchReset(char panel);
extern unsigned char touchSetPower(unsigned char interval, char panel);
extern unsigned char touchReadConfigVersion(unsigned char *data, char panel);
extern unsigned char touchReadUserData(unsigned char *data, char panel);
extern unsigned char touchSelfTest(unsigned char test, unsigned char *pass, char panel);
extern unsigned char touchSetT51Byte4(unsigned char value, char panel);
extern unsigned char touchReadT34Bytes(unsigned char *data, char panel);
extern unsigned char touchSetT51Bytes5(unsigned char *data, char panel);
extern unsigned char touchSetT51Bytes9(unsigned char *data, char panel);
extern unsigned char touchSetComms(unsigned char value, char panel);
extern unsigned char touchReadT34Bit3(unsigned char *set, char panel);
extern unsigned char touchReadT34Bytes8(unsigned char *data, char panel);
extern unsigned char touchSetT6Byte4(unsigned char *data, char panel);
extern void touchDelay(unsigned char count);
extern unsigned char touchReadObjects(struct TouchObjects *objects, unsigned char count,
				      char panel);
extern void touchSetMode(unsigned char mode);
extern unsigned char touchReadModes(char panel);
extern void touchClearMode(void);
extern void touchUpdateState(void);
extern unsigned char touchReadGripEdges(unsigned char *data, char panel);
extern void touchSetFlags(unsigned char flags);
extern void touchClearFlags(unsigned char flags);
extern void touchGetReportIds(unsigned char *ids);
extern unsigned char touchTestModePin(unsigned char *out);
#else
extern void touchOpen(void);
extern void touchClose(void);
extern void touchClearFrames0(void);
extern void touchClearFrames1(void);
extern void touchStartFrame(void);
#if !FW_SINCE(0x00090006)
extern void touchIdentify0(void);
extern void touchIdentify1(void);
#endif
extern void touchStartFrameNoLock(void);
extern void touchEnable0(void);
extern void touchDisable0(void);
extern void touchEnable1(void);
extern void touchDisable1(void);
#if FW_SINCE(0x01000306)
extern unsigned char touchSpiWrite(unsigned int address, unsigned char *data,
				   unsigned int length, unsigned char panel);
extern unsigned char touchSpiRead(unsigned int address, unsigned char *data,
				  unsigned int length, unsigned char panel);
extern unsigned char touchWriteVerified(unsigned int address, unsigned char *data,
					unsigned int length, unsigned char panel);
#endif
extern unsigned char touchWrite(unsigned int address, unsigned char *data, unsigned int length,
				unsigned char panel);
extern unsigned char touchRead(unsigned int address, unsigned char *data, unsigned int length,
			       unsigned char panel);
#if SOURCE_0103
extern unsigned char touchIdentify0(void);
extern unsigned char touchIdentify1(void);
#else
extern void touchIdentify0(void);
extern void touchIdentify1(void);
#endif
extern unsigned char touchBootloaderStatus0(unsigned char *status);
extern unsigned char touchBootloaderStatus1(unsigned char *status);
extern unsigned char touchEnterBootloader0(void);
extern unsigned char touchEnterBootloader1(void);
extern unsigned char touchBootloaderUnlock0(void);
extern unsigned char touchBootloaderUnlock1(void);
extern unsigned char touchBackup0(void);
extern unsigned char touchBackupState0(void);
extern unsigned char touchBackup1(void);
extern unsigned char touchBackupState1(void);
extern unsigned char touchReset0(void);
extern unsigned char touchReset1(void);
extern unsigned char touchSetPower0(unsigned char interval);
extern unsigned char touchSetPower1(unsigned char interval);
extern unsigned char touchReadConfigVersion0(unsigned char *data);
extern unsigned char touchReadConfigVersion1(unsigned char *data);
extern unsigned char touchReadUserData0(unsigned char *data);
extern unsigned char touchReadUserData1(unsigned char *data);
extern unsigned char touchSelfTest0(unsigned char test, unsigned char *pass);
extern unsigned char touchSelfTest1(unsigned char test, unsigned char *pass);
extern void touchDelaySelect(void);
#if SOURCE_0103
extern unsigned char touchReadObjects(struct TouchObjects *objects, unsigned char count,
				      unsigned char panel);
#else
extern void touchReadObjects(struct TouchObjects *objects, unsigned char count,
			     unsigned char panel);
#endif
extern void touchSetMode(unsigned char mode);
#if SOURCE_0103
#if !BOARD_DOL1001
extern void touchSetModePin(unsigned char mode);
#endif
extern unsigned char touchSetT51Byte4_0(unsigned char value);
extern unsigned char touchSetT51Byte4_1(unsigned char value);
extern unsigned char touchReadT34Bytes0(unsigned char *data);
extern unsigned char touchReadT34Bytes1(unsigned char *data);
extern unsigned char touchSetT51Bytes5_0(unsigned char *data);
extern unsigned char touchSetT51Bytes5_1(unsigned char *data);
extern unsigned char touchSetT51Bytes9_0(unsigned char *data);
extern unsigned char touchSetT51Bytes9_1(unsigned char *data);
extern unsigned char touchSetComms(unsigned char value, unsigned char panel);
extern unsigned char touchReadT34Bit3(unsigned char *set, unsigned char panel);
extern unsigned char touchTestModePin(unsigned char *out);
extern unsigned char touchBootloaderWrite(unsigned char *data, unsigned int length,
					  unsigned char panel);
extern unsigned char touchBootloaderRead(unsigned char *data, unsigned int length,
					 unsigned char panel);
extern void touchClearMode(void);
#endif
#if SOURCE_0103
extern unsigned char touchReadModes0(void);
extern unsigned char touchReadModes1(void);
#else
extern void touchReadModes0(void);
extern void touchReadModes1(void);
#endif
extern void touchUpdateState(void);
#if FW_SINCE(0x00090903)
extern unsigned char touchStatusOn0(void);
extern unsigned char touchStatusOff0(void);
extern unsigned char touchStatusOn1(void);
extern unsigned char touchStatusOff1(void);
extern unsigned char touchSetGrip0(unsigned char *data);
extern unsigned char touchSetGrip1(unsigned char *data);
#endif
#if FW_SINCE(0x0100060B)
extern unsigned char touchReadGripEdges0(unsigned char *data);
extern unsigned char touchReadGripEdges1(unsigned char *data);
extern void touchGetReportIds(unsigned char *ids);
#endif
#if FW_SINCE(0x01000306)
extern void touchSetFlags(unsigned char flags);
extern void touchClearFlags(unsigned char flags);
#else
/* before 0x01000306 a command does not take the link from the frames (no TOUCH_BUSY), the
   flags change in place, and a write is not read back */
#define touchSetFlags(bits)		(touch.flags |= (bits))
#define touchClearFlags(bits)		(touch.flags &= ~(bits))
#define touchWriteVerified		touchWrite
#endif
#endif

#endif
