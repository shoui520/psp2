/*
 * The charge (app/charge.c): the Cookie's status registers 1 and 2, the power status (host
 * command 0x0800) made from them, the battery's readings and the charge's sleep factors.
 */
#ifndef ERNIE_CHARGE_H
#define ERNIE_CHARGE_H

#include "ernie.h"
#include "board.h"

/* the charge of 0x0104 (DOL-1002's, also the slim's 0x0105: USS-1002): the serial operation's
   mode and host command 0x0903 */
#define CHARGE_0104		(SOURCE_0104 && (BOARD_DOL1001 || BOARD_USS1001))

/* the Cookie's status register 1 (cookieReadStatus1), which the power status copies
   (chargeSetPowerStatus) */
union CookieStatus1 {
	unsigned int	word;
	unsigned char	byte[2];
	struct {
		unsigned char	ac:1;		/* the power status's bit 5 */
		unsigned char	battery:1;	/* bit 6: 0x40 a Vita's, 0x60 a PS TV's */
		unsigned char	charging:1;	/* bit 7 */
		unsigned char	level:2;	/* the power status's bits 14-15 */
		unsigned char	state:3;	/* 4: powerCookieHold holds */
		unsigned char	reserved:4;
		unsigned char	status1:1;	/* the power status's bit 1 */
		unsigned char	status2:1;	/* bit 2 */
		unsigned char	status3:2;	/* bits 3-4 */
	} bits;
};

/* register 2 (cookieReadStatus2) */
union CookieStatus2 {
	unsigned int	word;
	unsigned char	byte[2];
#if (SOURCE_0103 || SOURCE_0102) && !BOARD_DOL1001
	/* the slim's (and 0x00801000's): three bits of the USB status, one lower, and three of the
	   supply */
	struct {
		unsigned char	reserved1:1;
		unsigned char	supply:3;	/* the power status's bits 16-18 */
		unsigned char	reserved2:4;
		unsigned char	reserved3:1;
		unsigned char	usb:3;		/* the power status's bits 8-10 (0x089a) */
		unsigned char	boost:1;	/* set while charging: a battery put in is boosted
						   (chargeUpdate) */
		unsigned char	reserved4:1;
		unsigned char	vbus:1;		/* the power status's bits 22-23 */
		unsigned char	reserved5:1;
	} bits;
#else
	struct {
		unsigned char	reserved1;
		unsigned char	reserved2:2;
		unsigned char	usb:2;		/* the power status's bits 8-9 (0x089a) */
		unsigned char	reserved3:2;
		unsigned char	vbus:1;
		unsigned char	vbusCharge:1;	/* set: chargeSetCurrent at each update */
	} bits;
#endif
};

/* a battery temperature range, while the temperature is below its limit (limit[1] when it
   fell or held since the last change of range) */
struct ChargeTempLevel {
	unsigned int	limit[2];
	unsigned char	setting1;		/* cookieCtrlChargingCurrent's; 0xff: no charge */
	unsigned char	setting2;		/* cookieCtrlReg8's; 0xff: left as it is */
};

/* the battery temperature's range (chargeTempUpdate) */
struct ChargeTemp {
	unsigned char	setting1;		/* the settings in force */
	unsigned char	setting2;
	unsigned char	level;			/* the range in force */
	unsigned char	read;			/* this read's range */
	unsigned char	readLast;		/* and the last read's: a range is taken when two
						   reads agree */
	unsigned int	temp;			/* the temperature at the last change of range */
};

/* a battery temperature alarm's limits: on at high or above, off at low or below, each held
   for its time before the alarm's handler runs */
struct ChargeAlarmLimit {
	unsigned int	high;
	unsigned int	low;
	unsigned int	holdOn;			/* in RTC ticks */
	unsigned int	holdOff;
	unsigned char	bicTemp;		/* set: the BIC's temperature, else the battery's */
};

