/*
 * The updater's power sequences: the application's (app/powerseq.c) from before its log, its
 * BBMC and its LED, with timers 0x13 and 0x14, P3.1 driven only where the settings' wlanLine
 * says so, and the BBMC's start in the older form, its calls the updater's stubs.
 */
#pragma sfr

#include "ernie.h"
#include "battery.h"
#include "board.h"
#include "charge.h"
#include "chip.h"
#include "clockout.h"
#include "config.h"
#include "cookie.h"
#include "elmo.h"
#include "iica.h"
#include "powerseq.h"
#include "sleepfactor.h"
#include "state.h"
#include "timer.h"
#include "updater.h"

/* the RMR's power: the Elmo's register 0xaa bit 15 (elmoRegAA), on IRS-1001 (the factory's) 0xa1
   bit 13 (the status mask's register 1) */
#if BOARD_IRS1001 || SOURCE_0102	/* and 0x00801000's */
#define POWER_RMR_REG		0xa1
#define POWER_RMR_MASK		elmoStatusMask.reg[1]
#define POWER_RMR_BIT		0x2000
#else
#define POWER_RMR_REG		0xaa
#define POWER_RMR_MASK		elmoRegAA
#define POWER_RMR_BIT		0x8000
#endif

/* a power timer's number: the IRS-1001 boards' factory updater's from 7 on one lower,
   0x00801000's two lower (those it uses, 9 and up) */
#if UPD_0127 && SOURCE_0102
#define POWERSEQ_TIMER(id)	((id) < 7 ? (id) : (id) - 2)
#elif UPD_0127
#define POWERSEQ_TIMER(id)	((id) < 7 ? (id) : (id) - 1)
#else
#define POWERSEQ_TIMER(id)	(id)
#endif

#if !FW_SINCE(0x0100060D)	/* 0x0100060D has none */
unsigned char powerSeqOnState;		/* 7 once powerSeqOn ran; read nowhere */
#endif

#if UPD_0127 && SOURCE_0102
/* 0x00801000's factory updater's: the IRS-1001 boards' steps without bit 2, nor bits 9 and 15 of
   the first off step's, and shorter resume steps */
static const struct PowerStep __far powerResumeSteps[4] = {
	{ { 0x0000, 0x4000, 0x0000, 0x0000, 0x0000, 0xa000 }, 6 },
	{ { 0x8000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 }, 2 },
	{ { 0x7980, 0x0000, 0x0040, 0x1400, 0x0000, 0x0000 }, 8 },
	{ { 0x0002, 0x0000, 0x0100, 0x0000, 0x0000, 0x0000 }, 7 },
};
static const struct PowerStep __far powerOffSteps[4] = {
	{ { 0x0013, 0x0000, 0x1180, 0x0000, 0x0000, 0x0000 }, 0x5c },
	{ { 0x7980, 0x0000, 0x0040, 0x1400, 0x0000, 0x0000 }, 0x5c },
	{ { 0x8000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 }, 0x5c },
	{ { 0x0000, 0x4000, 0x0000, 0x0000, 0x0000, 0x0000 }, 0x7c },
};
#elif UPD_0127
/* the IRS-1001 boards' factory updater's four resume and four off steps, and no suspend */
static const struct PowerStep __far powerResumeSteps[4] = {
	{ { 0x0004, 0x4000, 0x0000, 0x0000, 0x0000, 0xa000 }, 6 },
	{ { 0x8000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 }, 4 },
	{ { 0x7980, 0x0000, 0x0040, 0x1400, 0x0000, 0x0000 }, 0x0a },
	{ { 0x0002, 0x0000, 0x0100, 0x0000, 0x0000, 0x0000 }, 8 },
};
static const struct PowerStep __far powerOffSteps[4] = {
	{ { 0x0013, 0x0000, 0x1180, 0x0200, 0x8000, 0x0000 }, 0x5c },
	{ { 0x7980, 0x0000, 0x0040, 0x1400, 0x0000, 0x0000 }, 0x5c },
	{ { 0x8000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 }, 0x5c },
	{ { 0x0004, 0x4000, 0x0000, 0x0000, 0x0000, 0x0000 }, 0x7c },
};
#else
static const struct PowerStep __far powerResumeSteps[3] = {
	{ { 0x0004, 0x4000, 0x0000, 0x0000, 0x0000, 0xa000 }, 6 },
	{ { 0x8880, 0x0000, 0x0000, 0x1400, 0x0000, 0x0000 }, 4 },
#if UPD_060D_FORMS
	{ { 0x7102, 0x0000, 0x0140, 0x0000, 0x0000, 0x0000 }, 8 },
#else
	{ { 0x7102, 0x0000, 0x0340, 0x0000, 0x0000, 0x0000 }, 8 },
#endif
};
static const struct PowerStep __far powerOffSteps[3] = {
#if UPD_060D_FORMS
	{ { 0x7113, 0x0000, 0x19c0, 0x0000, 0x8000, 0x0000 }, 0x5c },
#else
	{ { 0x7113, 0x8000, 0x1bc0, 0x0000, 0x8000, 0x0000 }, 0x5c },
#endif
	{ { 0x8880, 0x0000, 0x0000, 0x1400, 0x0000, 0x0000 }, 0x5c },
	{ { 0x0004, 0x4000, 0x0000, 0x0000, 0x0000, 0x0000 }, 0x70 },
};
static const struct PowerStep __far powerSuspendSteps[3] = {
#if UPD_060D_FORMS
	{ { 0x7103, 0x0000, 0x09c0, 0x0000, 0x8000, 0x0000 }, 0x5c },
#else
	{ { 0x7103, 0x8000, 0x0bc0, 0x0000, 0x8000, 0x0000 }, 0x5c },
#endif
	{ { 0x8000, 0x0000, 0x0000, 0x1400, 0x0000, 0x0000 }, 0x5c },
	{ { 0x0004, 0x4000, 0x0000, 0x0000, 0x0000, 0xa000 }, 0x70 },
};
#endif

