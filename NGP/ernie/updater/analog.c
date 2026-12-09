/*
 * 0x0100060D's multi connector read: its level on ANI11 (analogMultiCnLevels' limits), read
 * until two readings in a row agree on a new level, at most ten times 8 ms apart.
 */
#pragma sfr
#pragma nop

#include "ernie.h"
#include "analog.h"
#if SOURCE_0103
#include "adc.h"
#endif
#include "sleepfactor.h"
#include "updater.h"
#if BOARD_USS1001 && SOURCE_0104
#include "battery.h"
#include "input.h"
#include "timer.h"
#endif

#if BOARD_USS1001
/*
 * The slim's (USS-1001): analog input 0x0010's level by its whole result, as the application's
 * (app/analog.c), read once from each main loop's multi connector check.
 */
#include "adc.h"

struct AnalogLevelWide {
	unsigned int	limit;
	unsigned int	level;
};

/* its result, its level, the one before and the one reported (0xfe: none yet) */
static struct {
	unsigned int	input;
	unsigned char	level;		/* of the last reading */
	unsigned char	previous;	/* of the one before */
	unsigned char	reported;
} analogInput10;

/* a reset starts the levels afresh; the application's are kept otherwise */
void analogInput10Init(void)
{
	if (updReset) {
		analogInput10.reported = 0xfe;
		analogInput10.level = 0xfe;
		analogInput10.previous = 0xfe;
	}
	analogInput10.input = 0;
}

/* the level of the first of count levels whose limit the input reaches; 0xff if none */
static unsigned int analogLevelFindWide(unsigned int input, const struct AnalogLevelWide *levels,
					unsigned char count)
{
	unsigned char i;

	for (i = 0; i < count; i++) {
		if (levels->limit <= input)
			return levels->level;
		levels++;
	}
	return 0xff;
}

/* the level reported: a new one once two readings in a row agree on it, then sleep factor 14
   and event 0x7a */
unsigned char analogReadMultiCn(void)
{
#if ADC_AVERAGE	/* the slim's 0x0105: the averaged result's limits */
	struct AnalogLevelWide levels[12] = {
		{ 0xe6c0, 0 }, { 0xde40, 1 }, { 0xcd80, 0xff }, { 0xc440, 2 }, { 0xb640, 3 },
		{ 0xa240, 0xff }, { 0x90c0, 4 }, { 0x87c0, 0xff }, { 0x7b00, 5 }, { 0x0580, 0xff },
		{ 0x0140, 6 }, { 0x0000, 7 },
	};
#else
	struct AnalogLevelWide levels[12] = {
		{ 0xe900, 0 }, { 0xde40, 1 }, { 0xce00, 0xff }, { 0xc440, 2 }, { 0xb640, 3 },
		{ 0xa1c0, 0xff }, { 0x9140, 4 }, { 0x8840, 0xff }, { 0x7a80, 5 }, { 0x0580, 0xff },
		{ 0x0140, 6 }, { 0x0000, 7 },
	};
#endif

	adcOpen();
#if ADC_AVERAGE
	analogInput10.input = adcRead(6, 1);
#else
	analogInput10.input = adcRead(6);
#endif
	analogInput10.level = analogLevelFindWide(analogInput10.input, levels, 12);
	if (analogInput10.level == analogInput10.previous &&
	    analogInput10.level != analogInput10.reported) {
		analogInput10.reported = analogInput10.level;
		if (analogInput10.reported == 0)
			sleepFactorSet14(0);
		else
			sleepFactorSet14(1);
		updEventSet(0x7a);
	}
	analogInput10.previous = analogInput10.level;
	adcClose();
	return analogInput10.reported;
}

#if ADC_AVERAGE
/* the slim's 0x0105: the battery's measures, the application's (input.c and analog.c) read
   polled, ANI7 and ANI8 eight times each on step 1, ANI9 on step 0, with P7.7 high */
struct InputMeasure inputMeasure;