union ChargeAlarmFlags {
	unsigned char	byte;
	struct {
		unsigned char	on:1;		/* the alarm as its handler last saw it */
		unsigned char	over:1;		/* the temperature past the limits */
		unsigned char	overLast:1;	/* and at the last check */
		unsigned char	reserved:5;
	} bits;
};

/* a battery temperature alarm (chargeAlarmUpdate) */
struct ChargeAlarm {
	unsigned int	since;			/* the ticks when over last changed */
	union ChargeAlarmFlags flags;
	void		(*handler)(void);
};

/* the alarms on, as their handlers set them */
union ChargeAlarmsOn {
	unsigned char	byte;
	struct {
		unsigned char	alarm0:1;
		unsigned char	alarm1:1;
		unsigned char	alarm2:1;
		unsigned char	alarm3:1;	/* the slim's 0x0105 */
		unsigned char	reserved:4;
	} bits;
};

/* a battery level: at or below it when the remaining capacity or the voltage is (both, with
   bit 15 of remainCap) */
struct ChargeLevel {
	unsigned int	remainCap;
	unsigned int	volt;
};

#if (defined(ERNIE_UPDATER) && !FW_SINCE(0x0100060D)) || !FW_SINCE(0x00090903)
/* the updater's before 0x0100060D and 0x00090804's, an older revision: no alarms and no timer
   0x1f */
struct Charge {
	unsigned int	flags;			/* as the application's */
	unsigned int	flagsRead;
	unsigned int	flagsLast;
	unsigned int	batteryRemainCap;
	unsigned int	batteryVolt;
	unsigned int	batteryTemp;
#if defined(ERNIE_UPDATER) || FW_SINCE(0x00090203)	/* 0x00090009 has no BIC temperature */
	unsigned int	batteryBicTemp;
#endif
#if defined(ERNIE_UPDATER) || FW_SINCE(0x00090006)	/* 0x00080504 has none */
	unsigned int	batteryLifePercent;
#endif
	unsigned int	batteryTempC;
#if defined(ERNIE_UPDATER) || FW_SINCE(0x00090203)
	unsigned int	batteryBicTempC;
#endif
	unsigned int	acDelay;		/* timer 0x18's, the update's period */
#if defined(ERNIE_UPDATER) || FW_SINCE(0x00090006)	/* 0x00080504: chargeTempTicks and
							   chargeCheckTicks */
	unsigned int	tempTicks;		/* not used by the updater */
	unsigned int	checkTicks;		/* 0x00090804's: the RTC's ticks at the update */
#endif
};
#else
/* the application's, and since 0x0100060D the updater's, which has no timer 0x1f */
struct Charge {
#if FW_SINCE(0x01000104) && !defined(ERNIE_UPDATER)
	unsigned char	timer1fPending;		/* cleared when timer 0x1f runs */
#endif
#if BOARD_DOL1001
	unsigned int	thermalTemp;		/* DOL-1001: the temperature sensor's, in 0.1 K
						   (chargeSetTemp) */
#endif
	unsigned int	flags;			/* the battery's levels (chargeReadFlags), each
						   taken when two reads agree; 15: no battery */
	unsigned int	flagsRead;		/* this update's read */
	unsigned int	flagsLast;		/* and the last one's */
	unsigned int	batteryRemainCap;	/* the battery's readings: with no Cookie the */
	unsigned int	batteryVolt;		/* settings' */
	unsigned int	batteryTemp;		/* in 0.1 K */
	unsigned int	batteryBicTemp;
	unsigned int	batteryLifePercent;
	unsigned int	batteryTempC;		/* in 0.1 degrees C */
	unsigned int	batteryBicTempC;
	unsigned int	acDelay;		/* timer 0x17's, the update's period */
	unsigned int	tempTicks;		/* the RTC's ticks at the last update past 0x79 */
	unsigned int	checkTicks;		/* and at the last chargeAlarmUpdate */
	union ChargeAlarmsOn alarmsOn;
	struct ChargeAlarm alarms[4];
};
#endif

