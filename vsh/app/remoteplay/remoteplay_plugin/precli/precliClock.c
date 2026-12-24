/* The streams' clocks: the timestamp of the packet each plays. */
#include <kernel/processmgr.h>
#include "precli.h"

#define CLOCK_USEC_PER_SEC	1000000

static uint32_t s_clock[2];

void precliClockSet(char stream, uint32_t timestamp)
{
	s_clock[stream] = timestamp;
}

uint32_t precliClockGet(char stream)
{
	return s_clock[stream];
}

void precliClockGetTime(int *sec, int *usec)
{
	uint64_t now = sceKernelGetSystemTimeWide();

	*sec = now / CLOCK_USEC_PER_SEC;
	*usec = now - *sec * CLOCK_USEC_PER_SEC;
}
