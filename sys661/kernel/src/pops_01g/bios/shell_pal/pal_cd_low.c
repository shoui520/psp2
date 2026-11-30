/*
 * PlayStation 1 System ROM (PAL Shell 0x800326D0..0x800352C0)
 * Low-level CD-ROM interrupt/DMA driver (BIOS CD-ROM controller layer, cc2.11).
 */

#include "psx_shell.h"

extern int DeliverEvent(u_long class_id, u_long spec);
extern void ExitCriticalSection(void);
extern void ReturnFromException(void);

#define CD_EVENT_CLASS	0xf0000003UL

#define CD_CMD_NONE	0xffff
#define CD_CMD_INIT_S	0x0ccc
#define CD_CMD_ABORT_S	0x0ddd
#define CD_CMD_GETTD0_S	0x0f14
#define CD_CMD_PAUSE_S	0x0fff

/* MMIO register pointers (.data 0x8004F5A0..0x8004F5C8) */
static volatile u_long *g_cdDelay = (volatile u_long *)0x1f801018;
static volatile u_long *g_comDelay = (volatile u_long *)0x1f801020;
static volatile u_char *g_cdReg0 = (volatile u_char *)0x1f801800;
static volatile u_char *g_cdReg1 = (volatile u_char *)0x1f801801;
static volatile u_char *g_cdReg2 = (volatile u_char *)0x1f801802;
static volatile u_char *g_cdReg3 = (volatile u_char *)0x1f801803;
static volatile u_long *g_dmaDpcr = (volatile u_long *)0x1f8010f0;
static volatile u_long *g_dmaDicr = (volatile u_long *)0x1f8010f4;
static volatile u_long *g_dma3Reg = (volatile u_long *)0x1f8010b0;
static volatile u_long *g_irqReg = (volatile u_long *)0x1f801070;

/* Driver state (.bss) */
static int g_cdIrqStat;
static int g_cdCmd;
static int g_cdSavedCmd;
static int g_cdCmdAck;
static int g_cdDmaBusy;
static u_char *g_cdStatBuf;
static u_char *g_cdParamBuf;
static u_char *g_cdTestResBuf;
static u_char *g_cdTestArgBuf;
static int g_cdReadCount;
static int g_cdDmaCount;
static u_char *g_cdReadPtr;
static u_char *g_cdCurDmaAddr;
static int g_cdMode;
static int g_cdSectorWords;
static int g_cdPad0;
static u_char *g_cdLocLBuf;
static u_char *g_cdTocBuf;
static u_char *g_cdIdBuf;
static u_char *g_cdIdErrBuf;
static u_char g_cdInt5Err1;
static u_char g_cdInt5Err2;
static u_char g_cdTnFirst;
static u_char g_cdTnLast;
static u_char g_cdTdTrack;
static volatile int g_cdInitFlag;
static volatile int g_cdBusyFlag;
static volatile int g_cdUnusedFlag;
static int g_cdPad1;
static u_char g_cdAudioReport[8];
static u_char g_cdLastStatus;
static u_char *g_cdLocPBuf;

static void cd_irq_int3(void);
static void cd_irq_int2(void);
static void cd_irq_int5(void);
static void cd_irq_int1(void);
static void cd_irq_int4(void);
static void cd_issue_seek(int is_seekl);
static void cd_int3_getlocl(void);
static void cd_int3_getlocp(void);
static void cd_int3_getstat(u_char stat);
static void cd_int3_getparam(void);
static void cd_int3_start_read(void);
static void cd_int1_read_sector(void);
static void cd_int1_stream_sector(void);
static void cd_int1_audio_report(u_char stat);
static void cd_int3_test(u_char stat);
static void cd_int3_mute(void);
static void cd_int3_setmode(void);
static void cd_int3_resume(void);
static void cd_int2_setsession(void);
static void cd_int3_gettd0(void);
static void cd_int3_gettn(void);
static void cd_int3_gettd(void);
static void cd_dma3_start(void *addr, int words);
static void cd_nop_error(void);
static void cd_clear_param(void);
static void cd_enable_irq(void);
static void cd_ack_irq(void);

