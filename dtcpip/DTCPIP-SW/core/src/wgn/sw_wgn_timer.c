/*
 * sw_wgn_timer.c: the core timer thread.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

int swTimerInit(struct SwWgnTimer *timer, int timerId)
{
	timer->timerId = timerId;
	timer->callback = NULL;
	return 0;
}

static int swTimerThreadMain(void *arg)
{
	struct SwWgnTimer *timer = (struct SwWgnTimer *)arg;

	for (;;) {
		swWaitEventCond(&timer->event, timer->stopRequested, timer->periodMs);
		if (timer->stopRequested != 0)
			break;
		timer->ticks++;
		timer->callback(timer->arg);
	}
	return 0;
}

int swTimerStart(struct SwWgnTimer *timer, int periodMs, void (*cb)(void *), void *arg)
{
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: timer started: %d\n", timer->timerId);
	timer->periodMs = periodMs;
	timer->callback = cb;
	timer->arg = arg;
	timer->ticks = 0;
	timer->stopRequested = 0;
	swDepEventInit(&timer->event);
	return swDepThreadCreate(&timer->thread, swTimerThreadMain, timer,
				   "sw_timer%d", timer->timerId);
}

void swTimerStop(struct SwWgnTimer *timer)
{
	if (timer->callback == NULL)
		return;
	timer->stopRequested = 1;
	swDepEventSignal(&timer->event);
	swDepThreadJoin(&timer->thread);
	swDepEventFini(&timer->event);
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: timer stopped: %d\n", timer->timerId);
	timer->timerId = -1;
	timer->callback = NULL;
}

