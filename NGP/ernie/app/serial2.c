/*
 * The serial link's mode 2: the commands of serialCommands2 and the notifications of
 * serialNotifies2, answered from serial2Data or with no data, and the test area they keep in
 * the scratch pad (0xe0-0xff), which arms notification 0x0211 while it is empty. P7.1 is low
 * while the link runs in mode 2.
 */
#pragma sfr

#include <string.h>

#include "ernie.h"
#include "board.h"
#include "charge.h"
#include "config.h"
#include "input.h"
#include "elmo.h"
#include "iica.h"
#include "kernel.h"
#include "log.h"
#include "rtc.h"
#include "scratchpad.h"
#include "serial.h"
#include "serial2.h"
#include "serial4.h"
#include "state.h"
#include "task.h"
#include "version.h"

/* 0x00801000 tests the charge helpers' low byte */
#if SOURCE_0102
#define SERIAL2_CHARGE_TEST(call)	((unsigned char)(call))
#else
#define SERIAL2_CHARGE_TEST(call)	(call)
#endif

#define SERIAL2_TEST_AREA	0xe0	/* the scratch pad's test area */
#define SERIAL2_TEST_SIZE	0x20

extern unsigned char intp11Low(void);

#if !FW_SINCE(0x00080302)
#define serial4SetAnswer(answer)	/* 0x00080003's commands leave the answer alone */
#endif

/* level less trim, or 0 when that is 0x40 or more; on IRS-1001 level plus trim, held to its
   regulators' 0x48-0x87, on USS-1001 and DOL-1002 0x7b less level plus trim held to 0x3c-0x7b */
unsigned char levelTrim(unsigned char level, unsigned char trim)
{
	unsigned char result;

#if BOARD_IRS1001
	result = level + trim;
	if (result < 0x48)
		result = 0x48;
	if (result >= 0x88)
		result = 0x87;
	return result;
#elif SOURCE_SLIM || SOURCE_0102
	/* USS-1001, DOL-1002 and 0x00801000: level plus trim held to 0x3c-0x7b, counted down from 0x7b */
	result = level + trim;
	if (result < 0x3c)
		result = 0x3c;
	if (result >= 0x7c)
		result = 0x7b;
	result = 0x7b - result;
	return result;
#else
#if FW_SINCE(0x0100060B)
	/* Sony's adds the negated trim, and tests for a level below 0 too */
	result = -trim + level;
	if (result < 0)
		result = 0;
#else
	result = level - trim;
#endif
	if (result >= 0x40)
		result = 0;
	return result;
#endif
}

#if BOARD_DOL1002
unsigned char elmoWritePolled(unsigned char *data, unsigned char length)
{
	struct IicaRequest request;
	unsigned char status;

	request.rxData = NULL;
	request.rxCount = 0;
	request.txData = data;
	request.txCount = length;
	request.address = ELMO_ADDRESS;
	request.status = &status;
	IICAMK = 1;
	iicaTransfer(&request);
	IICAMK = 0;
	if (status != 0) {
		logEvent(0x21);
		logEventValue(0x22, status);
	}
	return status;
}
#endif

#if BOARD_SERIAL2
static unsigned char serial2Data[0x20];
#if SERIAL2_ARM
static unsigned char serial2Armed;	/* the test area was empty: notification 0x0211 may run */
#endif


void serial2Init(void)
{
	serial2SetP71(1);
	memset(serial2Data, 0, sizeof(serial2Data));
#if SERIAL2_ARM
	serial2Disarm();
	return;
#endif
}

unsigned int serialCommands2Count(void)
{
	return 9;
}

unsigned char serialNotifies2Count(void)
{
#if SERIAL2_ARM
	return 2;
#else
	return 1;
#endif
}

/* an input's rising edge: transition 0x57 */
void serial2InputRequest(void)
{
	STATE_TRANSITION_EVENT
#if FW_SINCE(0x01000104)
	STATE_TRANSITION(0x57);
#else
	/* before 0x01000104 the request's rise starts transition 0x52 */
	if (input3Bit0High())
		STATE_TRANSITION(0x52);
#endif
	return;
}

/* an input's edges: event 0x0100 of flag 3, and P7.1 high unless intp11Low holds */
void serial2InputLink(void)
{
	task2SetFlag(3, 0x0100);
#if FW_SINCE(0x01000104)
	if (!intp11Low())
		serial2SetP71(1);
#endif
}

/* 0x0200: nothing */
static unsigned char serial2Command0200(struct SerialBuffer *request, struct SerialBuffer *response)
{
	response->length = 0;
	serial4SetAnswer(SERIAL_ANSWER);
	return 0;
}

/* 0x0201: the hardware info, the firmware's version and the updater's */
static unsigned char serial2Command0201(struct SerialBuffer *request, struct SerialBuffer *response)
{
#if !FW_SINCE(0x00080307)
	/* 0x00080003 and 0x00080302 copy the version block, the hardware info and the version,
	   as they are */
	memcpy(serial2Data, &appVersionInfo, sizeof(appVersionInfo));
#else
	getHardwareInfo(&serial2Data[0]);
	getErnieVersion(&serial2Data[4]);
#endif
#if FW_SINCE(0x00080502)
	getErnieDlVersion(&serial2Data[8]);
	memset(&serial2Data[12], 0, 4);
#else
	memset(&serial2Data[8], 0, 8);	/* 0x00080307 and older report no updater's version */
#endif
	response->data = serial2Data;
	response->length = 0x10;
	serial4SetAnswer(SERIAL_ANSWER);
	return 0;
}

