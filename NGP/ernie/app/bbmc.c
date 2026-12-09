/*
 * The 3G modem (the hardware info's flag 0x02), on UART2: its power and wake inputs, the
 * packets it sends (each answered at once), the registers it and the host read and write, and
 * the host's request 0x0a (commands 0x0a80-0x0a82). P3.2 low at the start says the modem is
 * there; P3.4 and P3.6 are its lines while it is on, P3.7 the host's line to it, P12.5 its
 * power for mode 1.
 */
#pragma sfr

#include <stddef.h>
#include <string.h>

#include "ernie.h"
#include "bbmc.h"
#include "board.h"
#include "charge.h"
#include "chip.h"
#include "config.h"
#include "handshake.h"
#include "host.h"
#include "input.h"
#include "kernel.h"
#include "nvsreq.h"
#include "power.h"
#include "powerwait.h"
#include "sleepfactor.h"
#include "state.h"
#include "task.h"
#include "task5.h"
#include "timer.h"
#include "uart.h"
#include "version.h"

#define BBMC_PORT		2	/* the UART */
/* USS-1002: no modem at all, only request 0x0a, which answers nothing */
#define BBMC_NONE		(BOARD_USS1001 && SOURCE_0104)

#define BBMC_START		0x5a	/* a packet's first byte */
#define BBMC_ANSWER_START	0xa5	/* an answer's */
#define BBMC_NVS_MODE		0x2e	/* bbmcRegs.r.mode in NVS area 1 */

/* the link timeout's timer: 0x00090206 gives it timer 0x13, its first RTC timer */
#if FW_SINCE(0x00090502)
#define BBMC_LINK_TIMER		TIMER(0x13)
#elif !FW_SINCE(0x00080502)
#define BBMC_LINK_TIMER		TIMER_RTC(0x14)	/* 0x00080307: 3 */
#else
#define BBMC_LINK_TIMER		TIMER_RTC_FIRST	/* 0x13 (0x00080504: 0x11) */
#endif

/* bbmcNvsDone's commands */
#define BBMC_NVS_LOAD		1	/* the mode was read at the start */
#define BBMC_NVS_SAVE		2	/* the host wrote the mode */
#define BBMC_NVS_WRITTEN	3

/* what a register lets a mode do (bbmcRegModes) */
#define BBMC_REG_WRITE		0
#define BBMC_REG_OR		1
#define BBMC_REG_READ_ONLY	3

extern unsigned char input2Bit0Get(void);
extern unsigned char input2Bit1Get(void);
extern void intp8Enable(int);

#if !BBMC_NONE
struct Bbmc bbmc;			/* the link */
#if SOURCE_0103
#define bbmcSavedMode	(bbmc.savedMode)
#define bbmcPackets	(bbmc.packets)
#define bbmcStatusSeen	(bbmc.statusSeen)
#define bbmcEventsSeen	(bbmc.eventsSeen)
#elif !FW_SINCE(0x00080307)
/* 0x00080003 and 0x00080302 keep no mode in NVS */
#else
static unsigned int bbmcSavedMode;	/* the mode as NVS holds it */
#if FW_SINCE(0x0100060B)
static unsigned char bbmcPackets;	/* the packets answered since the start */
static unsigned long bbmcStatusSeen;	/* the status bits set since the start */
static unsigned long bbmcEventsSeen;	/* and the events */
#endif
#endif
union BbmcRegs bbmcRegs;
#endif
struct HostRequest bbmcRequest;
#if !BBMC_NONE
static unsigned char bbmcRequestAnswer[0x20];
static unsigned char bbmcRequestData[0x20];
struct InputHandler bbmcInputHandlerPower;
struct InputHandler bbmcInputHandlerWake;