/* the versions and the battery's identity (0xff and 0xffff where none answered) */
void powerSeqOn(void)
{
	unsigned char i;
	unsigned char unused;
#if SOURCE_0102
	/* 0x00801000's: the application's (status 2 read only there) */
	union CookieStatus1 status;
	union CookieStatus2 status2;
#else
	unsigned char status;
#endif

	deviceVersions.cookie[1] = 0;
	deviceVersions.cookie[0] = 0;
	deviceVersions.elmo[1] = 0;
	deviceVersions.elmo[0] = 0;
	deviceVersions.battery.version[2] = 0;
	deviceVersions.battery.version[1] = 0;
	deviceVersions.battery.version[0] = 0;
	deviceVersions.battery.id = 0;
	elmoInitRegs();
	cookieInit();
	batteryInit();
	if (iicaInit()) {
		deviceVersions.cookie[1] = 0xff;
		deviceVersions.cookie[0] = 0xff;
		deviceVersions.elmo[1] = 0xff;
		deviceVersions.elmo[0] = 0xff;
		deviceVersions.battery.id = deviceVersions.battery.version[0] =
			deviceVersions.battery.version[1] = deviceVersions.battery.version[2] = 0xffff;
	} else {
		for (i = 0; i < 3; i++) {
			if (!elmoReadVersion(deviceVersions.elmo))
				break;
			deviceVersions.elmo[1] = 0xff;
			deviceVersions.elmo[0] = 0xff;
		}
		for (i = 0; i < 3; i++) {
			if (!cookieReadVersion(deviceVersions.cookie))
				break;
			deviceVersions.cookie[1] = 0xff;
			deviceVersions.cookie[0] = 0xff;
			deviceVersions.battery.id = deviceVersions.battery.version[0] =
				deviceVersions.battery.version[1] =
				deviceVersions.battery.version[2] = 0xffff;
		}
	}
	if (deviceVersions.cookie[0] == 0x80) {
#if UPD_0127	/* the factory's: the watchdog kicked before the battery's waits and after */
		WDTE = 0xac;
#endif
		for (i = 0; i < 6; i++) {
			if (!batteryReadInfo(&deviceVersions.battery.id)) {
#if SOURCE_0102	/* 0x00801000's: no wait for the battery's version */
				cookieReadStatus1(status.byte);
				if (status.bits.battery)
					break;
#else
				cookieReadStatus1(&status);
#if !FW_SINCE(0x0100060D) || UPD_0127	/* 0x0100060D reads the status and does not test it */
				if (status & 0x02) {
					if (deviceVersions.battery.version[1] >= 0x408 && deviceVersions.battery.version[1] < 0x412)
						powerSleep2(0x2a8);
					break;
				}
#endif
#endif
			}
			if (configGet()->start.bits.batteryNoRetry)
				break;
			powerSleep2(500);
		}
	} else if (deviceVersions.cookie[0] == 0) {
		for (i = 0; i < 3; i++) {
			if (!batteryReadInfo(&deviceVersions.battery.id))
				break;
		}
	}
#if UPD_0127
	WDTE = 0xac;
#endif
	cookieCtrlBatteryCharge(1);
#if !FW_SINCE(0x0100060D)
	powerSeqOnState = 7;
#endif
	chargeInit();
}