#if SOURCE_0103
/* the slim's boost of a battery put in while charging (chargeUpdate) */
union ChargeBoost {
	unsigned int	word;
	unsigned char	byte;		/* cleared whole by the slim's 0x0105 chargeInit */
	struct {
		unsigned int	running:1;	/* chargeBoostTicks holds its start */
		unsigned int	done:1;		/* cookieCtrlReg3Bit12 set; cleared with it */
		unsigned int	reserved:14;
	} bits;
};
#endif

/* the power status (host command 0x0800), from the Cookie's status registers (chargeSetPowerStatus) */
union PowerStatus {
#if SOURCE_0103 || SOURCE_0102
	unsigned long	value;		/* read whole (0x0104's hostCommandPowerStatus) */
	unsigned int	word[2];	/* the slim's: two bytes more (0x0800) */
	unsigned char	byte[4];
#else
	unsigned int	word;
	unsigned char	byte[2];
#endif
	struct {
		unsigned char	reserved0:1;
		unsigned char	status1:1;	/* the Cookie's status 1's bits 12-15 */
		unsigned char	status2:1;
		unsigned char	status3:2;
		unsigned char	ac:1;		/* its bits 0-2; with no Cookie 0x60 */
		unsigned char	battery:1;
		unsigned char	charging:1;
#if SOURCE_0103 || SOURCE_0102
		unsigned char	usb:4;		/* the USB status's bits 1-3 (0x089a) */
#else
		unsigned char	usb:2;		/* the USB status's bits 2-3 (0x089a) */
		unsigned char	reserved1:2;
#endif
		unsigned char	cookieLock0:1;	/* either set: the Cookie's register 3 keeps */
		unsigned char	cookieLock1:1;	/* its bits (powerCookieClear, cookieCtrlChargeAc) */
		unsigned char	level:2;	/* the Cookie's status 1's bits 3-4 */
#if SOURCE_0103 || SOURCE_0102
		unsigned char	supply:4;	/* the Cookie's status 2's bits 1-3 */
		unsigned char	reserved2:2;
		unsigned char	vbus1:1;	/* both its VBUS */
		unsigned char	vbus2:1;
#endif
	} bits;
};


#if FW_SINCE(0x00090203) && !FW_SINCE(0x01000104)
extern __sreg unsigned char chargeLedBlinking;	/* the charge LED's blink runs (chargeLedSetBlink) */
extern __sreg unsigned char chargeLedBlinkOn;	/* and is lit */
#elif !FW_SINCE(0x00090203)
extern unsigned char chargeLedBlinkOn;		/* 0x00090009's, task 5's: cleared, never read */
#endif
extern __sreg union CookieStatus1 cookieStatus1;
extern __sreg union CookieStatus2 cookieStatus2;
extern __sreg union PowerStatus powerStatus;
#if CHARGE_0104
/* DOL-1002's: a word, factor 22 in its high byte's bit 0 (bits 6 and 7 unused on DOL-1002,
   USS-1002's factors 29 and 28) */
union ChargeFactors {
	unsigned int	word;
	struct {
		unsigned int	status3:1;
		unsigned int	status4:1;
		unsigned int	factor16:1;
		unsigned int	factor17:1;
		unsigned int	factor18:1;
		unsigned int	factor19:1;
		unsigned int	factor29:1;
		unsigned int	factor28:1;
		unsigned int	factor22:1;
		unsigned int	factor23:1;
	} bits;
};
#elif SOURCE_0103
/* the slim's: the same bits as fields */
union ChargeFactors {
	unsigned char	byte;
	struct {
		unsigned char	status3:1;
		unsigned char	status4:1;
		unsigned char	factor16:1;
		unsigned char	factor17:1;
		unsigned char	factor18:1;
		unsigned char	factor19:1;
		unsigned char	factor22:1;
		unsigned char	factor23:1;
	} bits;
};
#endif
#if SOURCE_0103
extern __sreg union ChargeFactors chargeFactors;
#define CHARGE_FACTOR_STATUS3	chargeFactors.bits.status3
#define CHARGE_FACTOR_STATUS4	chargeFactors.bits.status4
#define CHARGE_FACTOR_16	chargeFactors.bits.factor16
#define CHARGE_FACTOR_17	chargeFactors.bits.factor17
#define CHARGE_FACTOR_18	chargeFactors.bits.factor18
#define CHARGE_FACTOR_19	chargeFactors.bits.factor19
#define CHARGE_FACTOR_22	chargeFactors.bits.factor22
#define CHARGE_FACTOR_23	chargeFactors.bits.factor23
#else
extern __sreg unsigned char chargeFactors;	/* the charge's sleep factors: 0 status 3 (the AC or
						   the USB status's bit 1), 1 status 4, 2-5 16-19,
						   6 22, 7 23 */
