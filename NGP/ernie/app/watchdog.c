/*
 * The host's watchdog: the host arms it (command 0x0083) with a timeout and a mode, and
 * kicks it (0x0085) before the timeout runs out; when it does run out, transition 0x35 (0x00090804's 0x32) is
 * run (in mode 0). At a power-on it takes the setting of the settings block, or keeps the
 * one it had (watchdogKeep).
 */
#include <string.h>

#include "config.h"
#if SOURCE_0103
#include "eventlog.h"
#endif
#include "state.h"
#include "timer.h"
#include "watchdog.h"
#ifdef ERNIE_UPDATER
#include "../updater/updater.h"
#endif

static void watchdogExpire(void);

union Watchdog watchdog;

/* a power-on's: the watchdog's setting, and the watchdog started or stopped by it */
int watchdogSetup(void)
{
	struct TimerHandler handler;
	union Watchdog *setting;
	union ConfigWatchdogKeep *keep;
	union PowerRequest *factor;

	factor = stateGetWakeupFactor();
	handler.handler = watchdogExpire;
	timerSetHandler(WATCHDOG_TIMER, &handler);
	keep = &configGet()->watchdogKeep;
#if (defined(ERNIE_UPDATER)) && (SOURCE_0103 || UPD_0127)
	/* the PS TV's updater (and the IRS-1001 boards' factory one): the config's setting when it started from the reset, the one it
	   keeps after an update (the slim's 0x0105 updater asks updater.c) */
#if BOARD_USS1001 && SOURCE_0104
	if (updResetGet()) {
#else
	if (updReset) {
#endif
		setting = &configGet()->watchdog;
		watchdogSet(setting);
	} else
		setting = &watchdog;
#else
	if (!factor->bits.notify && keep->bits.keepOff)
		setting = &watchdog;
	else if (factor->bits.notify && keep->bits.keepNotify)
		setting = &watchdog;
#if FW_SINCE(0x0100060B) && !(defined(ERNIE_UPDATER) && !FW_SINCE(0x01030000))
	else {
		/* a kept setting is not copied over itself */
		setting = &configGet()->watchdog;
		watchdogSet(setting);
	}
#else
	else
		setting = &configGet()->watchdog;
	watchdogSet(setting);
#endif
#endif
	if (setting->bytes.timeout != 0)
		return watchdogStart();
	return watchdogStop();
}

/* 0x0083's */
unsigned char watchdogSet(union Watchdog *setting)
{
	memcpy(&watchdog, setting, sizeof(watchdog));
	return 0;
}

/* 0x0013's */
unsigned char watchdogGet(union Watchdog *setting)
{
	*setting = watchdog;
	return 0;
}

unsigned char watchdogStart(void)
{
	if (watchdog.bytes.timeout != 0)
		timerStart(WATCHDOG_TIMER, watchdog.bytes.timeout * 2);
	return 0;
}

/* 0x0084's */
unsigned char watchdogStop(void)
{
	timerStop(WATCHDOG_TIMER);
	return 0;
}

/* 0x0085's, and the host link's at a frame: the timeout starts again */
int watchdogKick(void)
{
	return watchdogStart();
}

#if (defined(ERNIE_UPDATER)) && !BOARD_EVENT_LOG	/* the slim updater runs the application's */
/* the updater's: transition 0x32 (0x0100060D's 0x35) */
static void watchdogExpire(void)
{
#if FW_SINCE(0x0100060D)
	switch (watchdog.bytes.mode) {
	case 0:
		updStateEvent(0x35);	/* the 0x0100060D and PS TV updaters' */
		break;
	}
#else
	struct StateEvent event;

	switch (watchdog.bytes.mode) {
	case 0:
		event.transition = 0x32;
		updStateEvent(&event);
		break;
	}
#endif
}
#else
static void watchdogExpire(void)
{
	STATE_TRANSITION_EVENT
	switch (watchdog.bytes.mode) {
	case 0:
#if BOARD_EVENT_LOG	/* the slim logs the setting first */
		eventLogRecord(4, 1, (unsigned char *)&watchdog, 2);
#endif
#if FW_SINCE(0x00090903)
		STATE_TRANSITION_NOMASK(0x35);
#else
		STATE_TRANSITION_NOMASK(0x32);
#endif
		break;
	}
}
#endif