/* 0x0202: data[0] 0 or 1 picks the mode, data[1] the value */
static unsigned char serial2Command0202(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned char mode;
	unsigned char value;
#if FW_SINCE(0x00080302)
	unsigned char result;
#endif

	response->length = 0;
	if (request->length != 4) {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x32;
	}
	mode = request->data[0];
	value = request->data[1];
	if (mode == 0)
		serial4SetNextMode(2);
	else if (mode == 1)
		serial4SetNextMode(0x82);
	else {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x33;
	}
#if !FW_SINCE(0x00080302)
	/* 0x00080003: value 0 or 1, uart3Open's bauds 2 and 3 */
	if (value == 0 || value == 1) {
		value = value + 2;
		serial4SetBaud(value);
	} else {
		return 0x33;
	}
#else
	result = serial4SelectBaud(value);
	if (result != 0) {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x33;
	}
#endif
	serial4SetAnswer(SERIAL_ANSWER);
	return 0;
}

static unsigned char serial2Notify0202(void)
{
	unsigned char channel;

	channel = serial4GetNextMode();
	serial4Start(channel);
	return serial4Reopen(serial4GetBaud());
}

#if !FW_SINCE(0x00080302)
static unsigned char serial2Command0203(struct SerialBuffer *request, struct SerialBuffer *response)
{
	response->length = 0;
	return serial4Unlock(2);
}

static unsigned char serial2Command0204(struct SerialBuffer *request, struct SerialBuffer *response)
{
	response->length = 0;
	return serial4Lock(2);
}
#else
static unsigned char serial2Command0203(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned char result;

	result = 0;
	response->length = 0;
	result = serial4Unlock(2);
	serial4SetAnswer(SERIAL_ANSWER);
	return result;
}

static unsigned char serial2Command0204(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned char result;

	result = 0;
	response->length = 0;
	result = serial4Lock(2);
	serial4SetAnswer(SERIAL_ANSWER);
	return result;
}
#endif

/* 0x0205: data[0] 0 runs transition 0x52 from state 0x20 or 8, 2 transition 0x0e from state
   4 or 8 */
#if !FW_SINCE(0x00080302)
/* 0x00080003 tests no state */
static unsigned char serial2Command0205(struct SerialBuffer *request, struct SerialBuffer *response)
{
	STATE_TRANSITION_EVENT
	unsigned char mode;

	mode = request->data[0];
	response->length = 0;
	if (mode == 0) {
		transitionEvent.transition = 0x52;
		transitionEvent.wakeMask = stateGetWakeMask();
	} else if (mode == 2) {
		transitionEvent.transition = 0x0e;
		transitionEvent.wakeMask = stateGetWakeMask();
	} else {
		return 0x33;
	}
	return (unsigned char)stateTransition(&transitionEvent);
}
#elif !FW_SINCE(0x00080502)
/* 0x00080307 tests the states as masks */
static unsigned char serial2Command0205(struct SerialBuffer *request, struct SerialBuffer *response)
{
	STATE_TRANSITION_EVENT
	unsigned char mode;
	unsigned char result;

	result = 0;
	mode = request->data[0];
	response->length = 0;
	if (mode == 0) {
		if (stateGet() & ~0x0028) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x50;
		}
		result = STATE_TRANSITION(0x52);
		serial4SetAnswer(SERIAL_ANSWER_LATER);
	} else if (mode == 2) {
		if (stateGet() & ~0x000c) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x50;
		}
		result = STATE_TRANSITION(0x0e);
		serial4SetAnswer(SERIAL_ANSWER_LATER);
	} else {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x33;
	}
	return result;
}
#else
static unsigned char serial2Command0205(struct SerialBuffer *request, struct SerialBuffer *response)
{
	STATE_TRANSITION_EVENT
	unsigned char mode;
	unsigned char result;
	unsigned int state;

	result = 0;
	state = stateGet();
	mode = request->data[0];
	response->length = 0;
	if (mode == 0) {
#if SERIAL2_ARM
		serial2Disarm();
		if (state != 0x0020 && state != 0x0008) {
#elif !FW_SINCE(0x00090502)
		if (state != 0x0020 && state != 0x0008) {
#else
		if (state != 0x0020) {
#endif
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x50;
		}
		result = STATE_TRANSITION(0x52);
		serial4SetAnswer(SERIAL_ANSWER_LATER);
	} else if (mode == 2) {
		if (state != 0x0004 && state != 0x0008) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x50;
		}
#if FW_SINCE(0x01000104) && !SOURCE_0102
		if (!chargeMayStart()) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x51;
		}
#elif FW_SINCE(0x00090502)	/* and 0x00801000's: the low byte */
		if (!(unsigned char)chargeMayStart()) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x51;
		}
#endif
#if SERIAL2_ARM
		if (SERIAL2_CHARGE_TEST(chargeAlarm0On())) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x53;
		}
		if (serial2TestAreaUsed() == 0 && !configGet()->test.bits.startCheckOff) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x52;
		}