/* 0x800326D0 */
void
cd_low_init(void)
{
	u_long tmp;

	g_cdInitFlag = 0;
	g_cdBusyFlag = 0;
	g_cdUnusedFlag = 0;
	g_irqReg[1] &= ~4UL;
	g_irqReg[1] &= ~8UL;
	g_irqReg[0] = ~4UL;
	g_irqReg[0] = ~8UL;
	*g_dmaDpcr = 0x00009099;
	tmp = *g_dmaDicr;
	tmp &= 0x00ffffff;
	tmp |= 0x88000000;
	*g_dmaDicr = tmp;
	g_cdSavedCmd = CD_CMD_NONE;
	g_cdCmd = CD_CMD_INIT_S;
	g_cdDmaBusy = 0;
	g_cdCmdAck = 0;
	cd_ack_irq();
	cd_enable_irq();
	g_irqReg[0] = ~4UL;
	g_irqReg[1] |= 4UL;
	g_irqReg[1] |= 8UL;
	ExitCriticalSection();
	g_cdCmd = CD_CMD_NONE;
}

/* 0x80033B38 */
void
cd_get_int5_err(u_char *e1, u_char *e2)
{
	*e1 = g_cdInt5Err1;
	*e2 = g_cdInt5Err2;
}

/* 0x80033B54 */
int
cd_cmd_seekp(u_char *loc)
{
	u_char st;

	switch (g_cdCmd) {
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb)
		g_cdSavedCmd = g_cdCmd;

	cd_clear_param();
	g_cdCmd = 0xf2;
	*g_cdReg0 = 0;
	*g_cdReg2 = loc[0];
	*g_cdReg2 = loc[1];
	*g_cdReg2 = loc[2];
	*g_cdReg1 = 2;
	return 1;
}

/* 0x80032460 */
int
cd_cmd_seekl(u_char *loc)
{
	u_char st;

	switch (g_cdCmd) {
	case 3:
	case 4:
	case 5:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb ||
	    g_cdCmd == 3 || g_cdCmd == 4 || g_cdCmd == 5)
		g_cdSavedCmd = g_cdCmd;

	cd_clear_param();
	g_cdCmd = 0xe2;
	*g_cdReg0 = 0;
	*g_cdReg2 = loc[0];
	*g_cdReg2 = loc[1];
	*g_cdReg2 = loc[2];
	*g_cdReg1 = 2;
	return 1;
}

/* 0x80033C6C */
int
cd_cmd_getlocl(u_char *buf)
{
	switch (g_cdCmd) {
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb)
		g_cdSavedCmd = g_cdCmd;

	g_cdLocLBuf = buf;
	*g_cdReg0 = 0;
	g_cdCmd = 0x10;
	*g_cdReg1 = 0x10;
	return 1;
}

/* 0x80033D24 */
int
cd_cmd_getlocp(u_char *buf)
{
	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb)
		g_cdSavedCmd = g_cdCmd;

	g_cdLocPBuf = buf;
	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x11;
	*g_cdReg1 = 0x11;
	return 1;
}

/* 0x80033D94 */
int
cd_cmd_getstat(u_char *buf)
{
	if (g_cdCmd != CD_CMD_NONE && g_cdCmd != 3) {
		*buf = g_cdLastStatus;
		return 0;
	}
	g_cdStatBuf = buf;
	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 1;
	*g_cdReg1 = 1;
	return 1;
}

/* 0x80033E10 */
int
cd_cmd_getparam(u_char *buf)
{
	if (g_cdCmd != CD_CMD_NONE)
		return 0;

	g_cdParamBuf = buf;
	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x0f;
	*g_cdReg1 = 0x0f;
	return 1;
}

/* 0x80033E78 */
int
cd_cmd_read(u_char count, void *buf, int mode)
{
	u_char st;

	if (g_cdCmd != CD_CMD_NONE || count == 0)
		return 0;

	g_cdDmaCount = count;
	g_cdReadCount = count;
	g_cdReadPtr = (u_char *)buf;
	g_cdMode = mode;
	g_cdCmdAck = 0;

	if ((mode & 0x10) != 0)
		g_cdSectorWords = 582;
	else if ((mode & 0x20) != 0)
		g_cdSectorWords = 585;
	else
		g_cdSectorWords = 512;

	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = mode & 0xff;
	g_cdCmd = 0xfe;
	*g_cdReg1 = 0x0e;
	return 1;
}