/* the regulators' levels, then the resume's Elmo steps; 0 or elmoWrite's error */
unsigned char powerSeqResume(void)
{
	unsigned char length;
	unsigned char result;
	unsigned char i;
	union PowerRequest mode;

	powerSeqLevels();
#if !SOURCE_0102	/* 0x00801000's waits on no timer */
	powerWaitTimers(1);
#endif
	BOARD_POWER_ON_PIN = 1;
	powerWaitInit();
	for (i = 0; i < boardResumeSteps(); i++) {
		length = elmoSetMasks((struct ElmoMasks *)&powerResumeSteps[i].masks, elmoCommand);
		result = elmoWrite(elmoCommand, length);
		if (result != 0)
			goto out;
		powerSleep(powerResumeSteps[i].delay);
	}
	mode = *stateGetWakeupFactor();
	if (mode.bits.mode == 0x0c)
		powerSdOn();
#if !FW_SINCE(0x0100060D)	/* 0x0100060D does not wait for P6.7 */
	if (elmoStatusMask.reg[0] & 0x10)
		powerSeqWaitP67();
#endif
out:
	TT0L = 0x08;
	TMMK03 = 1;
	return result;
}

/* the Elmo's regulators 0x81-0x84 at the levels the settings give, trimmed; an Elmo 0x80 or 0x90
   first set up */
void powerSeqLevels(void)
{
	unsigned char trim;
	unsigned char level;

#if BOARD_IRS1001 || SOURCE_0102
#if BOARD_IRS1001	/* the factory's: IRS-1001's Elmo, register 0x38 to 3 and 0x23 to 1 (the application's) */
	elmoCommand[0] = 0x38;
	elmoCommand[1] = 0x03;
	elmoCommand[2] = 0x00;
	elmoWrite(elmoCommand, 3);
#endif
	/* 0x00801000's: register 0x23 to 1 alone */
	elmoCommand[0] = 0x23;
	elmoCommand[1] = 0x01;
	elmoCommand[2] = 0x00;
	elmoWrite(elmoCommand, 3);
#else
#if !FW_SINCE(0x0100060D)	/* 0x0100060D sets up only an Elmo 0x90 */
	if (deviceVersions.elmo[1] == 0x80) {
		elmoCommand[0] = 0x38;
		elmoCommand[1] = 0x01;
		elmoCommand[2] = 0x00;
		elmoWrite(elmoCommand, 3);
	} else
#endif
	if (deviceVersions.elmo[1] == 0x90) {
		elmoCommand[0] = 0x50;
		elmoCommand[1] = 0xff;
		elmoCommand[2] = 0xc2;
		elmoCommand[3] = 0x56;
		elmoCommand[4] = 0x55;
		elmoCommand[5] = 0x00;
		elmoWrite(elmoCommand, 6);
	}
	elmoCommand[0] = 0x0f;
	elmoCommand[1] = 0x01;
	elmoCommand[2] = 0x00;
	elmoWrite(elmoCommand, 3);
#endif
	trim = configGet()->voltageTrim;
	level = configGet()->voltage81;
	elmoCommand[0] = 0x81;
	elmoCommand[1] = levelTrim(level, trim);
	elmoCommand[2] = 0x00;
	level = configGet()->voltage82;
	elmoCommand[3] = 0x82;
	elmoCommand[4] = levelTrim(level, trim);
	elmoCommand[5] = 0x00;
	level = configGet()->voltage83;
	elmoCommand[6] = 0x83;
	elmoCommand[7] = levelTrim(level, trim);
	elmoCommand[8] = 0x00;
	level = configGet()->voltage84;
	elmoCommand[9] = 0x84;
	elmoCommand[10] = levelTrim(level, trim);
	elmoCommand[11] = 0x00;
	elmoWrite(elmoCommand, 12);
}

