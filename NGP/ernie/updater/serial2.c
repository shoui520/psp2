/*
 * The serial link's mode 2, as the updater has it (an older revision of the application's):
 * the commands of serialCommands2 and the notification of serialNotifies2, answered from
 * serial2Data or with no data, and the test area they keep in the scratch pad (0xe0-0xff).
 * P7.1 is low while the link runs in mode 2.
 */
#pragma sfr

#include <string.h>

#include "ernie.h"
#include "charge.h"
#include "config.h"
#include "rtc.h"
#include "scratchpad.h"
#include "serial.h"
#include "serial2.h"
#include "serial4.h"
#include "state.h"
#include "updater.h"
#include "version.h"

#define SERIAL2_TEST_AREA	0xe0	/* the scratch pad's test area */
#define SERIAL2_TEST_SIZE	0x20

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

#if SERIAL2_ARM
/* an input's rising edge: transition 0x57 */
void serial2InputRequest(void)
{
	UPD_STATE_EVENT_LOCAL

	UPD_STATE_EVENT(0x57);
	return;
}
#else
/* an input's rising edge: transition 0x52, when input3Bit0High allows it */
void serial2InputRequest(void)
{
	UPD_STATE_EVENT_LOCAL

	if ((unsigned char)input3Bit0High()) {
		UPD_STATE_EVENT(0x52);
	}
}
#endif

/* an input's edges: nothing in the updater */
void serial2InputLink(void)
{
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
	getHardwareInfo(&serial2Data[0]);
	getErnieVersion(&serial2Data[4]);
	getErnieDlVersion(&serial2Data[8]);
	memset(&serial2Data[12], 0, 4);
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
	unsigned char result;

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
	result = serial4SelectBaud(value);
	if (result != 0) {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x33;
	}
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

/* 0x0205: data[0] 0 runs transition 0x52 from state 0x20, 2 transition 0x0e from state 4 or
   8 */
static unsigned char serial2Command0205(struct SerialBuffer *request, struct SerialBuffer *response)
{
	UPD_STATE_EVENT_LOCAL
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
#else
		if (state != 0x0020) {
#endif
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x50;
		}
		result = UPD_STATE_EVENT(0x52);
		serial4SetAnswer(SERIAL_ANSWER_LATER);
	} else if (mode == 2) {
		if (state != 0x0004 && state != 0x0008) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x50;
		}
#if SERIAL2_ARM
		if (!(unsigned char)chargeMayStart()) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x51;
		}
		if ((unsigned char)chargeAlarm0On()) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x53;
		}
		if (serial2TestAreaUsed() == 0 && !configGet()->test.bits.startCheckOff) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x52;
		}
#else
		if (!chargeMayStart()) {
			serial4SetAnswer(SERIAL_ANSWER);
			return 0x51;
		}
#endif
		result = UPD_STATE_EVENT(0x0e);
		serial4SetAnswer(SERIAL_ANSWER_LATER);
	} else {
		serial4SetAnswer(SERIAL_ANSWER);
		return 0x33;
	}
	return result;
}

/* 0x0206: the system state, with bit 14 set (the updater's) */
static unsigned char serial2Command0206(struct SerialBuffer *request, struct SerialBuffer *response)
{
	unsigned int state;

	response->length = 2;
	state = stateGet();
	state |= 0x4000;
	memcpy(serial2Data, &state, response->length);
	response->data = serial2Data;
	serial4SetAnswer(SERIAL_ANSWER);
	return 0;
}

/* 0x0211: writes the test area */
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

#if SERIAL2_ARM
/* runs transition 0 once when armed and the config allows it */
static unsigned char serial2Notify0211(void)
{
	UPD_STATE_EVENT_LOCAL
	unsigned char result;

	result = 0;
	if (serial2GetArmed() != 0 && configGet()->test.bits.testDisarm) {
		serial2Disarm();
		result = UPD_STATE_EVENT(0);
	}
	return result;
}
#endif

/* 0x0210: reads the test area */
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

/* drives P7.1 (0x00801000's P0.0) */
unsigned char serial2SetP71(unsigned char level)
{
	SERIAL2_P71 = level;
	return level & 1;
}

#if SERIAL_SET_LEVEL
/* PLACEHOLDER: takes a level and does nothing; called with 0 by serialOpen1, 1 by serialOpen2 */
unsigned char serialSetLevel(unsigned char level)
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
	serial2Armed = 0;
	return 0;
}

/* arms notification 0x0211 when the test area is empty; 1 when it is not */
unsigned char serial2Arm(void)
{
	unsigned char result;

	if (serial2TestAreaUsed() == 0) {
		serial2Armed = 1;
		result = 0;
	} else
		result = 1;
	return result;
}

/* 1 while the clock's low byte has not passed the config's limit */
int serial2InTime(void)
{
	return getClock().byte[0] <= configGet()->startClockLimit;
}
#endif

const struct SerialCommand __far serialCommands2[] = {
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

const struct SerialNotify __far serialNotifies2[] = {
	{ 0x0202, serial2Notify0202 },
#if SERIAL2_ARM
	{ 0x0211, serial2Notify0211 },
#endif
};
