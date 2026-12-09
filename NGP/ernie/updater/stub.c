/*
 * What the code the updater shares with the application calls, as the updater has it: the
 * clock started and read without the kept clock counting, the state fixed by the update's
 * mode, a state transition turned into the updater's events, the inputs read from the pins,
 * and a wait on timer channel 3.
 */
#pragma sfr
#pragma NOP
#pragma DI
#pragma EI

#include "ernie.h"
#include "analog.h"
#include "charge.h"
#if BOARD_USS1001 && SOURCE_0104
#include "input.h"
#endif
#include "keepram.h"
#include "rtc.h"
#include "state.h"
#include "updater.h"

#if SOURCE_0103 || UPD_0127
union PowerRequest stateWakeupFactor;	/* the PS TV's and the factory's: before getClock's return buffer */
#if BOARD_USS1001
unsigned char inputPolls;	/* the slim's: inputPoll's count, its event 0x79 every eighth */
#endif
#endif

/* the counters at 0 (1 January), the 24-hour clock, an interrupt every 0.5 s */
void rtcInit(void)
{
	RTCMK = 1;
	RTCEN = 1;
	RTCE = 0;
	RTCC0 = 0x09;
	RTCC1 = 0x00;
	SEC = 0;
	MIN = 0;
	HOUR = 0;
	DAY = 1;
	WEEK = 0;
	MONTH = 1;
	YEAR = 0;
	SUBCUD = 0;
	ALARMWM = 0;
	ALARMWH = 0;
	ALARMWW = 0;
	RTCIF = 0;
	RTCMK = 0;
	RTCE = 1;
}

union RtcTick getClock(void)
{
	return *(union RtcTick __far *)&keepRam.clock;
}

#if SOURCE_0103 || UPD_0127	/* and the factory's */
void setClock(unsigned long clock)
{
	DI();
	keepRam.clock = clock;
	EI();
}
#endif

#if !SOURCE_0103 && !UPD_0127
union PowerRequest stateWakeupFactor;
#endif

/* the state the update's mode stands for */
unsigned int stateGet(void)
{
	switch (updMode) {
	case 1:
		return STATE_OFF;
	case 3:
#if SOURCE_0103	/* the PS TV's: modes 8 and 9 resume too */
	case 8:
	case 9:
#endif
		return STATE_RESUME;
	default:
		return STATE_CUT;
	}
}

unsigned long stateGetWakeMask(void)
{
	return 0;
}

#if BOARD_USS1001 && SOURCE_0104	/* the slim's 0x0105: charge.c asks it */
int stateGetWakeBit(unsigned char factor)
{
	return 0;
}
#endif

union PowerRequest *stateGetWakeupFactor(void)
{
	return &stateWakeupFactor;
}

#if SOURCE_0103
unsigned char stateGetCause(void)
{
	return 0;
}
#endif

#if FW_SINCE(0x0100060D)
unsigned char stateSerialUnlock(void)
{
	return (unsigned char)updStateEvent(0x0c);
}

int stateSerialLock(void)
{
	return (unsigned char)updStateEvent(0x34);
}
#else
unsigned char stateSerialUnlock(void)
{
	struct StateEvent event;

	event.transition = 0x0c;
	return (unsigned char)updStateEvent(&event);
}

int stateSerialLock(void)
{
	struct StateEvent event;

	event.transition = 0x32;
	return (unsigned char)updStateEvent(&event);
}
#endif

#if SOURCE_0103
/* the PS TV's updater: the inputs read 0 */
int input2Bit0Get(void)
{
	return 0;
}

int input2Bit1Get(void)
{
	return 0;
}

int input3Bit0High(void)
{
	return 0;
}
#elif UPD_0127
/* the IRS-1001 boards' (and 0x00801000's) factory updater's: the pins' levels */
int input2Bit0Get(void)
{
	return BOARD_INPUT2_BIT0_PIN ? 1 : 0;
}

int input2Bit1Get(void)
{
	return BOARD_INPUT2_BIT1_PIN ? 1 : 0;
}

#if HW_IS(0x00601000)	/* 0x00601000's: P7.3, as before 0x0100060D */
int input3Bit0High(void)
{
	return P7.3 != 0;
}
#elif SOURCE_0102	/* 0x00801000's: P0.4 (its input 3's bit 0) */
int input3Bit0High(void)
{
	return P0.4 != 0;
}
#else
int input3Bit0High(void)
{
	return 0;
}
#endif
#else
int input2Bit0Get(void)
{
	if (P12.6)
		return 1;
	return 0;
}

int input2Bit1Get(void)
{
	if (P3.4)
		return 1;
	return 0;
}

/* PDEL 0x00416000's 0x0100060D keeps the earlier pins, P7.3 and P7.7, and intp11Low before
   chargeVbusCharging (UPD_060D_FORMS) */
#if UPD_060D_FORMS
/* nothing calls it in 0x0100060D */
int input3Bit0High(void)
{
	return 0;
}
#else
int input3Bit0High(void)
{
	return P7.3 != 0;
}
#endif
#endif /* SOURCE_0103 */

#if UPD_SLIM
/* the slim's: something on the multi connector, its level read */
unsigned char input1Bit5Active(void)
{
	return updMultiCn != 0 && updMultiCn != 0xfe;
}
#else
#if FW_SINCE(0x0100060D)
unsigned char input1Bit5Active(void)
#else
int input1Bit5Active(void)
#endif
{
	return updInput.bits.multiCnReported;
}
#endif