/* where the WLAN's line is driven: P3.1 low until P6.7 goes low, at most six waits */
void powerSeqWaitP67(void)
{
#if !FW_SINCE(0x0100060D)	/* 0x0100060D's is empty */
	unsigned char i;

	if (configGet()->wlanLine) {
		BOARD_WLAN_LINE = 0;
		for (i = 0; i < 6; i++) {
			powerSleep(5);
			if (!BOARD_WLAN_LINE2)
				break;
		}
		BOARD_WLAN_LINE = 1;
	}
#endif
}

/* the lines low, the devices off, then the off sequence's Elmo steps */
unsigned char powerSeqOff(void)
{
	unsigned char length;
	unsigned char result;
	unsigned char i;

	BOARD_RESET_LINE_08 = 0;
	BOARD_RESET_LINE_04 = 0;
	P6.3 = 0;
	BOARD_RESET_LINE_10 = 0;
#if FW_SINCE(0x0100060D)
	BOARD_WLAN_LINE = 0;
	BOARD_BBMC_HOST_LINE = 0;
#else
	if (configGet()->wlanLine)
		BOARD_WLAN_LINE = 0;
#endif
	clockOutputStop();
	powerMultiCnOff();
	powerRmrOff();
	powerWaitInit();
	for (i = 0; i < boardOffSteps(); i++) {
		length = elmoClearMasks((struct ElmoMasks *)&powerOffSteps[i].masks, elmoCommand);
		result = elmoWrite(elmoCommand, length);
		if (result != 0)
			goto out;
		powerSleep(powerOffSteps[i].delay);
	}
	BOARD_POWER_ON_PIN = 0;
	sleepFactorSet0(0);
	sleepFactorSet2(0);
	sleepFactorSet1(0);
#if UPD_0127
	sleepFactorSet10(0);
#endif
out:
	TT0L = 0x08;
	TMMK03 = 1;
#if !SOURCE_0102	/* 0x00801000's starts no timer */
	powerStartTimer(1, 4, 0x1c);
#endif
	return result;
}

#if !UPD_0127	/* none in the factory's */
/* as the off sequence, with the clock output and P9.5 kept while the Elmo's mask 0x10 is set */
unsigned char powerSeqSuspend(void)
{
	unsigned char length;
	unsigned char result;
	unsigned char i;

	BOARD_RESET_LINE_08 = 0;
	BOARD_RESET_LINE_04 = 0;
	if (!(elmoStatusMask.reg[0] & 0x10))
		clockOutputStop();
	powerMultiCnOff();
	powerRmrOff();
	powerWaitInit();
	for (i = 0; i < boardSuspendSteps(); i++) {
		length = elmoClearMasks((struct ElmoMasks *)&powerSuspendSteps[i].masks, elmoCommand);
		result = elmoWrite(elmoCommand, length);
		if (result != 0)
			goto out;
		powerSleep(powerSuspendSteps[i].delay);
	}
	if (!(elmoStatusMask.reg[0] & 0x10))
		BOARD_POWER_ON_PIN = 0;
	sleepFactorSet2(0);
out:
	TT0L = 0x08;
	TMMK03 = 1;
	powerStartTimer(1, 4, 0x1c);
	return result;
}
#endif

#if !UPD_0127	/* none in the factory's */
/* a device this board does not have */
unsigned char powerNoneOn(void)
{
	unsigned char result;

	result = 0;
	return result;
}