/* 0x80033F6C */
int
cd_cmd_read_stream(int mode)
{
	u_char st;

	if (g_cdCmd != CD_CMD_NONE)
		return 0;

	g_cdMode = mode;
	g_cdDmaBusy = 0;
	g_cdCmdAck = 0;

	if ((mode & 0x10) != 0)
		g_cdSectorWords = 582;
	else if ((mode & 0x20) != 0)
		g_cdSectorWords = 585;
	else
		g_cdSectorWords = 512;

	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = mode & 0xff;
	g_cdCmd = 0xee;
	*g_cdReg1 = 0x0e;
	return 1;
}

/* 0x80034048 */
int
cd_cmd_get_sector(void *buf)
{
	if (g_cdCmd != 0xeb && g_cdCmd != 0xe6 &&
	    g_cdSavedCmd != 0xeb && g_cdSavedCmd != 0xe6)
		return 0;
	if (g_cdDmaBusy != 0)
		return 0;

	g_cdDmaCount = 1;
	g_cdDmaBusy = 1;
	cd_clear_param();
	*g_cdReg0 = 0;
	(void)*g_cdReg0;
	*g_cdReg3 = 0;
	(void)*g_cdReg3;
	*g_cdReg0 = 0;
	*g_cdReg3 = 0x80;
	*g_cdDelay = 0x00020943;
	*g_comDelay = 0x0000132c;
	cd_dma3_start(buf, g_cdSectorWords);
	return 1;
}

/* 0x80034144 */
int
cd_cmd_setmode(int mode)
{
	u_char st;

	if (g_cdCmd != CD_CMD_NONE && g_cdCmd != 3)
		return 0;

	g_cdMode = mode;
	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = mode & 0xff;
	g_cdSavedCmd = g_cdCmd;
	g_cdCmd = 0x0e;
	*g_cdReg1 = 0x0e;
	return 1;
}

/* 0x800341FC */
int
cd_cmd_standby(void)
{
	if (g_cdCmd != CD_CMD_NONE)
		return 0;

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 7;
	*g_cdReg1 = 7;
	return 1;
}

/* 0x80034260 */
int
cd_cmd_pause(void)
{
	switch (g_cdCmd) {
	case 3:
	case 4:
	case 5:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb ||
	    g_cdCmd == 3 || g_cdCmd == 4 || g_cdCmd == 5)
		g_cdSavedCmd = g_cdCmd;

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 9;
	*g_cdReg1 = 9;
	return 1;
}

/* 0x80034348 */
int
cd_cmd_resume(void)
{
	u_char cmd;

	switch (g_cdSavedCmd) {
	case 0xe6:
		cmd = 0x06;
		break;
	case 0xeb:
		cmd = 0x1b;
		break;
	default:
		return 0;
	}

	g_cdCmd = 0x50;
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg1 = cmd;
	return 1;
}

/* 0x800343B8 */
int
cd_cmd_stop(void)
{
	switch (g_cdCmd) {
	case 3:
	case 4:
	case 5:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb ||
	    g_cdCmd == 3 || g_cdCmd == 4 || g_cdCmd == 5)
		g_cdSavedCmd = g_cdCmd;

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 8;
	*g_cdReg1 = 8;
	return 1;
}

/* 0x800344A0 */
int
cd_cmd_mute(void)
{
	switch (g_cdCmd) {
	case 3:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb || g_cdCmd == 3)
		g_cdSavedCmd = g_cdCmd;

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x0b;
	*g_cdReg1 = 0x0b;
	return 1;
}

/* 0x80034578 */
int
cd_cmd_demute(void)
{
	switch (g_cdCmd) {
	case 3:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb || g_cdCmd == 3)
		g_cdSavedCmd = g_cdCmd;

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x0c;
	*g_cdReg1 = 0x0c;
	return 1;
}

/* 0x80034650 */
int
cd_cmd_setvol(u_char *vol)
{
	if (g_cdCmd != CD_CMD_NONE)
		return 0;

	cd_clear_param();
	*g_cdReg0 = 2;
	*g_cdReg2 = vol[0];
	*g_cdReg3 = vol[1];
	*g_cdReg0 = 3;
	*g_cdReg1 = vol[2];
	*g_cdReg2 = vol[3];
	*g_cdReg3 = 0x20;
	return 1;
}