/* one step of a run; the averages once the last run is in, then the gauge's update */
void analogMeasureStep(void)
{
	unsigned char i;

	P7.7 = 1;
	for (i = 40; i != 0; i--)
		NOP();
	adcOpen();
	switch (inputMeasure.step) {
	case 1:
		inputMeasure.sum[0] += adcRead(7, 8);
		inputMeasure.count[0]++;
		inputMeasure.sum[1] += adcRead(8, 8);
		inputMeasure.count[1]++;
		break;
	case 0:
		inputMeasure.sum[2] += adcRead(9, 8);
		inputMeasure.count[2]++;
		break;
	}
	adcClose();
	P7.7 = 0;
	if (inputMeasure.done && inputMeasure.step == 0) {
		timerGetRtcTicks(&inputMeasure.ticks);
		if (inputMeasure.count[0] != 0)
			inputMeasure.average[0] = inputMeasure.sum[0] / inputMeasure.count[0];
		if (inputMeasure.count[1] != 0)
			inputMeasure.average[1] = inputMeasure.sum[1] / inputMeasure.count[1];
		if (inputMeasure.count[2] != 0)
			inputMeasure.average[2] = inputMeasure.sum[2] / inputMeasure.count[2];
		inputMeasure.done = 0;
		batteryUpdate();
	}
}

/* the three averages at once (batteryPowerOn's measure) */
void analogMeasureNow(void)
{
	unsigned char i;

	P7.7 = 1;
	for (i = 40; i != 0; i--)
		NOP();
	adcOpen();
	inputMeasure.average[0] = adcRead(7, 8);
	inputMeasure.average[1] = adcRead(8, 8);
	inputMeasure.average[2] = adcRead(9, 8);
	adcClose();
	P7.7 = 0;
}

/* two functions nothing calls, each taking a 32-bit value (AX and BC) it does not read */
void analogReserved0(unsigned long value)
{
}

void analogReserved1(unsigned long value)
{
}
#endif
#else
/* the level of the first of count levels whose limit the input reaches; 0xff if none */
unsigned char analogLevelFind(unsigned char input, const struct AnalogLevel *levels,
			      unsigned char count)
{
	unsigned char i;

	for (i = 0; i < count; i++) {
		if (levels->limit <= input)
			return levels->level;
		levels++;
	}
	return 0xff;
}

/* the multi connector's input: ANI11 (0x00801000's ANI6) */
#if SOURCE_0102
#define ANALOG_MULTICN_CHANNEL	0x06
#else
#define ANALOG_MULTICN_CHANNEL	0x0b
#endif

/* the multi connector's level, 0xff if no two readings agreed */
unsigned char analogReadMultiCn(void)
{
	unsigned char input;
	unsigned char last;
	unsigned char found;
	unsigned char level;
	unsigned char i;
	struct AnalogLevel levels[7] = {
		{ 0xe3, 6 }, { 0xc4, 5 }, { 0x99, 4 }, { 0x69, 3 }, { 0x40, 2 }, { 0x1d, 1 },
		{ 0x00, 0 },
	};

	sleepFactorSet6(0);
	level = 0xff;
	found = 0xff;
	last = 0xff;
	input = 0;
#if SOURCE_0103	/* the PS TV's: the application's adc.c, polled */
	adcOpen();
#elif SOURCE_0102	/* 0x00801000's: the RL78's converter, as the application's adcOpen */
	ADCEN = 1;
	ADPC = 0x08;
	ADM0 = 0x0e;
	ADM1 = 0x00;
	ADM2 = 0x60;
	ADUL = 0xff;
	ADLL = 0x00;
	ADCE = 1;
	ADIF = 0;
	ADMK = 1;
#else
	ADCEN = 1;
	ADCE = 1;
	ADPC = 0x0b;
	ADM = 0x03;
	ADMK = 1;
#endif
	for (i = 0; i < 10; i++) {
#if SOURCE_0103
		input = adcRead(0x0b) >> 8;
#else
		ADIF = 0;
		ADS = ANALOG_MULTICN_CHANNEL;
		ADCS = 1;
		while (!ADIF)
			;
		input = ADCRH;
#endif
		found = analogLevelFind(input, levels, 7);
		if (found == last && found != level) {
			level = found;
			sleepFactorSet6(1);
			sleepFactorSet5(1);
			break;
		}
		last = found;
		powerWaitLong(8);
	}
#if SOURCE_0103
	adcClose();
#else
	ADCS = 0;
	ADCE = 0;
	ADIF = 0;
	ADCEN = 0;
#endif
	return level;
}
#endif