unsigned char powerNoneOff(void)
{
	unsigned char result;

	result = 0;
	return result;
}
#endif

/* the accessory port's power: the Elmo's mask 4 bit 15 */
#if SOURCE_0102
/* 0x00801000's: no accessory port (no mask in register 0xa4), nothing done */
unsigned char powerAccOn(void)
{
	unsigned char result;

	result = 0;
	return result;
}

unsigned char powerAccOff(void)
{
	unsigned char result;

	result = 0;
	return result;
}
#else
unsigned char powerAccOn(void)
{
	unsigned char result;
	unsigned int mask;

	if (elmoStatusMask.reg[4] & 0x8000) {
		result = 0;
	} else {
		powerWaitTimers(0x10);
		mask = elmoStatusMask.reg[4] | 0x8000;
		elmoCommand[0] = 0xa4;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			elmoStatusMask.reg[4] = mask;
			timerStart(TIMER(0x13), 0);
		}
	}
	return result;
}

unsigned char powerAccOff(void)
{
	unsigned char result;
	unsigned int mask;

	if (elmoStatusMask.reg[4] & 0x8000) {
		mask = elmoStatusMask.reg[4] & 0x7fff;
		elmoCommand[0] = 0xa4;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			elmoStatusMask.reg[4] = mask;
			timerStop(TIMER(0x13));
			sleepFactorSet2(0);
			powerStartTimer(0x10, POWERSEQ_TIMER(8), 0x4b);
		}
	} else {
		result = 0;
	}
	return result;
}
#endif

unsigned char powerOnWlan(void)
{
	unsigned char result;
	unsigned int mask0;
	unsigned int mask2;

	if (elmoStatusMask.reg[0] & 0x0010) {
		result = 0;
	} else {
		powerWaitTimers(0x20);
		clockOutputStart();
		powerSleep2(1);
		mask0 = elmoStatusMask.reg[0] | 0x0010;
		mask2 = elmoStatusMask.reg[2] | 0x1000;
		elmoCommand[0] = 0xa0;
		elmoCommand[1] = ((unsigned char *)&mask0)[1];
		elmoCommand[2] = (unsigned char)mask0;
		elmoCommand[3] = 0xa2;
		elmoCommand[4] = ((unsigned char *)&mask2)[1];
		elmoCommand[5] = (unsigned char)mask2;
		result = elmoWrite(elmoCommand, 6);
		if (result == 0) {
			elmoStatusMask.reg[0] = mask0;
			elmoStatusMask.reg[2] = mask2;
			sleepFactorSet0(1);
			powerSleep2(2);
#if FW_SINCE(0x0100060D)
			BOARD_WLAN_LINE = 1;
#else
			if (configGet()->wlanLine)
				BOARD_WLAN_LINE = 1;
#endif
		}
	}
	return result;
}

unsigned char powerOffWlan(void)
{
	unsigned char result;
	unsigned int mask0;
	unsigned int mask2;

	if (elmoStatusMask.reg[0] & 0x0010) {
		BOARD_RESET_LINE_10 = 0;
		clockOutputStop();
#if FW_SINCE(0x0100060D)
		BOARD_WLAN_LINE = 0;
#else
		if (configGet()->wlanLine)
			BOARD_WLAN_LINE = 0;
#endif
		mask0 = elmoStatusMask.reg[0] & 0xffef;
		mask2 = elmoStatusMask.reg[2] & 0xefff;
		elmoCommand[0] = 0xa0;
		elmoCommand[1] = ((unsigned char *)&mask0)[1];
		elmoCommand[2] = (unsigned char)mask0;
		elmoCommand[3] = 0xa2;
		elmoCommand[4] = ((unsigned char *)&mask2)[1];
		elmoCommand[5] = (unsigned char)mask2;
		result = elmoWrite(elmoCommand, 6);
		if (result == 0) {
			elmoStatusMask.reg[0] = mask0;
			elmoStatusMask.reg[2] = mask2;
			sleepFactorSet0(0);
			powerStartTimer(0x20, POWERSEQ_TIMER(9), 0x64);
#if FW_SINCE(0x0100060D)
			if (stateGet() & 0x080c)
				BOARD_POWER_ON_PIN = 0;
#endif
		}
	} else {
		result = 0;
	}
	return result;
}