/* 0x80034700 */
int
cd_cmd_gettoc(u_char *buf)
{
	int i;
	u_char st;

	if (g_cdCmd != CD_CMD_NONE)
		return 0;
	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	g_cdTocBuf = buf;
	for (i = 0; i < 100; i++) {
		g_cdTocBuf[i * 3 + 0] = 0;
		g_cdTocBuf[i * 3 + 1] = 0;
		g_cdTocBuf[i * 3 + 2] = 0;
	}
	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x13;
	*g_cdReg1 = 0x13;
	return 1;
}

/* 0x800347C8 */
int
cd_cmd_setsession(int session, u_char *buf)
{
	int i;
	u_char st;

	if (g_cdCmd != CD_CMD_NONE)
		return 0;
	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	g_cdTocBuf = buf;
	for (i = 0; i < 100; i++) {
		g_cdTocBuf[i * 3 + 0] = 0;
		g_cdTocBuf[i * 3 + 1] = 0;
		g_cdTocBuf[i * 3 + 2] = 0;
	}
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = session & 0xff;
	g_cdCmd = 0x12;
	*g_cdReg1 = 0x12;
	return 1;
}

/* 0x800348A8 */
int
cd_cmd_forward(void)
{
	switch (g_cdCmd) {
	case 3:
	case 5:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 4;
	*g_cdReg1 = 4;
	return 1;
}

/* 0x80034950 */
int
cd_cmd_backward(void)
{
	switch (g_cdCmd) {
	case 3:
	case 4:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 5;
	*g_cdReg1 = 5;
	return 1;
}

/* 0x800349F0 */
int
cd_cmd_play(u_char track)
{
	switch (g_cdCmd) {
	case 4:
	case 5:
	case 0xe6:
	case 0xeb:
		if (g_cdCmdAck == 0)
			return 0;
		break;
	case 3:
	case CD_CMD_NONE:
		break;
	default:
		return 0;
	}

	cd_clear_param();
	*g_cdReg0 = 0;
	if (track != 0)
		*g_cdReg2 = track;
	else
		*g_cdReg2 = 0;
	g_cdCmd = 3;
	*g_cdReg1 = 3;
	return 1;
}

/* 0x80034AD8 */
int
cd_cmd_getid(u_char *id_buf, u_char *err_buf)
{
	if (g_cdCmd != CD_CMD_NONE && g_cdCmd != 3)
		return 0;

	g_cdIdBuf = id_buf;
	g_cdIdErrBuf = err_buf;
	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x1a;
	*g_cdReg1 = 0x1a;
	return 1;
}

/* 0x800325A0 */
int
cd_cmd_test(u_char *arg, u_char *res)
{
	u_char st;
	u_char rem;
	int i;

	if (g_cdCmd != CD_CMD_NONE)
		return 0;
	st = *g_cdReg0;
	if ((st & 8) != 8)
		return 0;

	g_cdTestResBuf = res;
	g_cdTestArgBuf = arg;
	rem = arg[1];
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = arg[0];
	i = 0;
	for (;;) {
		if (rem == 0)
			break;
		rem--;
		*g_cdReg2 = arg[i + 2];
		i++;
	}
	g_cdCmd = 0x19;
	*g_cdReg1 = 0x19;
	return 1;
}

/* 0x80034B4C */
int
cd_get_tn(u_char *first, u_char *last)
{
	if (g_cdCmd != CD_CMD_NONE)
		return 0;
	*first = g_cdTnFirst;
	*last = g_cdTnLast;
	return 1;
}

/* 0x80034B88 */
int
cd_get_audio_report(u_char *buf)
{
	int i;

	if (g_cdCmd != 3 && g_cdCmd != 4 && g_cdCmd != 5)
		return 0;
	for (i = 0; i < 8; i++)
		buf[i] = g_cdAudioReport[i];
	return 1;
}

/* 0x80032688 */
int
cd_irq_verifier1(void)
{
	int pad[4];
	u_char irq_type;
	u_char saved_idx;
	volatile int i;
	volatile int *p = 0;

	if ((g_irqReg[1] & 4) == 0)
		return 0;

	g_cdIrqStat = g_irqReg[0];
	if ((g_cdIrqStat & 4) == 0)
		return 0;

	saved_idx = *g_cdReg0 & 3;
	*g_cdReg0 = 1;
	irq_type = *g_cdReg3 & 7;
	g_irqReg[0] = ~4UL;

	switch (irq_type) {
	case 1:
		cd_irq_int1();
		break;
	case 2:
		cd_irq_int2();
		break;
	case 3:
		cd_irq_int3();
		break;
	case 4:
		cd_irq_int4();
		break;
	case 5:
		cd_irq_int5();
		break;
	default:
		break;
	}

	*g_cdReg0 = 1;
	*g_cdReg3 = 7;
	for (i = 0; i < 4; i++)
		*p = i;
	*g_cdReg0 = saved_idx;
	return 1;
}

/* 0x80034BD8 */
int
cd_irq_verifier2(void)
{
	u_long tmp;

	if ((g_irqReg[1] & 8) == 0)
		return 0;

	g_cdIrqStat = g_irqReg[0];
	if ((g_cdIrqStat & 8) == 0)
		return 0;

	g_irqReg[0] = ~8UL;
	tmp = *g_dmaDicr;
	tmp &= 0x00ffffff;
	tmp |= 0x88000000;
	*g_dmaDicr = tmp;
	g_cdDmaCount--;
	if (g_cdDmaCount == 0)
		DeliverEvent(CD_EVENT_CLASS, 0x10);
	g_cdDmaBusy = 0;
	return 1;
}

/* 0x80034C88 */
void
cd_irq_handler1(void)
{
	ReturnFromException();
}

/* 0x80034CA8 */
void
cd_irq_handler2(void)
{
	ReturnFromException();
}
/* 0x80033D60 */
static void
cd_enable_irq(void)
{
	*g_cdReg0 = 1;
	*g_cdReg2 = 0x1f;
}

/* 0x80033D84 */
static void
cd_ack_irq(void)
{
	volatile int i;
	volatile int *p = 0;

	*g_cdReg0 = 1;
	*g_cdReg3 = 0x1f;
	for (i = 0; i < 4; i++)
		*p = i;
}

/* 0x800327F8 */
static void
cd_irq_int3(void)
{
	u_char stat;

	if (g_cdCmd == 0x10) {
		cd_int3_getlocl();
		return;
	}
	if (g_cdCmd == 0x11) {
		cd_int3_getlocp();
		return;
	}

	stat = *g_cdReg1;
	g_cdLastStatus = stat;

	switch (g_cdCmd) {
	case 0xf2:
		cd_issue_seek(0);
		break;
	case 0xe2:
		cd_issue_seek(1);
		break;
	case 0xe6:
	case 0xeb:
	case 0xf6:
	case 0xfb:
		g_cdCmdAck = 1;
		break;
	case 0x03:
	case 0x04:
	case 0x05:
		g_cdCmdAck = 1;
		break;
	case 0x01:
		cd_int3_getstat(stat);
		break;
	case 0x0f:
		cd_int3_getparam();
		break;
	case 0xfe:
	case 0xee:
		cd_int3_start_read();
		break;
	case 0x50:
		cd_int3_resume();
		break;
	case 0x0b:
	case 0x0c:
		cd_int3_mute();
		break;
	case CD_CMD_GETTD0_S:
		cd_int3_gettd0();
		break;
	case 0x14:
		cd_int3_gettd();
		break;
	case 0x0e:
	case 0x17:
		cd_int3_setmode();
		break;
	case 0x13:
		cd_int3_gettn();
		break;
	case 0x19:
		cd_int3_test(stat);
		break;
	case 0x07:
	case 0x08:
	case 0x09:
	case 0x12:
	case 0x15:
	case 0x16:
	case 0x1a:
	case CD_CMD_INIT_S:
	case CD_CMD_ABORT_S:
	case CD_CMD_PAUSE_S:
		break;
	case CD_CMD_NONE:
		DeliverEvent(CD_EVENT_CLASS, 0x200);
		break;
	default:
		break;
	}
}

/* 0x80032AA8 */
static void
cd_irq_int2(void)
{
	u_char stat = *g_cdReg1;
	int i;

	if (g_cdCmd == 0x12) {
		cd_int2_setsession();
		return;
	}

	switch (g_cdCmd) {
	case 0x08:
	case 0x09:
	case 0x15:
	case 0x16:
		if (g_cdSavedCmd == 0xe6 || g_cdSavedCmd == 0xeb ||
		    g_cdSavedCmd == 3 || g_cdSavedCmd == 4 || g_cdSavedCmd == 5)
			g_cdSavedCmd = CD_CMD_NONE;
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x20);
		break;
	case CD_CMD_PAUSE_S:
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x20);
		break;
	case CD_CMD_ABORT_S:
		g_cdBusyFlag = 0;
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x8000);
		break;
	case CD_CMD_INIT_S:
		g_cdCmd = CD_CMD_NONE;
		g_cdInitFlag = 1;
		break;
	case 0x1a:
		g_cdIdBuf[0] = stat;
		for (i = 1; i < 8; i++)
			g_cdIdBuf[i] = *g_cdReg1;
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x20);
		break;
	case CD_CMD_NONE:
		DeliverEvent(CD_EVENT_CLASS, 0x200);
		break;
	default:
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x20);
		break;
	}
}