#if FW_SINCE(0x00080302)	/* 0x00080003's bbmcWriteRegs tests the registers itself */
/* a register's 2-bit right for each mode, at the shift bbmcModeShift gives */
static const unsigned char bbmcModeShift[5] = { 4, 0, 2, 6, 6 };
#if BOARD_BBMC
static const unsigned char bbmcRegModes[BBMC_REGS + 1] = {
#else
/* (0x00315200's without the last, unused, entry) */
static const unsigned char bbmcRegModes[BBMC_REGS] = {
#endif
#if FW_0302
	0x33, 0x33, 0x33, 0x30, 0x03, 0x03, 0x3c, 0x3c,	/* 0x00080302: register 1 too */
#else
	0x33, 0x03, 0x33, 0x30, 0x03, 0x03, 0x3c, 0x3c,
#endif
	0x31, 0x31, 0x31, 0x31, 0x31, 0x31, 0x31, 0x31,
#if FW_SINCE(0x00080503)
	0x30, 0x30, 0x30, 0x30, 0x3c, 0x00, 0x00, 0x00,
#else
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,	/* 0x00080502: no rights for 0x10-0x14 */
#endif
	0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x3c,
	0x3c, 0x3c, 0x3c, 0x3c, 0x0f,
};
#endif
#if !BOARD_BBMC
/* no modem: none of the zeros its registers are reset with */
#elif !FW_SINCE(0x00080503)
/* 0x00080502: bbmcPowerOff's zeros are its own, a 12- and a 10-byte array */
#else
static const unsigned char bbmcZero12[12] = { 0 };
#if FW_SINCE(0x01000104)
static const unsigned char bbmcZero16[16] = { 0 };
static const unsigned char bbmcZero2[2] = { 0 };
static const unsigned char bbmcZero4[4] = { 0 };
#else
/* before 0x01000104 the mode registers are 0x0e bytes, and bbmcStart's zeros its own */
static const unsigned char bbmcZero16[14] = { 0 };
#endif
#endif	/* BOARD_BBMC */
#endif	/* !BBMC_NONE */

/* the link's timeouts and handlers, the registers, request 0x0a and the inputs; the hardware
   info's flag 0x02 when P3.2 stays low */
void bbmcInit(void)
{
#if BBMC_NONE
	bbmcRequest.id = 0x0a;
	bbmcRequest.data = NULL;
	bbmcRequest.answer = NULL;
	bbmcRequest.size = 0x20;
	bbmcRequest.notify = bbmcRequestNotify;
	bbmcRequest.state = HOST_REQUEST_RECEIVE;
#else
	struct UartTimeout timeout;
	struct TimerHandler handler;
	unsigned char result;
	unsigned char level;

#if BOARD_BBMC_INIT_PULSE && FW_0302
	BOARD_BBMC_PULSE = 1;	/* 0x00080302: the pulse spans the setup */
#elif BOARD_BBMC_INIT_PULSE
	BOARD_BBMC_PULSE = 1;
	dly_tsk(0x39d);
#endif
	timeout.timer = 0;
	timeout.timeout = 1;
	timeout.flgid = 6;
	timeout.pattern = BBMC_EVENT_RECEIVE;
	if (uartSetTimeout(BBMC_PORT, &timeout))
		;
	handler.handler = bbmcPostRxTimeout;
	result = timerSetHandler(2, &handler);
	handler.handler = bbmcPostLinkTimeout;
	result = timerSetHandler(BBMC_LINK_TIMER, &handler);
	handler.handler = bbmcPostStart;
	result = timerSetHandler(TIMER_RTC(0x15), &handler);
#if FW_SINCE(0x00080302)	/* 0x00080003 has no mode timer */
	handler.handler = bbmcPostMode;
	result = timerSetHandler(TIMER_RTC(0x19), &handler);
#endif
	bbmc.lastSequence = 0;
	bbmc.repeats = 0;
	bbmc.rxLength = 0;
	bbmc.pending = 0;
	bbmc.transition = 0;
	bbmc.state = 1;
#if FW_SINCE(0x0100060B)
	bbmcPackets = 0;
	bbmcStatusSeen = 0;
	bbmcEventsSeen = 0;
#endif
	bbmcRegsInit();
	bbmcRequest.id = 0x0a;
	bbmcRequest.data = bbmcRequestData;
	bbmcRequest.answer = bbmcRequestAnswer;
	bbmcRequest.size = sizeof(bbmcRequestData);
	bbmcRequest.notify = bbmcRequestNotify;
	bbmcRequest.state = HOST_REQUEST_RECEIVE;
	bbmcInputHandlerPower.type = 1;
	bbmcInputHandlerPower.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	bbmcInputHandlerPower.handler = bbmcPostPower;
	bbmcInputHandlerWake.type = 1;
	bbmcInputHandlerWake.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	bbmcInputHandlerWake.handler = bbmcPostWake;
#if !BOARD_BBMC
	/* no modem to power down or detect */
#elif FW_0302
	/* no modem detection */
	dly_tsk(0x2ee);
	BOARD_BBMC_PULSE = 0;
#elif BOARD_102603 && !(HW_102603 && !FW_SINCE(0x00090006))
	BOARD_BBMC_PULSE = 0;
	/* the modem taken as there whenever the board says it detects one */
	if (configGet()->board.bits.bbmcDetect)
		setHardwareInfoFlags(0x02);
#else
	BOARD_BBMC_PULSE = 0;
#if HW_102603	/* 0x00080502: the modem's line read whatever the board says */
	{
#else
	if (configGet()->board.bits.bbmcDetect) {
#endif
		level = BOARD_BBMC_DETECT;
		dly_tsk(1);
		if (BOARD_BBMC_DETECT == level && level == 0)
			setHardwareInfoFlags(0x02);
	}
#endif
#endif	/* BBMC_NONE */
}

unsigned char bbmcPowerOn(void)
{
#if !BOARD_BBMC
	return 0;
#else
	uart2Open();
#if FW_SINCE(0x00090502)
	switch (bbmc.state) {
	case 3:
		break;
	case 4:
		task6SetFlag(6, BBMC_EVENT_MODE);
		break;
	default:
#if FW_SINCE(0x01000104)
		timerStart(BBMC_LINK_TIMER, 5000);
#else
		timerStart(BBMC_LINK_TIMER, TIMER_RTC_TICKS(0x28));
#endif
		timerStart(TIMER_RTC(0x15), TIMER_RTC_TICKS(0xa0));
		break;
	}
#else
	if (bbmc.state != 3) {
		timerStart(BBMC_LINK_TIMER, TIMER_RTC_TICKS(0x28));
		timerStart(TIMER_RTC(0x15), TIMER_RTC_TICKS(0xa0));
	}
#endif
#if FW_SINCE(0x01000104)
	bbmc.repeats = 0;
	bbmc.lastSequence = 0xff;
#endif
	return 0;
#endif
}

/* the lines low, the link closed, the registers of the mode and the events cleared, and the
   status for the system state */
unsigned char bbmcPowerOff(void)
{
#if !BOARD_BBMC
	return 0;
#else
#if FW_0302
	unsigned char bbmcZero12[12] = { 0 };
#elif !FW_SINCE(0x00080503)
	unsigned char bbmcZero12[12] = { 0 };
	unsigned char bbmcZero10[10] = { 0 };
#endif

	BOARD_BBMC_LINE1 = 0;
	BOARD_BBMC_LINE1_MODE = 0;
	BOARD_BBMC_LINE2 = 0;
	BOARD_BBMC_LINE2_MODE = 0;
#if FW_SINCE(0x00090502)
	uart2Close(0);
#else
	uart2Close();
#endif
#if FW_SINCE(0x01000104)
	bbmc.state = 1;
	bbmc.transition = 0;
#endif
	timerStop(BBMC_LINK_TIMER);
	timerStop(TIMER_RTC(0x15));
	bbmcWriteRegs(3, 1, bbmcZero12, BBMC_WRITE_RESET);
#if FW_0302
	/* 0x00080302 leaves the mode registers */
#elif FW_SINCE(0x01000104)
	bbmcWriteRegs(6, 0x10, bbmcZero16, BBMC_WRITE_RESET);
#elif !FW_SINCE(0x00080503)
	bbmcWriteRegs(6, 0x0a, bbmcZero10, BBMC_WRITE_RESET);
#else
	bbmcWriteRegs(6, 0x0e, bbmcZero16, BBMC_WRITE_RESET);
#endif
	bbmcWriteRegs(0x18, 0x0c, bbmcZero12, BBMC_WRITE_RESET);
#if FW_0302
	bbmcSetStatus(0x02);
#elif !FW_SINCE(0x01000104)
	bbmcSetStatus(0x22);
#else
	switch (stateGet()) {
	case 0x0004:
	case 0x8004:
		bbmcSetStatus(0);
		break;
	case 0x0008:
	case 0x8008:
		if (chargeBatteryLevel9())
			bbmcSetStatus(0xa0);
		else
			bbmcSetStatus(0x22);
		break;
	case 0x0020:
	case 0x8020:
	default:
		bbmcSetStatus(0x22);
		break;
	}
#endif
	return 0;
#endif
}

/* the lines as inputs, and the state for the mode set */
unsigned char bbmcStart(void)
{
#if !BOARD_BBMC
	return 0;
#else
#if FW_SINCE(0x01000104)
	BOARD_BBMC_LINE1_MODE = 1;
	BOARD_BBMC_LINE2_MODE = 1;
	bbmcWriteRegs(6, 2, bbmcZero2, BBMC_WRITE_SET);
	bbmcWriteRegs(8, 4, bbmcZero4, BBMC_WRITE_RESET);
#if FW_SINCE(0x0100060B)
	bbmcPackets = 0;
	bbmcStatusSeen = 0;
	bbmcEventsSeen = 0;
#endif
#else
	unsigned char zero2[2] = { 0 };
	unsigned char zero4[4] = { 0 };

	BOARD_BBMC_LINE1_MODE = 1;
	BOARD_BBMC_LINE2_MODE = 1;
	bbmcWriteRegs(6, 2, zero2, BBMC_WRITE_SET);
	bbmcWriteRegs(8, 4, zero4, BBMC_WRITE_RESET);
#endif
#if FW_0302
	/* 0x00080302: no mode 6 */
	if (bbmcRegs.r.mode == 1) {
		BOARD_BBMC_POWER = 1;
		bbmc.state = 3;
		timerStart(TIMER_RTC(0x19), TIMER_RTC_TICKS(0x14));
	} else {
		bbmc.state = 2;
	}
#else
	switch (bbmcRegs.r.mode) {
#if FW_SINCE(0x00090502)
	case 1:
		BOARD_BBMC_POWER = 1;
#if FW_SINCE(0x01000104)
		bbmc.state = 3;
#endif
		powerSleep(100);
		timerStart(TIMER_RTC(0x19), TIMER_RTC_TICKS(0x14));
		break;
	case 6:
	case 7:
		bbmc.state = 4;
		break;
#else
	/* mode 6 as mode 1 without the line */
	case 1:
		BOARD_BBMC_POWER = 1;
	case 6:
		bbmc.state = 3;
		timerStart(TIMER_RTC(0x19), TIMER_RTC_TICKS(0x14));
		break;
#endif
	default:
		bbmc.state = 2;
		break;
	}
#endif	/* FW_0302 */
	return 0;
#endif
}

#if !BBMC_NONE
unsigned char bbmcSetOff(void)
{
	bbmc.state = 1;
	return 0;
}

void bbmcStop(void)
{
#if !FW_SINCE(0x00080302)	/* 0x00080003's status and mode */
	bbmcSetStatus(0x10);
	bbmcSetModeActive(2);
#else
	bbmcSetStatus(2);
	bbmcSetModeActive(0x0200);
#endif
	bbmc.state = 1;
}

void bbmcWake(void)
{
#if !FW_SINCE(0x00080302)
	bbmcSetModeActive(2);
#else
	bbmcSetModeActive(0x0200);
#endif
	if (input2Bit0Get())
		bbmc.state = 2;
}

void bbmcSignal4(void)
{
	bbmcSetEvents(4);
}

void bbmcSignal8(void)
{
	bbmcSetEvents(8);
}

#if FW_SINCE(0x00080302)	/* not in 0x00080003 */
/* the mode in effect as 1-4 (modes 1, 2, 6 and 7), else 0 */
unsigned char bbmcGetMode(void)
{
	switch (bbmcRegs.r.modeActive) {
	case 1:
		return 1;
	case 2:
		return 2;
#if !FW_0302	/* 0x00080302: no mode 6 */
	case 6:
		return 3;
#endif
#if FW_SINCE(0x00090502)
	case 7:
		return 4;
#endif
	}
	return 0;
}
#endif

#if FW_SINCE(0x00090502)
unsigned char bbmcIsOn(void)
{
	switch (bbmc.state) {
	case 2:
	case 3:
	case 4:
		return 1;
	}
	return 0;
}
#endif

#endif	/* !BBMC_NONE */

#if FW_SINCE(0x01000104)
unsigned char bbmcModeIsNone(void)
{
#if BBMC_NONE
	return 0;
#else
	return bbmcRegs.r.modeActive == 0;
#endif
}
#endif

/* event flag 6's events */
unsigned char bbmcEvent(FLGPTN ptn)
{
#if !FW_SINCE(0x00080302)
	/* 0x00080003: the request, and nothing for the state's change */
	if (ptn & BBMC_EVENT_REQUEST)
		bbmcRequestRun();
	if (ptn & BBMC_EVENT_STATE)
		;
	return 0;
#elif !BOARD_BBMC && !FW_SINCE(0x00090502)
	/* 0x00315200's 0x00090206: the request, and the state's change still writes the modem's
	   registers */
	if (ptn & BBMC_EVENT_REQUEST)
		bbmcRequestRun();
	if (ptn & BBMC_EVENT_STATE) {
		unsigned long zero;
		unsigned int state;

		zero = 0;
		state = stateGet();
		switch (state) {
		case 0x0020:
		case 0x8020:
			break;
		case 0x0004:
		case 0x8004:
			bbmcWriteRegs(8, 4, (unsigned char *)&zero, BBMC_WRITE_RESET);
			break;
		}
	}
	return 0;
#elif SOURCE_0103
	/* USS-1001: no modem; the state's change still makes the modem's device ready */
	if (ptn & BBMC_EVENT_STATE) {
		switch (stateGet()) {
		case 0x8002:
			bbmcInit();
			powerReady(6);
			break;
		case 0x8004:
		case 0x8008:
		case 0x8020:
			powerReady(6);
			break;
		}
	}
	if (ptn & BBMC_EVENT_REQUEST)
		bbmcRequestRun();
	return 0;
#elif !BOARD_BBMC
	if (ptn & BBMC_EVENT_REQUEST)
		bbmcRequestRun();
	return 0;
#else
#if FW_SINCE(0x01000104)
	STATE_TRANSITION_EVENT
#endif
	if (ptn & BBMC_EVENT_POWER) {
		unsigned char level;

		level = input2Bit0Get();
#if FW_SINCE(0x01000104)
		if (level != 0) {
			if (bbmc.state == 1 || stateGet() == 0x0004)
				powerDeviceSetPending(0x0200);
			else
				bbmcPowerOn();
		} else {
			if (bbmc.state == 1)
				;
			bbmcPowerOff();
		}
#else
		/* before 0x01000104 the modem's power line powers the link on and off itself */
		if (level != 0) {
			if (bbmc.state == 1) {
				BOARD_BBMC_LINE1_MODE = 1;
				BOARD_BBMC_LINE2_MODE = 1;
				bbmc.state = 2;
			}
			bbmcPowerOn();
		} else {
			if (bbmc.state == 1)
				;
			else
				bbmc.state = 1;
			bbmcPowerOff();
		}
#endif
	}
	if (ptn & BBMC_EVENT_MODE) {
		unsigned int mode;

#if FW_0302
		/* 0x00080302: mode 1 always, and no status */
		mode = 1;
		BOARD_BBMC_POWER = 0;
		bbmcWriteRegs(6, 2, (unsigned char *)&mode, BBMC_WRITE_RESET);
#else
		mode = bbmcRegs.r.mode;
		BOARD_BBMC_POWER = 0;
#if FW_SINCE(0x00090502)
		if (mode == 7)
			mode = 1;
#endif
		bbmcWriteRegs(6, 2, (unsigned char *)&mode, BBMC_WRITE_RESET);
		bbmcSetStatus(0x41);
#endif
	}
	if (ptn & BBMC_EVENT_WAKE) {
		unsigned char level;

		level = input2Bit1Get();
		if (level == 0 && bbmc.state != 1)
			bbmcSetStatus(4);
	}
	if (ptn & BBMC_EVENT_RECEIVE)
		bbmcReceive();
	if (ptn & BBMC_EVENT_RX_TIMEOUT)
		bbmc.rxLength = 0;
#if FW_SINCE(0x00090502)
	if (ptn & BBMC_EVENT_LINK_TIMEOUT) {
		if (stateGet() == 0x0008) {
			uart2Close(1);
			intp8Enable(1);
		}
	}
#else
	if (ptn & BBMC_EVENT_LINK_TIMEOUT)
		;
#endif
	if (ptn & BBMC_EVENT_START)
		;
#if !FW_SINCE(0x00090502)
	/* 0x00090206 runs the request before the state's change, and has no resume */
	if (ptn & BBMC_EVENT_REQUEST)
		bbmcRequestRun();
#if FW_0302
	if (ptn & BBMC_EVENT_STATE)
		;
#else
	if (ptn & BBMC_EVENT_STATE) {
		unsigned long zero;
		unsigned int state;

		zero = 0;
		state = stateGet();
		switch (state) {
		case 0x0020:
		case 0x8020:
			break;
		case 0x0004:
		case 0x8004:
			bbmcWriteRegs(8, 4, (unsigned char *)&zero, BBMC_WRITE_RESET);
			break;
		}
	}
#endif
	return 0;
#else
	if (ptn & BBMC_EVENT_RESUME) {
		intp8Enable(0);
		uart2Open();
#if FW_SINCE(0x01000104)
		timerStart(BBMC_LINK_TIMER, 5000);
#else
		timerStart(BBMC_LINK_TIMER, TIMER_RTC_TICKS(0x28));
#endif
	}
#endif
#if !FW_SINCE(0x01000104) && FW_SINCE(0x00090502)
	/* before 0x01000104 the states and their transitions are handled alike, and the mode's
	   status and events cleared off; 0x00090804 leaves the transition flag set */
	if (ptn & BBMC_EVENT_STATE) {
		unsigned long zero;
		unsigned int state;

		zero = 0;
		state = stateGet();
		switch (state) {
		case 0x0020:
		case 0x8020:
			if (bbmcIsOn())
				uart2Open();
#if FW_SINCE(0x00090903)
			bbmc.transition = 0;
#endif
			break;
		case 0x0008:
		case 0x8008:
			if (bbmcIsOn()) {
				uart2Close(1);
				intp8Enable(1);
				if (P7.4)
					task6SetFlag(6, BBMC_EVENT_RESUME);
#if FW_SINCE(0x00090903)
				bbmc.transition = 0;
#endif
			}
			break;
		case 0x0004:
		case 0x8004:
			bbmcWriteRegs(8, 4, (unsigned char *)&zero, BBMC_WRITE_RESET);
#if FW_SINCE(0x00090903)
			bbmc.transition = 0;
#endif
			break;
		}
	}
#elif FW_SINCE(0x0100060B)
	/* the power sequences' part 6 (task6SetFlag(6, BBMC_EVENT_STATE), powerWait): the modem
	   started at a power on, and the part reported ready */
	if (ptn & BBMC_EVENT_STATE) {
		switch (stateGet()) {
		case 0x8002:
			bbmcInit();
			powerReady(6);
			break;
		case 0x0020:
			break;
		case 0x8020:
			if (bbmcIsOn())
				uart2Open();
			bbmc.transition = 0;
			powerReady(6);
			break;
		case 0x0008:
			if (bbmcRegs.r.events != 0) {
				STATE_TRANSITION(8);
				bbmc.transition = 1;
			}
			break;
		case 0x8008:
			if (bbmcIsOn()) {
				timerStart(BBMC_LINK_TIMER, 5000);
				bbmc.transition = 0;
			}
			powerReady(6);
			break;
		case 0x0004:
			break;
		case 0x8004:
			bbmcPowerOff();
			powerReady(6);
			break;
		}
	}
#elif FW_SINCE(0x01000104)
	if (ptn & BBMC_EVENT_STATE) {
		unsigned int state;

		state = stateGet();
		switch (state) {
		case 0x0020:
			break;
		case 0x8020:
			if (bbmcIsOn())
				uart2Open();
			bbmc.transition = 0;
			break;
		case 0x0008:
			if (bbmcRegs.r.events != 0) {
				STATE_TRANSITION(8);
				bbmc.transition = 1;
			}
			break;
		case 0x8008:
			if (bbmcIsOn()) {
				uart2Close(1);
				intp8Enable(1);
				if (P7.4)
					task6SetFlag(6, BBMC_EVENT_RESUME);
				bbmc.transition = 0;
			}
			break;
		case 0x0004:
			break;
		case 0x8004:
			bbmcPowerOff();
			break;
		}
	}
#endif
#if FW_SINCE(0x00090502)
	if (ptn & BBMC_EVENT_REQUEST)
		bbmcRequestRun();
	return 0;
#endif
#endif	/* BOARD_BBMC */
}

#if FW_SINCE(0x0100060B)
/* host command 0x0a00: bbmcGetInfo's; USS-1001's answers nothing, status 2 */
unsigned char hostCommand0a00(unsigned char *out, unsigned char *length)
{
#if SOURCE_0103
	*length = 0;
	return 2;
#else
	bbmcGetInfo(out);
	*length = sizeof(struct BbmcInfo);
	return 0;
#endif
}
#endif

#if !BBMC_NONE
/* a packet in or out (prints nothing) */
void bbmcTrace(const char *name, unsigned char *packet)
{
#if FW_SINCE(0x01040000)
	unsigned char i;
	unsigned char length;
#else
	int i;
	int length;
#endif

	length = ((struct BbmcPacket *)packet)->length + 2;
	for (i = 0; i < length; i++)
		;
}

/* takes in the bytes received; a packet complete and whole is answered */
void bbmcReceive(void)
{
	unsigned char count;
	unsigned char read;
	unsigned char status;

	count = uartReceived(BBMC_PORT) < 0x20 - bbmc.rxLength ? uartReceived(BBMC_PORT) :
								 0x20 - bbmc.rxLength;
	while (count != 0) {
		if (bbmc.rxLength == 0) {
			count -= uartRead(BBMC_PORT, &bbmc.rx.start, 1);
			if (bbmc.rx.start == BBMC_START) {
				bbmc.rxLength = 1;
				timerStart(2, 0x25);
			}
		} else {
			read = uartRead(BBMC_PORT, (unsigned char *)&bbmc.rx + bbmc.rxLength, count);
			bbmc.rxLength += read;
			count -= read;
			if (read != 0 && (bbmc.rx.length < 3 || bbmc.rx.length >= 0x1f)) {
				bbmc.rxLength = 0;
				timerStop(2);
			}
			if (count != 0) {
				uartFlush(BBMC_PORT);
				count = 0;
			}
		}
		if (bbmc.rxLength >= 5 && bbmc.rx.length + 2 == bbmc.rxLength) {
			timerStop(2);
#if FW_SINCE(0x01000104)
			timerStart(BBMC_LINK_TIMER, 5000);
			bbmcTrace("RX", (unsigned char *)&bbmc.rx);
			if (bbmc.rx.data[bbmc.rx.length - 3] == bbmcChecksum((unsigned char *)&bbmc.rx)) {
				if (bbmc.rx.sequence == bbmc.lastSequence) {
					if (++bbmc.repeats >= 4) {
						bbmcAddStatus(0x0100);
						bbmc.repeats = 0;
					}
				} else {
					bbmc.lastSequence = bbmc.rx.sequence;
					bbmc.repeats = 0;
				}
#else
			/* before 0x01000104 a packet is answered whatever its checksum and its
			   repeats */
			timerStart(BBMC_LINK_TIMER, TIMER_RTC_TICKS(0x28));
			bbmcTrace("RX", (unsigned char *)&bbmc.rx);
			if (bbmc.rx.data[bbmc.rx.length - 3] == bbmcChecksum((unsigned char *)&bbmc.rx))
				;
			if (bbmc.rx.sequence == bbmc.lastSequence) {
				if (++bbmc.repeats >= 4)
					;
			} else {
				bbmc.lastSequence = bbmc.rx.sequence;
				bbmc.repeats = 0;
			}
			{
#endif
#if FW_SINCE(0x0100060B)
				bbmcPackets++;
#endif
				bbmc.tx.start = BBMC_ANSWER_START;
				bbmc.tx.command = bbmc.rx.command;
				bbmc.tx.sequence = bbmc.rx.sequence;
				bbmc.tx.length = 4;
				switch (bbmc.rx.command) {
				case 0x00:
					status = bbmcCommandVersion(&bbmc.rx, &bbmc.tx);
					break;
				case 0x01:
					status = bbmcCommandHardwareInfo(&bbmc.rx, &bbmc.tx);
					break;
				case 0x02:
					status = bbmcCommandNone(&bbmc.rx, &bbmc.tx);
					break;
				case 0x10:
					status = bbmcCommandWrite(&bbmc.rx, &bbmc.tx);
					break;
				case 0x11:
					status = bbmcCommandRead(&bbmc.rx, &bbmc.tx);
					break;
				case 0x20:
					status = bbmcCommandEcho20(&bbmc.rx, &bbmc.tx);
					break;
				case 0x21:
					status = bbmcCommandEcho21(&bbmc.rx, &bbmc.tx);
					break;
				default:
					status = 0xfe;
					break;
				}
				bbmc.tx.status = status;
				bbmc.tx.data[bbmc.tx.length - 4] = bbmcChecksum((unsigned char *)&bbmc.tx);
				uartWrite(BBMC_PORT, (unsigned char *)&bbmc.tx, bbmc.tx.length + 2);
				bbmcTrace("TX", (unsigned char *)&bbmc.tx);
			}
			bbmc.rxLength = 0;
			bbmc.lastSequence = bbmc.rx.sequence;
			memset(&bbmc.rx, 0, 5);
		}
	}
}

/* the XOR of a packet's bytes before its checksum */
unsigned char bbmcChecksum(unsigned char *packet)
{
	unsigned char sum;
	unsigned char count;

	sum = 0;
	count = ((struct BbmcPacket *)packet)->length + 2 - 1;
	while (count--) {
		sum ^= *packet;
		packet++;
	}
	return sum;
}

unsigned char bbmcCommandVersion(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
#if FW_0302	/* no version.c: the version block as it is */
	memcpy(&answer->data[0], appVersionInfo.version, 4);
#else
	getErnieVersion(&answer->data[0]);
#endif
	answer->length += 4;
	return 0;
}

unsigned char bbmcCommandHardwareInfo(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
#if FW_0302
	memcpy(&answer->data[0], appVersionInfo.hardwareInfo, 4);
#else
	getHardwareInfo(&answer->data[0]);
#endif
	answer->length += 4;
	return 0;
}

unsigned char bbmcCommandNone(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
	return 0;
}

/* data[0] the first register, data[1] the count, then the values */
unsigned char bbmcCommandWrite(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
	unsigned char result;

	if (packet->length < 6)
		return 0xfd;
	result = bbmcWriteRegs(packet->data[0], packet->data[1], &packet->data[2],
			       BBMC_WRITE_MODEM);
	return result != 0 ? 0 : 0xfd;
}

/* data[0] the first register, data[1] the count; the status and the events read stay */
unsigned char bbmcCommandRead(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
	unsigned char result;

	if (packet->length < 5)
		return 0xfd;
	result = bbmcReadRegs(packet->data[0], packet->data[1], &answer->data[0], 1);
	answer->length += result;
	return result != 0 ? 0 : 0xfd;
}

unsigned char bbmcCommandEcho20(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
#if !FW_SINCE(0x00080302)	/* 0x00080003 refuses it */
	return 0xfe;
#else
	answer->length++;
	answer->data[0] = packet->data[0];
	return 0;
#endif
}

unsigned char bbmcCommandEcho21(struct BbmcPacket *packet, struct BbmcAnswer *answer)
{
#if !FW_SINCE(0x00080302)	/* 0x00080003 refuses it */
	return 0xfe;
#else
	answer->length++;
	answer->data[0] = packet->data[0];
	return 0;
#endif
}

#if FW_SINCE(0x00080307)	/* 0x00080003 and 0x00080302 keep no mode in NVS */
/* the mode's reads and writes in NVS: 0xffff read becomes 0, and a mode the host set is
   saved */
void bbmcNvsDone(unsigned char command, unsigned char result)
{
	unsigned char ret;

	switch (command) {
	case BBMC_NVS_LOAD:
		if (result != 0)
			;
		if (bbmcRegs.r.mode == 0xffff) {
			bbmcRegs.r.mode = 0;
			ret = nvsJobWrite(BBMC_NVS_MODE, 2, (unsigned char *)&bbmcRegs.r.mode, 1,
					  BBMC_NVS_WRITTEN, bbmcNvsDone);
			if (ret != 0)
				;
		}
		break;
	case BBMC_NVS_SAVE:
		if (result != 0)
			;
		if (bbmcSavedMode != bbmcRegs.r.mode) {
			bbmcSavedMode = bbmcRegs.r.mode;
			ret = nvsJobWrite(BBMC_NVS_MODE, 2, (unsigned char *)&bbmcSavedMode, 1,
					  BBMC_NVS_WRITTEN, bbmcNvsDone);
			if (ret != 0)
				;
		}
		break;
	case BBMC_NVS_WRITTEN:
		if (result != 0)
			;
		break;
	}
}
#endif

#if FW_SINCE(0x0100060B) && !SOURCE_0103
/* host command 0x0a00 and serial command 0x01d0 (not on USS-1001): the link's state, the modem's lines (P12.6,
   P3.4, P3.2, P7.4, P3.6, P14.3), the packets answered, the registers' mode and version, the
   status and events seen */
void bbmcGetInfo(unsigned char *out)
{
	struct BbmcInfo *info;

	info = (struct BbmcInfo *)out;
	info->state = bbmc.state;
	info->lines.value = 0;
	info->lines.bits.p126 = BOARD_INPUT2_BIT0_PIN;	/* the fat's pins; 0x00801000's others */
	info->lines.bits.p34 = BOARD_BBMC_LINE1;
	info->lines.bits.p32 = BOARD_BBMC_DETECT;
	info->lines.bits.p74 = BOARD_MONITOR6_PIN;
	info->lines.bits.p36 = BOARD_BBMC_LINE2;
	info->lines.bits.p143 = BOARD_BBMC_LINE3;
	info->packets = bbmcPackets;
	info->lastSequence = bbmc.lastSequence;
	info->modeActive = bbmcRegs.r.modeActive;
	info->version = bbmcRegs.r.version;
	info->reg14 = bbmcRegs.byte[0x14];
	memcpy(info->regs1c, &bbmcRegs.byte[0x1c], sizeof(info->regs1c));
	info->statusSeen = bbmcStatusSeen;
	info->eventsSeen = bbmcEventsSeen;
}
#endif

void bbmcRegsInit(void)
{
#if !FW_SINCE(0x00080302)
	/* 0x00080003: no id, no size, no mode from NVS; register 0x12 0xff */
	memset(&bbmcRegs, 0, BBMC_REGS);
	bbmcRegs.byte[0x12] = 0xff;
#else
#if !FW_0302
	unsigned char result;
#endif

	memset(&bbmcRegs, 0, BBMC_REGS);
#if FW_SINCE(0x01000104)
	bbmcRegs.r.id = 5;
#elif FW_SINCE(0x00090006)
	bbmcRegs.r.id = 3;
#elif FW_0302
	bbmcRegs.r.id = 0;
#else
	bbmcRegs.r.id = 1;
#endif
#if FW_0302
	bbmcRegs.r.reserved1 = 2;
	bbmcRegs.r.size = BBMC_REGS;
#else
	bbmcRegs.r.reserved1 = 0;
	bbmcRegs.r.size = BBMC_REGS;
	result = nvsJobRead(BBMC_NVS_MODE, 2, (unsigned char *)&bbmcRegs.r.mode, 1, BBMC_NVS_LOAD,
			    bbmcNvsDone);
	if (result != 0)
		;
#endif
#endif
}

#if !FW_SINCE(0x00080302)
/* 0x00080003's: registers 8-0x0f (the status and the events) ORed by the modem's and the
   firmware's writes, set by the resets' and left by the host's, the others written; a write
   of 6-7 (the mode in effect) sets status bit 0 for a mode in 0x01ff, else bit 1 for one in
   0xfe00 */
unsigned char bbmcWriteRegs(unsigned char reg, unsigned char count, unsigned char *values,
			    unsigned char mode)
{
	unsigned char result;
	unsigned char changed;
	STATE_TRANSITION_EVENT

	changed = 0;
	if (reg + count >= BBMC_REGS + 1) {
		if (reg >= BBMC_REGS + 1)
			return 0;
		count = BBMC_REGS - reg;
	}
	result = count;
	while (count--) {
		if (reg >= 8 && reg < 0x10) {
			if (mode == BBMC_WRITE_MODEM || mode == BBMC_WRITE_SET)
				bbmcRegs.byte[reg] |= *values;
			else if (mode == BBMC_WRITE_RESET)
				bbmcRegs.byte[reg] = *values;
			else if (mode == BBMC_WRITE_HOST)
				;
		} else {
			bbmcRegs.byte[reg] = *values;
		}
		if (reg >= 6 && reg < 8)
			changed = 1;
		values++;
		reg++;
	}
	if (changed) {
		if (bbmcRegs.r.modeActive & 0x01ff)
			bbmcRegs.r.status |= 1;
		else if (bbmcRegs.r.modeActive & 0xfe00)
			bbmcRegs.r.status |= 2;
	}
	bbmc.pending = (bbmcRegs.r.status != 0 || bbmcRegs.r.events != 0) ? (unsigned char)1 :
									     (unsigned char)0;
	sleepFactorSet8(bbmc.pending);
	if (bbmcRegs.r.events != 0 && !bbmc.transition && stateGet() == 0x0008) {
		bbmc.transition = 1;
		STATE_TRANSITION(8);
	}
	return result;
}
#else
/* writes count registers from reg as mode may; the count, or 0 if reg is past them */
unsigned char bbmcWriteRegs(unsigned char reg, unsigned char count, unsigned char *values,
			    unsigned char mode)
{
	unsigned char result;
#if !FW_0302
	unsigned char changed;
#endif
#if FW_SINCE(0x0100060B)
	unsigned char ret;	/* nvsJobRead's: the result stays the count */
	unsigned char unused;	/* a byte Sony's frame keeps and nothing reads */
#endif
	STATE_TRANSITION_EVENT

#if !FW_0302
	changed = 0;
#endif
	if (reg + count >= BBMC_REGS + 1) {
		if (reg >= BBMC_REGS + 1)
			return 0;
		count = BBMC_REGS - reg;
	}
	result = count;
	while (count--) {
		switch (bbmcRegModes[reg] >> bbmcModeShift[mode] & 3) {
		case BBMC_REG_WRITE:
			bbmcRegs.byte[reg] = *values;
			break;
		case BBMC_REG_OR:
			bbmcRegs.byte[reg] |= *values;
			break;
		case BBMC_REG_READ_ONLY:
			break;
		}
		if (reg >= 0x18 && reg < 0x1c && mode == BBMC_WRITE_MODEM)
			bbmcRegs.r.status |= 0x20;
#if !FW_0302
		if (reg >= 4 && reg < 6 && mode == BBMC_WRITE_HOST)
			changed = 1;
#endif
		values++;
		reg++;
	}
	bbmc.pending = (bbmcRegs.r.status != 0 || bbmcRegs.r.events != 0) ? (unsigned char)1 :
									     (unsigned char)0;
	sleepFactorSet8(bbmc.pending);
#if FW_SINCE(0x0100060B)
	if (bbmcRegs.r.status != 0)
		bbmcStatusSeen |= bbmcRegs.r.status;
#endif
#if FW_SINCE(0x01000104)
	if (bbmcRegs.r.events & 8)
		sleepFactorSet20(1);
#endif
#if FW_SINCE(0x0100060B)
	if (bbmcRegs.r.events != 0) {
		if (!bbmc.transition && stateGet() == 0x0008) {
			bbmc.transition = 1;
			STATE_TRANSITION(8);
		}
		bbmcEventsSeen |= bbmcRegs.r.events;
	}
#else
	if (bbmcRegs.r.events != 0 && !bbmc.transition && stateGet() == 0x0008) {
		bbmc.transition = 1;
		STATE_TRANSITION(8);
	}
#endif
#if !FW_0302
	if (changed) {
#if FW_SINCE(0x0100060B)
		ret = nvsJobRead(BBMC_NVS_MODE, 2, (unsigned char *)&bbmcSavedMode, 1,
				 BBMC_NVS_SAVE, bbmcNvsDone);
		if (ret != 0)
			;
#else
		result = nvsJobRead(BBMC_NVS_MODE, 2, (unsigned char *)&bbmcSavedMode, 1,
				    BBMC_NVS_SAVE, bbmcNvsDone);
		if (result != 0)
			;
#endif
	}
#endif
	return result;
}
#endif

/* reads count registers from reg as the host (keep 0: the status and the events read are
   cleared) or the modem (keep 1) */
unsigned char bbmcReadRegs(unsigned char reg, unsigned char count, unsigned char *values,
			   unsigned char keep)
{
	unsigned char result;

	if (reg + count >= BBMC_REGS + 1) {
		if (reg >= BBMC_REGS + 1)
			return 0;
		count = BBMC_REGS - reg;
	}
	result = count;
	while (count--) {
#if FW_SINCE(0x00090006)
		if (reg >= 8 && reg < 0x14) {
#else
		if (reg >= 8 && reg < 0x10) {
#endif
			*values = bbmcRegs.byte[reg];
			if (!keep)
				bbmcRegs.byte[reg] = 0;
		} else {
			*values = bbmcRegs.byte[reg];
		}
		values++;
		reg++;
	}
	bbmc.pending = (bbmcRegs.r.status != 0 || bbmcRegs.r.events != 0) ? (unsigned char)1 :
									     (unsigned char)0;
	sleepFactorSet8(bbmc.pending);
	return result;
}

#if FW_SINCE(0x01000104)
void bbmcAddStatus(unsigned long bits)
{
	bits |= bbmcRegs.r.status;
	bbmcWriteRegs(8, 4, (unsigned char *)&bits, BBMC_WRITE_SET);
}
#endif

void bbmcSetStatus(unsigned long bits)
{
	bbmcWriteRegs(8, 4, (unsigned char *)&bits, BBMC_WRITE_SET);
}

void bbmcSetEvents(unsigned long bits)
{
	bbmcWriteRegs(0x0c, 4, (unsigned char *)&bits, BBMC_WRITE_SET);
}

void bbmcSetModeActive(unsigned int mode)
{
	mode |= 0x8000;
#if SOURCE_0103
	bbmcWriteRegs(6, 2, (unsigned char *)&mode, BBMC_WRITE_RESET);
#else
	bbmcWriteRegs(6, 2, (unsigned char *)&mode, BBMC_WRITE_SET);
#endif
}

unsigned char bbmcGetPending(void)
{
	return bbmc.pending;
}

#if FW_SINCE(0x00090006) && !(BOARD_USS1001 && SOURCE_0104) /* not in 0x00080504 */
/* 0 without a version, 1 for versions 0-2, else 2 */
unsigned char bbmcGetVersion(void)
{
	if ((bbmcRegs.r.version & 0xf0) == 0)
		return 0;
	if ((bbmcRegs.r.version & 0x0f) < 3)
		return 1;
	return 2;
}

#endif

void bbmcDelay(void)
{
	dly_tsk(0x19);
	dly_tsk(0x19);
	dly_tsk(0x19);
}

#endif	/* !BBMC_NONE */

void bbmcRequestNotify(void)
{
	switch (bbmcRequest.event) {
#if BBMC_NONE
	/* USS-1002: idle once the link is up */
	case HOST_EVENT_OPEN:
		hostRequestSetState(&bbmcRequest, HOST_REQUEST_IDLE);
		break;
#elif SOURCE_0103
	/* USS-1001's: the link's opening leaves the request idle too */
	case HOST_EVENT_COMMAND:
		hostRequestSetState(&bbmcRequest, HOST_REQUEST_BUSY);
		task6SetFlag(6, BBMC_EVENT_REQUEST);
		break;
	case HOST_EVENT_ANSWERED:
		hostRequestSetState(&bbmcRequest, HOST_REQUEST_RECEIVE);
		break;
	case HOST_EVENT_CLOSE:
		hostRequestSetState(&bbmcRequest, HOST_REQUEST_IDLE);
		break;
	case HOST_EVENT_OPEN:
		hostRequestSetState(&bbmcRequest, HOST_REQUEST_IDLE);
		break;
#else
	case HOST_EVENT_COMMAND:
		bbmcRequest.state = HOST_REQUEST_BUSY;
		task6SetFlag(6, BBMC_EVENT_REQUEST);
		break;
	case HOST_EVENT_ANSWERED:
		bbmcRequest.state = HOST_REQUEST_RECEIVE;
		break;
#endif
	}
}

/* request 0x0a's commands: 0x0a80 reads registers, 0x0a81 writes them, 0x0a82 sets P3.7 */
void bbmcRequestRun(void)
{
#if SOURCE_0103
	/* no modem: every command answers status 2 */
	hostRequestAnswer(&bbmcRequest, HOST_REQUEST_ANSWER, 2, 0);
#elif !BOARD_BBMC
	/* no modem: every command fails */
	bbmcRequest.answerLength = 0;
	bbmcRequest.status = 4;
	hostRequestAnswerReady(&bbmcRequest.state);
#else
	unsigned char result;

	if (!handshakeUnlocked11()) {
		hostRequestAnswer(&bbmcRequest, HOST_REQUEST_ANSWER, 0x3e, 0);
		handshakeRefuse();
		return;
	}
#if (!HW_102603 || FW_SINCE(0x00090006)) && !FW_0302	/* 0x00102603's 0x00080502 runs them without the modem flag, 0x00080302 has no flags */
	if (!(getHardwareInfoFlags() & 0x02)) {
		hostRequestAnswer(&bbmcRequest, HOST_REQUEST_ANSWER, 2, 0);
		return;
	}
#endif
	switch (bbmcRequest.command) {
	case 0x0a80:
		if (bbmcRequest.length != 2) {
			bbmcRequest.answerLength = 0;
			bbmcRequest.status = 0x3b;
			hostRequestAnswerReady(&bbmcRequest.state);
			break;
		}
		result = bbmcReadRegs(bbmcRequestData[0], bbmcRequestData[1], bbmcRequestAnswer, 0);
		bbmcRequest.answerLength = result;
		bbmcRequest.status = result != 0 ? 0 : 4;
		hostRequestAnswerReady(&bbmcRequest.state);
		break;
	case 0x0a81:
		if (bbmcRequest.length < 3) {
			bbmcRequest.answerLength = 0;
			bbmcRequest.status = 0x3b;
			hostRequestAnswerReady(&bbmcRequest.state);
			break;
		}
		result = bbmcWriteRegs(bbmcRequestData[0], bbmcRequestData[1], &bbmcRequestData[2],
				       BBMC_WRITE_HOST);
		bbmcRequest.answerLength = 0;
		bbmcRequest.status = result != 0 ? 0 : 4;
		hostRequestAnswerReady(&bbmcRequest.state);
		break;
	case 0x0a82:
		if (bbmcRequest.length != 1) {
			bbmcRequest.status = 0x3b;
		} else {
			switch (bbmcRequestData[0]) {
			case 0:
				BOARD_BBMC_HOST_LINE = 0;
				bbmcRequest.status = 0;
				break;
			case 1:
#if FW_SINCE(0x00090804)
				if (bbmcIsOn()) {
					BOARD_BBMC_HOST_LINE = 1;
					bbmcRequest.status = 0;
				} else {
					bbmcRequest.status = 5;
				}
#else
				BOARD_BBMC_HOST_LINE = 1;
				bbmcRequest.status = 0;
#endif
				break;
			default:
				bbmcRequest.status = 0x3c;
				break;
			}
		}
		bbmcRequest.answerLength = 0;
		hostRequestAnswerReady(&bbmcRequest.state);
		break;
	default:
		bbmcRequest.state = HOST_REQUEST_UNKNOWN;
		break;
	}
#endif
}

#if !BBMC_NONE
void bbmcPostRxTimeout(void)
{
	task6SetFlag(6, BBMC_EVENT_RX_TIMEOUT);
}

void bbmcPostLinkTimeout(void)
{
	task6SetFlag(6, BBMC_EVENT_LINK_TIMEOUT);
}

void bbmcPostStart(void)
{
	task6SetFlag(6, BBMC_EVENT_START);
}

#if FW_SINCE(0x00080302)	/* 0x00080003 has no mode timer */
void bbmcPostMode(void)
{
	task6SetFlag(6, BBMC_EVENT_MODE);
}
#endif

void bbmcPostPower(void)
{
	task6SetFlag(6, BBMC_EVENT_POWER);
}

void bbmcPostWake(void)
{
	task6SetFlag(6, BBMC_EVENT_WAKE);
}
#endif	/* !BBMC_NONE */