#if !FW_SINCE(0x0100060D)
/* the 3G modem's power, as the application's powerBbmcOff and powerBbmcOn before they were
   two */
unsigned char powerBbmcOn(void)
{
	unsigned char result;

	if ((unsigned char)bbmcGetMode()) {
		bbmcSetOff();
		BOARD_BBMC_PULSE = 1;
		powerWaitInput(1, 0x4e2);
		BOARD_BBMC_PULSE = 0;
		if ((unsigned char)input2Bit0Get() == 0)
			return 0;
		return 2;
	}
	bbmcSetOff();
	BOARD_BBMC_HOST_LINE = 0;
	BOARD_BBMC_POWER = 0;
	if ((unsigned char)input2Bit0Get() == 1) {
		BOARD_BBMC_START = 1;
		powerSleep2(0x14);
		BOARD_BBMC_START = 0;
		powerWaitInput(1, 0x4e2);
		if ((unsigned char)input2Bit0Get()) {
			BOARD_BBMC_PULSE = 1;
			powerSleep2(0x0e74);
			BOARD_BBMC_PULSE = 0;
		}
		powerSleep2(0x20);
		if ((unsigned char)input2Bit1Get() == 0) {
			sleepFactorSet9(0);
			result = 0;
		} else {
			result = 2;
		}
	} else {
		result = 0;
	}
	if (result)
		bbmcWake();
	return result;
}

/* the 3G modem off, then on by its P3.3 pulse */
unsigned char powerBbmcCycle(void)
{
	unsigned char result;

	bbmcSetOff();
	BOARD_BBMC_HOST_LINE = 0;
	BOARD_BBMC_POWER = 0;
	BOARD_BBMC_PULSE = 1;
	powerSleep2(0x0e74);
	BOARD_BBMC_PULSE = 0;
	if ((unsigned char)input2Bit1Get() == 0) {
		sleepFactorSet9(0);
		result = 0;
	} else {
		bbmcWake();
		result = 2;
	}
	return result;
}
#endif

/* a regulator's level (0x81-0x84); the result is not set for another register */
unsigned char powerSetVoltage(unsigned char regulator, unsigned char level)
{
	unsigned char result;

	if (regulator >= 0x81 && regulator < 0x85) {
		elmoCommand[0] = regulator;
#if SOURCE_0102	/* 0x00801000's: as given */
		elmoCommand[1] = level;
#elif UPD_0127	/* the factory's: clamped, as the application's since 0x0100060B */
		if (level < 0x48)
			level = 0x48;
		if (level > 0x87)
			level = 0x87;
		elmoCommand[1] = level;
#else
		elmoCommand[1] = level & 0x3f;
#endif
		elmoCommand[2] = 0;
		result = elmoWrite(elmoCommand, 3);
		powerSleep2(2);
	}
	return result;
}

/* the Cookie's bit powerCookieSet sets: register 3's bit 7 (0x00801000's register 6's bit 3,
   as the application's cookieReadReg3 reads it) */
#if SOURCE_0102
#define POWER_COOKIE_REG	0x06
#define POWER_COOKIE		cookieRegs[3]
#define POWER_COOKIE_BIT	0x08
#else
#define POWER_COOKIE_REG	0x03
#define POWER_COOKIE		cookieRegs[0]
#define POWER_COOKIE_BIT	0x80
#endif

/* the Cookie's bit set */
unsigned char powerCookieSet(void)
{
	unsigned char result;

#if FW_SINCE(0x0100060D)
	cookieReadReg3();
#endif
	elmoCommand[0] = POWER_COOKIE_REG;
	elmoCommand[1] = POWER_COOKIE.byte[0] | POWER_COOKIE_BIT;
	elmoCommand[2] = POWER_COOKIE.byte[1];
	result = cookieWrite(elmoCommand, 3);
	if (result == 0)
		POWER_COOKIE.byte[0] = elmoCommand[1];
	return result;
}