#define CHARGE_FACTOR_STATUS3	chargeFactors.0
#define CHARGE_FACTOR_STATUS4	chargeFactors.1
#define CHARGE_FACTOR_16	chargeFactors.2
#define CHARGE_FACTOR_17	chargeFactors.3
#define CHARGE_FACTOR_18	chargeFactors.4
#define CHARGE_FACTOR_19	chargeFactors.5
#define CHARGE_FACTOR_22	chargeFactors.6
#define CHARGE_FACTOR_23	chargeFactors.7
#endif
extern __sreg unsigned char chargeControl;	/* 0: transition 0x16 due at the AC (chargeUpdate);
						   1: the AC's charge on (0x0892) */
extern __sreg struct ChargeTemp chargeTemp;
extern __sreg unsigned char chargeCurrent;	/* the charge setting sent (cookieCtrlSupplyCurrentUsb); 0xff none */
#if SOURCE_0103
extern __sreg volatile unsigned char chargeUsbMode;	/* the USB status's mode (0x089a) */
#else
extern __sreg unsigned char chargeUsbMode;	/* the USB status's mode (0x089a) */
#endif
#if FW_SINCE(0x00090903)
extern __sreg unsigned char chargeUsbHold;	/* 0xff: mode 5 while charging; no transition 0x0f */
#endif
extern __sreg unsigned char chargeVbus;		/* the VBUS charge's bits (0x0893; 0x00090804: on) */
extern __sreg unsigned char chargeBbmcVersion;	/* the 3G modem's version at the last update */
#if FW_SINCE(0x00090903)
extern __sreg unsigned char chargeCookieSetting;	/* cookieCtrlSupplyCurrentAc's (alarm 2) */
#endif
#if FW_SINCE(0x01000107)
extern __sreg unsigned char chargeCookieHeld;	/* powerCookieHold's */
#endif
#if SOURCE_0103
/* the slim's: the status registers at the last update */
extern __sreg union CookieStatus1 chargeStatus1Last;
extern __sreg union CookieStatus2 chargeStatus2Last;
extern __sreg unsigned int chargeBoostTicks;	/* the RTC's ticks when the boost started */
extern __sreg union ChargeBoost chargeBoost;
extern __sreg unsigned char chargeTempSetting;	/* the USB supply's setting the battery's
						   temperature allows (chargeSetCurrent) */
extern __sreg unsigned char chargeManualMode;	/* chargeSetManualMode's: 1 on, 0 off, 0xff
						   not set */
#if CHARGE_0104
extern __sreg unsigned char chargeCommand0903[2];	/* read by host command 0x0903; nothing writes it */
extern __sreg unsigned char chargeSerialMode;	/* chargeSetSerialMode's */
extern unsigned char chargeSetSerialMode(unsigned char mode);
#endif
extern __sreg unsigned char chargeUsbState;	/* the slim's USB supply: 0 connected (P7.5 low), 6 and 7
						   its checks (chargeUsbChanged) */
extern __sreg unsigned char chargeUsbWait;	/* the USB's checks left until it settles */
extern __sreg unsigned char chargeUsbTicks;	/* and the ticks between them */
#endif
extern struct Charge charge;