/* 0x80032C50 */
static void
cd_irq_int5(void)
{
	int pad[3];
	volatile int i;

	g_cdInt5Err1 = *g_cdReg1;
	g_cdInt5Err2 = *g_cdReg1;

	if (g_cdCmd == 0x1a) {
		g_cdIdErrBuf[0] = g_cdInt5Err1;
		g_cdIdErrBuf[1] = g_cdInt5Err2;
		for (i = 2; i < 4; i++)
			g_cdIdErrBuf[i] = *g_cdReg1;
		g_cdSavedCmd = CD_CMD_NONE;
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x8000);
	} else if (g_cdCmd == CD_CMD_INIT_S) {
		g_cdInitFlag = 2;
		g_cdCmd = CD_CMD_NONE;
	} else {
		g_cdBusyFlag = 0;
		g_cdCmd = g_cdSavedCmd;
		g_cdSavedCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x8000);
	}
}

/* 0x80032D80 */
static void
cd_irq_int1(void)
{
	u_char stat;

	stat = *g_cdReg1;
	g_cdLastStatus = stat;

	if (g_cdCmd == 0xf6 || g_cdCmd == 0xfb ||
	    g_cdSavedCmd == 0xf6 || g_cdSavedCmd == 0xfb) {
		cd_int1_read_sector();
	} else if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb ||
	           g_cdSavedCmd == 0xe6 || g_cdSavedCmd == 0xeb) {
		cd_int1_stream_sector();
	} else if (g_cdCmd == 3 || g_cdCmd == 4 || g_cdCmd == 5 ||
	           g_cdCmd == 9 || g_cdCmd == CD_CMD_NONE) {
		cd_int1_audio_report(stat);
	} else {
		DeliverEvent(CD_EVENT_CLASS, 0x200);
	}
}