#if SOURCE_0103
int intp11Low(void)
{
	return 0;
}

int chargeVbusCharging(void)
{
#if UPD_SLIM	/* the slim's: the USB connected, with VBUS */
	return chargeVbusActive();
#else
	return 0;
#endif
}

/* what is on the multi connector, as the updater read it */
unsigned char analogGetMultiCn(void)
{
	return updMultiCn;
}

#if BOARD_USS1001 && SOURCE_0104
/* the averages and their RTC ticks, as the application's, without its dispatch lock */
void analogGetMeasure(struct AnalogMeasure *out)
{
	out->ani7 = inputMeasure.average[0];
	out->ani8 = inputMeasure.average[1];
	out->ani9 = inputMeasure.average[2];
	out->ticks = inputMeasure.ticks;
}
#endif
#elif UPD_0127 && (HW_IS(0x00601000) || SOURCE_0102)
/* 0x00601000's factory updater (and 0x00801000's): P7.7 (P4.6) low as the inputs latched it
   (p77Changed's), then the VBUS charge's P14.5 (P7.5), in the earlier order */
unsigned char intp11Low(void)
{
	return (unsigned char)updInput.bits.p77 == 0;
}

int chargeVbusCharging(void)
{
#if SOURCE_0102
	return P7.5 == 0;
#else
	return P14.5 == 0;
#endif
}

/* what is on the multi connector, as the updater read it (the PS TV's) */
unsigned char analogGetMultiCn(void)
{
	return updMultiCn;
}
#elif UPD_060D_FORMS
/* nothing calls it in 0x0100060D, nor intp11Low */
int chargeVbusCharging(void)
{
	return 0;
}

#if UPD_0127	/* the IRS-1001 boards' factory updater: P7.5 */
int intp11Low(void)
{
	return P7.5 == 0;
}

/* what is on the multi connector, as the updater read it (the PS TV's) */
unsigned char analogGetMultiCn(void)
{
	return updMultiCn;
}
#else
int intp11Low(void)
{
	return P14.5 == 0;
}
#endif
#else
unsigned char intp11Low(void)
{
	return P7.7 == 0;
}
#endif

#if !UPD_060D_FORMS && !SOURCE_0103
int chargeVbusCharging(void)
{
	return 1;
}
#endif

/* a transition: the updater's event for it */
#if FW_SINCE(0x0100060D)
int updStateEvent(unsigned char transition)
{
	switch (transition) {
	case 0x52:
		updEventSet(0x14);
		break;
	case 0x0e:
		updEventSet(0x15);
		break;
	case 0x53:
		updEventSet(0x14);
		break;
	case 0x09:
		updEventSet(0x15);
		break;
	case 0x34:
		updEventSet(0x16);
		break;
#if SOURCE_0103	/* the PS TV's: the serial unlock's event, and five more */
	case 0x0c:
		updEventSet(0x18);
		break;
	case 0x00:
		updEventSet(0x67);
		break;
	case 0x35:
		updEventSet(0x1f);
		break;
	case 0x5e:
		updEventSet(0x1f);
		break;
	case 0x5f:
		updEventSet(0x20);
		break;
	case 0x11:
		updEventSet(0x17);
		break;
#else
	case 0x00:
		updEventSet(0x67);
		break;
#if UPD_0127	/* the factory's: and 0x35's, as the PS TV's */
	case 0x35:
		updEventSet(0x1f);
		break;
#endif
	case 0x0c:
		break;
#endif
	}
	return 0;
}
#else
int updStateEvent(struct StateEvent *event)
{
	switch (event->transition) {
	case 0x52:
		updEventSet(0x14);
		break;
	case 0x0e:
		updEventSet(0x15);
		break;
	case 0x53:
		updEventSet(0x14);
		break;
	case 0x09:
		updEventSet(0x15);
		break;
	case 0x32:
		updEventSet(0x16);
		break;
	case 0x0c:
		break;
	}
	return 0;
}
#endif

/* waits ms milliseconds on timer channel 3, at most 500 at a time */
void powerWaitLong(unsigned int ms)
{
	unsigned int count;
	unsigned int step;

	powerWaitInit();
	while (ms != 0) {
		step = ms < 500 ? ms : 500;
#if UPD_SLIM	/* the slim's: divided, which Sony's compiler does through @@ludiv */
		count = (unsigned int)((unsigned long)step * 1000 / 32) << 2;
#else
		count = (unsigned int)((unsigned long)step * 1000 >> 5) << 2;
#endif
		TMIF03 = 0;
#if SOURCE_0103 || SOURCE_0102	/* the PS TV's (and 0x00801000's): the count loaded before the start */
		TDR03 = count;
		TS0L = 0x08;
#else
		TS0L = 0x08;
		TDR03 = count;
#endif
		while (!TMIF03)
			NOP();
		powerWaitStop();
		ms -= step;
	}
}

int bbmcStart(void)
{
	return 0;
}

int bbmcSetOff(void)
{
	return 0;
}

void bbmcStop(void)
{
}

void bbmcWake(void)
{
}

int bbmcGetMode(void)
{
	return 0;
}

#if FW_SINCE(0x0100060D)
/* the application's hostInit, to its config: the frame's size and the config's */
int hostInit(void)
{
	hostLink.frameSize = 0x20;
	hostLink.config.size = 0;
	hostLink.config.level = 0;
	return 0;
}
#endif
