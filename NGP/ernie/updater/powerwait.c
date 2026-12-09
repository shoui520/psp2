/*
 * The power sequences' waits, as the updater has them: each on TM03 (31.25 kHz), polled; the
 * sleeps, the timers and the wait for the power input are TM03 waits too.
 */
#pragma sfr
#pragma NOP

#include "ernie.h"
#include "board.h"
#include "updater.h"

static unsigned int powerWaitReserved[2];
unsigned int powerTimers;

void powerWaitInit(void)
{
#if SOURCE_0103 || SOURCE_0102
	/* the PS TV's (and 0x00801000's): started only when it is not running */
#if CHIP_RL78 && !SOURCE_0102	/* the slim's reads TE0L first */
	if (!(TE0L & 0x08))
#else
	if (!(0x08 & TE0L))
#endif
		TS0L = 0x08;
#else
	TS0L = 0x08;
#endif
	TMIF03 = 0;
}

void powerWaitMs(unsigned int ms)
{
	powerWaitInit();
	TDR03 = (unsigned long)ms * 1000 / 32 + (ms * 1000 % 32 ? 1 : 0);
	TS0L = 0x08;
	while (!TMIF03)
		NOP();
	TT0L = 0x08;
#if !SOURCE_0103 && !SOURCE_0102
	TMMK03 = 1;
#endif
}

void powerSleep(unsigned int ms)
{
	powerWaitMs(ms);
}

void powerSleep2(unsigned int ms)
{
	powerWaitMs(ms);
}

/* the power input: P12.6 (0x00801000's P11.0) */
#if SOURCE_0102
#define POWER_INPUT_PIN		P11.0
#else
#define POWER_INPUT_PIN		P12.6
#endif

/* until the power input is low in two samples 8 ms apart */
void powerWaitInput(unsigned char edges, unsigned int timeout)
{
#if !SOURCE_0103	/* the PS TV's: nothing */
	unsigned char last;
	unsigned char level;

	last = 0;
	level = 0;
	while (!(level & last)) {
		powerWaitMs(8);
		last = level;
		level = ~POWER_INPUT_PIN & 1;
	}
#endif
}

/* until the timers of the bits ran out */
void powerWaitTimers(unsigned int bits)
{
	while (bits & powerTimers)
		powerWaitMs(10);
}

/* the timer's wait, at once */
void powerStartTimer(unsigned int bits, unsigned char id, unsigned int ticks)
{
	powerWaitMs(ticks);
}