/* 0x80032E60 */
static void
cd_irq_int4(void)
{
	if (g_cdCmd == 0xf6 || g_cdCmd == 0xfb ||
	    g_cdSavedCmd == 0xf6 || g_cdSavedCmd == 0xfb) {
		if (g_cdDmaCount >= 0)
			DeliverEvent(CD_EVENT_CLASS, 0x80);
		if (g_cdCmd == 0xf6 || g_cdCmd == 0xfb)
			g_cdCmd = CD_CMD_NONE;
		else
			g_cdSavedCmd = CD_CMD_NONE;
	}

	if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb ||
	    g_cdSavedCmd == 0xe6 || g_cdSavedCmd == 0xeb) {
		DeliverEvent(CD_EVENT_CLASS, 0x80);
		if (g_cdCmd == 0xe6 || g_cdCmd == 0xeb)
			g_cdCmd = CD_CMD_NONE;
		else
			g_cdSavedCmd = CD_CMD_NONE;
	}

	if (g_cdCmd == 3 || g_cdCmd == 4 || g_cdCmd == 5) {
		DeliverEvent(CD_EVENT_CLASS, 0x80);
		g_cdCmd = CD_CMD_NONE;
	} else if (g_cdCmd == CD_CMD_NONE) {
		DeliverEvent(CD_EVENT_CLASS, 0x200);
	} else {
		DeliverEvent(CD_EVENT_CLASS, 0x200);
	}
}