/* and clear, unless the power status holds it; only while chargeVbus is set */
unsigned char powerCookieClear(void)
{
	unsigned char result;

	result = 0;
#if FW_SINCE(0x0100060D)	/* 0x0100060D: only while powerCookieHold holds nothing, register 3 read back first */
	if (!powerStatus.bits.cookieLock0 && !powerStatus.bits.cookieLock1 && !chargeCookieHeld) {
		cookieReadReg3();
#else
	if (!powerStatus.bits.cookieLock0 && !powerStatus.bits.cookieLock1 && chargeVbus) {
#endif
		elmoCommand[0] = POWER_COOKIE_REG;
		elmoCommand[1] = POWER_COOKIE.byte[0] & (unsigned char)~POWER_COOKIE_BIT;
		elmoCommand[2] = POWER_COOKIE.byte[1];
		result = cookieWrite(elmoCommand, 3);
		if (result == 0)
			POWER_COOKIE.byte[0] = elmoCommand[1];
	}
	return result;
}

unsigned char powerRmrOn(void)
{
	unsigned char result;
	unsigned int mask;

	if (POWER_RMR_MASK & POWER_RMR_BIT) {
		result = 0;
	} else {
		powerWaitTimers(0x1000);
		mask = POWER_RMR_MASK | POWER_RMR_BIT;
		elmoCommand[0] = POWER_RMR_REG;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			POWER_RMR_MASK = mask;
			powerSleep2(0x0d);
		}
	}
	return result;
}

/* whatever the RMR's state */
unsigned char powerRmrOff(void)
{
	unsigned char result;
	unsigned int mask;

#if UPD_0127	/* the factory's: only while on */
	if (POWER_RMR_MASK & POWER_RMR_BIT) {
		mask = POWER_RMR_MASK & ~POWER_RMR_BIT;
		elmoCommand[0] = POWER_RMR_REG;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			POWER_RMR_MASK = mask;
			powerStartTimer(0x1000, POWERSEQ_TIMER(0x0d), 0x4b);
		}
	} else {
		result = 0;
	}
#else
	mask = POWER_RMR_MASK & ~POWER_RMR_BIT;
	elmoCommand[0] = POWER_RMR_REG;
	elmoCommand[1] = ((unsigned char *)&mask)[1];
	elmoCommand[2] = (unsigned char)mask;
	result = elmoWrite(elmoCommand, 3);
	if (result == 0) {
		POWER_RMR_MASK = mask;
#if FW_SINCE(0x0100060D)	/* the application's timer numbers, two lower since 0x0100060B */
		powerStartTimer(0x1000, 0x0d, 0x4b);
#else
		powerStartTimer(0x1000, 0x0f, 0x4b);
#endif
	}
#endif
	return result;
}

unsigned char powerSdOn(void)
{
	unsigned char result;
	unsigned int mask;

	if (elmoStatusMask.reg[0] & 0x0001) {
		result = 0;
	} else {
		powerWaitTimers(0x2000);
		mask = elmoStatusMask.reg[0] | 0x0001;
		elmoCommand[0] = 0xa0;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			elmoStatusMask.reg[0] = mask;
#if SOURCE_0102	/* 0x00801000's: started with no count */
			timerStart(TIMER(0x14), 0);
#else
			timerStart(TIMER(0x14), 1);
#endif
		}
	}
	return result;
}

unsigned char powerSdOff(void)
{
	unsigned char result;
	unsigned int mask;

	if (elmoStatusMask.reg[0] & 0x0001) {
		mask = elmoStatusMask.reg[0] & 0xfffe;
		elmoCommand[0] = 0xa0;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			elmoStatusMask.reg[0] = mask;
			timerStop(TIMER(0x14));
			sleepFactorSet10(0);
#if FW_SINCE(0x0100060D)
			powerStartTimer(0x2000, POWERSEQ_TIMER(0x0e), 0x11f);
#else
			powerStartTimer(0x2000, 0x10, 0x11f);
#endif
		}
	} else {
		result = 0;
	}
	return result;
}