extern void chargeInit(void);
extern void chargeTransition(int transition);
extern void chargeUpdate(void);
extern void chargeSetPowerStatus(void);
extern unsigned int chargeReadFlags(void);
extern void chargeTempUpdate(unsigned int temp, struct ChargeTemp *t);
extern void chargeAlarmUpdate(void);
extern void chargeAlarmInit(void);
extern void chargeTimer(void);
extern void chargeCookieTimer(void);
extern void chargeTimer1f(void);
extern void chargeUpdateSoon(void);
#if FW_SINCE(0x0100060B)
extern void chargeUpdateLater(void);
#endif
#if SOURCE_0103
extern unsigned char chargeSetCurrent(void);
#else
extern int chargeSetCurrent(void);
#endif
#if defined(ERNIE_UPDATER) && !FW_SINCE(0x0100060D)
extern unsigned char chargeMayStart(void);
#else
extern int chargeMayStart(void);
#endif
extern int chargeAlarm0On(void);
extern char chargeBatteryLevel9(void);
extern char chargeBatteryLevel0(void);
extern char chargeBatteryLevel1(void);
#if CHARGE_0104
extern int chargeBatteryReady(void);
extern int chargeBatteryReadyUsb(void);
struct ChargeBatteryBars {
	unsigned char	count;			/* the bars: 4 */
	unsigned char	lit;			/* those lit */
};
extern void chargeGetBatteryBars(struct ChargeBatteryBars *out);
#endif
extern void chargeSetBattery(void);
#if defined(ERNIE_UPDATER) && !FW_SINCE(0x0100060D)
extern unsigned char chargeBbmcChanged(void);
#else
extern int chargeBbmcChanged(void);
#endif
extern void chargeResetBattery(void);
extern void chargeTimerStart(unsigned int ticks);
#if CHARGE_0104
extern void chargeTimerSet(unsigned char on);
#define chargeTimerStop()	chargeTimerSet(0)
#else
extern void chargeTimerStop(void);
#endif
extern unsigned char chargeGetAc(void);
extern unsigned char chargeGetCharging(void);
#if FW_SINCE(0x01000107)
extern void chargeReadTempVolt(unsigned int *value);
#endif
extern void chargeTimer1fStart(void);
extern void chargeTimer1fStop(void);
extern void chargeSetAcDelay(void);
#if SOURCE_0103
extern unsigned char chargeUsbPower(void);
extern unsigned char chargeUsbDongle(void);
#if APP_SINCE(0x01030511)
extern unsigned char chargeUsbDebug(void);
#endif
extern unsigned char chargeUsbMultiCn2(void);
extern unsigned char chargeExternalPower(void);
extern unsigned char chargeUsbIs1(void);
extern unsigned char chargeUsbIs2(void);
extern unsigned char chargeVbusActive(void);
/* the slim's manual charge mode (0x08c0; 0x0840): 1 on, 0 off, 0xff it could not be set */
extern unsigned char chargeSetManualMode(unsigned char on);
extern unsigned char chargeGetManualMode(void);
#if BOARD_DOL1001
extern void chargeSetTemp(unsigned int temperature);
#endif
extern unsigned char chargeManualOn(void);
extern unsigned char chargeManualOff(void);
extern void chargeUsbModeUpdate(void);
#if CHARGE_0104
extern unsigned char chargeLimitCurrent(unsigned char current);
#endif
extern int chargeUsbRequestUpdate(void);
extern void chargeUsbChanged(void);
#if APP_SINCE(0x01030511) || CHARGE_0104
extern unsigned char chargeUsbCurrent(void);
#endif
extern char chargeBatteryLevel3(void);
/* bit 0: the USB connected (P7.5 low); bit 7: set as it changes, task 5 not asked to update */
extern __sreg unsigned char chargeUsbState;
#else
#if SOURCE_0102
extern unsigned char chargeUsbPower(void);
#endif
extern int chargeUsbIs1(void);
extern int chargeUsbIs2(void);
#endif

#endif