/* 0x80032FC0 */
static void
cd_issue_seek(int is_seekl)
{
	if (is_seekl == 0)
		g_cdCmd = 0x15;
	else
		g_cdCmd = 0x16;
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg1 = (u_char)g_cdCmd;
}

/* 0x80033014 */
static void
cd_int3_getlocl(void)
{
	int i;

	g_cdLocLBuf[0] = *g_cdReg1;
	g_cdLocLBuf[1] = *g_cdReg1;
	g_cdLocLBuf[2] = *g_cdReg1;
	for (i = 0; i < 5; i++)
		(void)*g_cdReg1;

	if (g_cdSavedCmd != CD_CMD_NONE) {
		g_cdCmd = g_cdSavedCmd;
		g_cdSavedCmd = CD_CMD_NONE;
	} else {
		g_cdCmd = CD_CMD_NONE;
	}
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x800330BC */
static void
cd_int3_getlocp(void)
{
	int i;

	for (i = 0; i < 8; i++)
		g_cdLocPBuf[i] = *g_cdReg1;

	if (g_cdSavedCmd != CD_CMD_NONE) {
		g_cdCmd = g_cdSavedCmd;
		g_cdSavedCmd = CD_CMD_NONE;
	} else {
		g_cdCmd = CD_CMD_NONE;
	}
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x80033138 */
static void
cd_int3_getstat(u_char stat)
{
	*g_cdStatBuf = stat;
	g_cdCmd = CD_CMD_NONE;
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x80033178 */
static void
cd_int3_getparam(void)
{
	int i;

	*g_cdParamBuf = *g_cdReg1;
	for (i = 0; i < 3; i++)
		(void)*g_cdReg1;
	g_cdCmd = CD_CMD_NONE;
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x800331D4 */
static void
cd_int3_start_read(void)
{
	cd_clear_param();
	*g_cdReg0 = 0;
	if ((g_cdMode & 0x100) == 0) {
		if (g_cdCmd == 0xfe)
			g_cdCmd = 0xf6;
		else
			g_cdCmd = 0xe6;
		*g_cdReg1 = 0x06;
	} else {
		if (g_cdCmd == 0xfe)
			g_cdCmd = 0xfb;
		else
			g_cdCmd = 0xeb;
		*g_cdReg1 = 0x1b;
	}
}

/* 0x80033264 */
static void
cd_int1_read_sector(void)
{
	if (g_cdReadCount > 0) {
		g_cdReadCount--;
		g_cdCurDmaAddr = g_cdReadPtr;
		cd_clear_param();
		*g_cdReg0 = 0;
		(void)*g_cdReg0;
		*g_cdReg3 = 0;
		(void)*g_cdReg3;
		*g_cdReg0 = 0;
		*g_cdReg3 = 0x80;
		*g_cdDelay = 0x00020943;
		*g_comDelay = 0x0000132c;
		cd_dma3_start(g_cdCurDmaAddr, g_cdSectorWords);
		g_cdReadPtr += g_cdSectorWords * 4;
		if (g_cdReadCount == 0) {
			cd_clear_param();
			*g_cdReg0 = 0;
			g_cdCmd = CD_CMD_PAUSE_S;
			*g_cdReg1 = 0x09;
		}
	} else if (g_cdReadCount == 0) {
		g_cdReadCount--;
	}
}

/* 0x80033394 */
static void
cd_int1_stream_sector(void)
{
	DeliverEvent(CD_EVENT_CLASS, 0x40);
}

/* 0x800333BC */
static void
cd_int1_audio_report(u_char stat)
{
	int i;

	g_cdAudioReport[0] = stat;
	for (i = 1; i < 8; i++)
		g_cdAudioReport[i] = *g_cdReg1;
	DeliverEvent(CD_EVENT_CLASS, 0x40);
}

/* 0x80033414 */
static void
cd_int3_test(u_char stat)
{
	int i;
	u_char rem;

	g_cdTestResBuf[0] = stat;
	rem = g_cdTestResBuf[1] - 1;
	i = 0;
	for (;;) {
		if (rem == 0)
			break;
		g_cdTestResBuf[i + 2] = *g_cdReg1;
		rem--;
		i++;
	}
	g_cdCmd = CD_CMD_NONE;
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x80033498 */
static void
cd_int3_mute(void)
{
	g_cdCmd = g_cdSavedCmd;
	g_cdSavedCmd = CD_CMD_NONE;
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x800334D8 */
static void
cd_int3_setmode(void)
{
	g_cdCmd = g_cdSavedCmd;
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x80033510 */
static void
cd_int3_resume(void)
{
	g_cdCmd = g_cdSavedCmd;
	g_cdSavedCmd = CD_CMD_NONE;
	DeliverEvent(CD_EVENT_CLASS, 0x20);
}

/* 0x80033550 */
static void
cd_int2_setsession(void)
{
	u_char st;

	st = *g_cdReg0;
	if ((st & 8) != 8) {
		cd_nop_error();
		return;
	}
	g_cdCmd = CD_CMD_GETTD0_S;
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = 0;
	*g_cdReg1 = 0x14;
}

/* 0x800335C4 */
static void
cd_int3_gettd0(void)
{
	g_cdTocBuf[0] = *g_cdReg1;
	g_cdTocBuf[1] = *g_cdReg1;
	cd_clear_param();
	*g_cdReg0 = 0;
	g_cdCmd = 0x13;
	*g_cdReg1 = 0x13;
}

/* 0x80033630 */
static void
cd_int3_gettn(void)
{
	u_char raw1, raw2;
	u_char st;
	u_char bcd;

	raw1 = *g_cdReg1;
	g_cdTdTrack = (raw1 >> 4) * 10;
	g_cdTdTrack += raw1 & 0x0f;
	g_cdTnFirst = g_cdTdTrack;
	raw2 = *g_cdReg1;
	g_cdTnLast = (raw2 >> 4) * 10;
	g_cdTnLast += raw2 & 0x0f;

	st = *g_cdReg0;
	if ((st & 8) != 8) {
		cd_nop_error();
		return;
	}

	bcd = (u_char)((u_char)((g_cdTdTrack / 10) << 4) + (g_cdTdTrack % 10));
	g_cdTdTrack++;
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = bcd;
	g_cdCmd = 0x14;
	*g_cdReg1 = 0x14;
}

/* 0x80033744 */
static void
cd_int3_gettd(void)
{
	u_char st;
	u_char bcd;

	if (g_cdTdTrack == g_cdTnLast + 2) {
		g_cdTocBuf[0] = *g_cdReg1;
		g_cdTocBuf[1] = *g_cdReg1;
	} else {
		g_cdTocBuf[3 * g_cdTdTrack - 3] = *g_cdReg1;
		g_cdTocBuf[3 * g_cdTdTrack - 2] = *g_cdReg1;
	}

	if (g_cdTdTrack > (u_int)(g_cdTnLast + 1)) {
		g_cdCmd = CD_CMD_NONE;
		DeliverEvent(CD_EVENT_CLASS, 0x20);
		return;
	}
	st = *g_cdReg0;
	if ((st & 8) != 8) {
		cd_nop_error();
		return;
	}
	bcd = (u_char)((u_char)((g_cdTdTrack / 10) << 4) + (g_cdTdTrack % 10));
	if (g_cdTdTrack == g_cdTnLast + 1)
		bcd = 0;
	g_cdTdTrack++;
	cd_clear_param();
	*g_cdReg0 = 0;
	*g_cdReg2 = bcd;
	g_cdCmd = 0x14;
	*g_cdReg1 = 0x14;
}

/* 0x800338DC */
static void
cd_dma3_start(void *addr, int words)
{
	u_long tmp;
	volatile u_long *p;

	tmp = *g_dmaDicr;
	tmp &= 0x00ffffff;
	tmp |= 0x00880000;
	*g_dmaDicr = tmp;
	tmp = *g_dmaDpcr;
	tmp |= 0x8000;
	*g_dmaDpcr = tmp;
	p = g_dma3Reg;
	*p++ = (u_long)addr;
	*p++ = (u_long)words | 0x10000;
	*p = 0x11000000;
}

/* 0x80033940 */
static void
cd_nop_error(void)
{
}

/* 0x80033948 */
static void
cd_clear_param(void)
{
	volatile int i;
	volatile int *p = 0;

	*g_cdReg0 = 1;
	*g_cdReg3 = 0x40;
	for (i = 0; i < 4; i++)
		*p = i;
}