unsigned char powerMultiCnOn(void)
{
	unsigned char result;
	unsigned int mask;

	if (elmoRegAB & 0x8000) {
		result = 0;
	} else {
		mask = elmoRegAB | 0x8000;
		elmoCommand[0] = 0xab;
		elmoCommand[1] = ((unsigned char *)&mask)[1];
		elmoCommand[2] = (unsigned char)mask;
		result = elmoWrite(elmoCommand, 3);
		if (result == 0) {
			elmoRegAB = mask;
			powerSleep2(0x28);
		}
	}
	return result;
}

unsigned char powerMultiCnOff(void)
{
	unsigned char result;
	unsigned int mask;

	mask = elmoRegAB & 0x7fff;
	elmoCommand[0] = 0xab;
	elmoCommand[1] = ((unsigned char *)&mask)[1];
	elmoCommand[2] = (unsigned char)mask;
	result = elmoWrite(elmoCommand, 3);
	if (result == 0) {
		elmoRegAB = mask;
		powerSleep2(0x64);
	}
	return result;
}

/* timer 0x13 (powerAccOn) */
void powerAccTimer(void)
{
	sleepFactorSet2(1);
}

/* timer 0x14 (powerSdOn) */
void powerSdTimer(void)
{
	sleepFactorSet10(1);
}

void powerSeqInit(void)
{
	struct TimerHandler handler;

	handler.handler = powerAccTimer;
	timerSetHandler(TIMER(0x13), &handler);
	handler.handler = powerSdTimer;
	timerSetHandler(TIMER(0x14), &handler);
}
#if FW_SINCE(0x0100060D)

/* the application's Cookie hold and release, empty here */
void powerCookieHold(void)
{
}

void powerCookieRelease(void)
{
}

/* the 3G modem's power: at the suspend, both */
unsigned char powerBbmcCycle(void)
{
	powerBbmcOff();
	return powerBbmcOn();
}

unsigned char powerBbmcOff(void)
{
	unsigned char result;

	result = 0;
	BOARD_BBMC_HOST_LINE = 0;
	BOARD_BBMC_POWER = 0;
	bbmcSetOff();
	if ((unsigned char)input2Bit0Get() == 1 && (unsigned char)bbmcGetMode() == 0) {
		BOARD_BBMC_START = 1;
		powerSleep2(0x14);
		BOARD_BBMC_START = 0;
	}
	return result;
}

unsigned char powerBbmcOn(void)
{
	unsigned char result;

	if ((unsigned char)bbmcGetMode()) {
		BOARD_BBMC_PULSE = 1;
		powerWaitInput(1, 0x4e2);
		BOARD_BBMC_PULSE = 0;
		if ((unsigned char)input2Bit0Get() == 0)
			return 0;
		return 2;
	}
	if ((unsigned char)input2Bit0Get() == 1) {
		powerWaitInput(1, configGet()->bbmcPowerDelay);
		if ((unsigned char)input2Bit0Get())
			powerBbmcPulse();
		powerSleep2(0x20);
		if ((unsigned char)input2Bit1Get() == 0) {
			sleepFactorSet9(0);
			result = 0;
		} else {
			result = 2;
		}
	} else {
		result = 0;
	}
	if (result)
		bbmcWake();
	return result;
}

/* the 3G modem's P3.3 pulse, 0x0e74 long */
void powerBbmcPulse(void)
{
	BOARD_BBMC_PULSE = 1;
	powerSleep2(0x0e74);
	BOARD_BBMC_PULSE = 0;
}
#endif

#if SOURCE_0102
/* 0x00801000's: DOL-1001's USB and HDMI CEC powers, nothing to switch (and nothing calls them) */
unsigned char powerUsbOn(void)
{
	unsigned char result;

	result = 0;
	return result;
}

unsigned char powerUsbOff(void)
{
	unsigned char result;

	result = 0;
	return result;
}

unsigned char powerHdmiCecOn(void)
{
	unsigned char result;

	result = 0;
	return result;
}

unsigned char powerHdmiCecOff(void)
{
	unsigned char result;

	result = 0;
	return result;
}
#endif
