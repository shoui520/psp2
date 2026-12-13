/*
 * sw_wgn_mem.c: driver memory, counted under the device memory mutex.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

void *swAllocMem(struct SwWgnInfo *info, size_t size, int unused)
{
	void *ptr;

	(void)unused;
	ptr = malloc(size);
	if (ptr != NULL) {
		memset(ptr, 0, size);
		if (info != NULL) {
			swMutexCounterAdd(info, (int)size);
		} else {
			struct SwWgnInfo *self = (struct SwWgnInfo *)ptr;

			self->stats.allocBytes = (int)size;
			swDepMutexCreateRaw(&self->stats.memMutex);
		}
	}
	return ptr;
}

void swFreeMem(struct SwWgnInfo *info, void *ptr, int size)
{
	struct SwWgnStats *stats = &info->stats;

	swMutexCounterSub(info, size);
	if ((void *)info == ptr) {
		if (stats->allocBytes != 0)
			swMwTrace("sw: possible memory leak(%d byte)\n", stats->allocBytes);
		swDepMutexDeleteRaw(&stats->memMutex);
	}
	free(ptr);
}