#endif
		result = STATE_TRANSITION(0x0e);
		serial4SetAnswer(SERIAL_ANSWER_LATER);
	} else {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x33;
	}
	return result;
}
#endif

/* 0x0206: the system state */
static unsigned char serial2Command0206(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned int state;

	response->length = 2;
	state = stateGet();
	memcpy(serial2Data, &state, response->length);
	response->data = serial2Data;
	serial4SetAnswer(SERIAL_ANSWER);
	return 0;
}

/* 0x0211: writes the test area */
#if !FW_SINCE(0x00080302)
static unsigned char serial2Command0211(struct SerialBuffer *request, struct SerialBuffer *response)
{
	response->length = 0;
	if (serial4IsLocked())
		return 0x20;
	return scratchPadWrite(SERIAL2_TEST_AREA, SERIAL2_TEST_SIZE, request->data);
}
#else
static unsigned char serial2Command0211(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned char result;

	result = 0;
	response->length = 0;
	if (serial4IsLocked()) {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x20;
	}
	result = scratchPadWrite(SERIAL2_TEST_AREA, SERIAL2_TEST_SIZE, request->data);
	serial4SetAnswer(SERIAL_ANSWER);
	return result;
}
#endif

#if SERIAL2_ARM
/* runs transition 0 once when armed and the config allows it */
static unsigned char serial2Notify0211(void)
{
	STATE_TRANSITION_EVENT
	unsigned char result;

	result = 0;
	if (serial2GetArmed() != 0 && configGet()->test.bits.testDisarm) {
		serial2Disarm();
		result = STATE_TRANSITION(0);
	}
	return result;
}
#endif

/* 0x0210: reads the test area */
#if !FW_SINCE(0x00080302)
static unsigned char serial2Command0210(struct SerialBuffer *request, struct SerialBuffer *response)
{
	if (serial4IsLocked())
		return 0x20;
	response->data = serial2Data;
	response->length = SERIAL2_TEST_SIZE;
	return scratchPadRead(SERIAL2_TEST_AREA, SERIAL2_TEST_SIZE, serial2Data);
}
#else
static unsigned char serial2Command0210(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned char result;

	result = 0;
	if (serial4IsLocked()) {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x20;
	}
	response->data = serial2Data;
	response->length = SERIAL2_TEST_SIZE;
	result = scratchPadRead(SERIAL2_TEST_AREA, SERIAL2_TEST_SIZE, serial2Data);
	serial4SetAnswer(SERIAL_ANSWER);
	return result;
}
#endif

/* drives P7.1 */
unsigned char serial2SetP71(unsigned char level)
{
	SERIAL2_P71 = level;
	return level & 1;
}

#if !FW_SINCE(0x01000306)
/* told which link opens (1 link 2, 0 link 1): does nothing */
unsigned char serial2SetLink(int link2)
{
	return 0;
}
#endif

#if SERIAL2_ARM
/* 1 when a byte of the test area is not 0 */
int serial2TestAreaUsed(void)
{
	unsigned char area[SERIAL2_TEST_SIZE];
	unsigned char i;

	if (scratchPadRead(SERIAL2_TEST_AREA, SERIAL2_TEST_SIZE, area))
		return 0;
	for (i = 0; i < SERIAL2_TEST_SIZE; i++) {
		if (area[i] != 0)
			return 1;
	}
	return 0;
}

int serial2GetArmed(void)
{
	return serial2Armed;
}

unsigned char serial2Disarm(void)
{
	dis_dsp();
	serial2Armed = 0;
	ena_dsp();
	return 0;
}

/* arms notification 0x0211 when the test area is empty; 1 when it is not */
unsigned char serial2Arm(void)
{
	unsigned char result;

	dis_dsp();
	if (serial2TestAreaUsed() == 0) {
		serial2Armed = 1;
		result = 0;
	} else
		result = 1;
	ena_dsp();
	return result;
}

/* 1 while the clock's low byte has not passed the config's limit */
int serial2InTime(void)
{
	return getClock().byte[0] <= configGet()->startClockLimit;
}
#endif

const struct SerialCommand serialCommands2[] = {
	{ 0x0200, serial2Command0200 },
	{ 0x0201, serial2Command0201 },
	{ 0x0202, serial2Command0202 },
	{ 0x0203, serial2Command0203 },
	{ 0x0204, serial2Command0204 },
	{ 0x0205, serial2Command0205 },
	{ 0x0206, serial2Command0206 },
	{ 0x0210, serial2Command0210 },
	{ 0x0211, serial2Command0211 },
};

const struct SerialNotify serialNotifies2[] = {
	{ 0x0202, serial2Notify0202 },
#if SERIAL2_ARM
	{ 0x0211, serial2Notify0211 },
#endif
};
#endif
