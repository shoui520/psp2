#include <kernel/sysmem/sysmem.h>
#include "update_internal.h"

void *UpdateUtilHeapAllocate(SceUID heapId, SceSize count, SceSize size)
{
	if (heapId <= 0)
		return NULL;
	return sceKernelAllocHeapMemoryWithOption(heapId, count * size, NULL);
}

int UpdateUtilHeapFree(SceUID heapId, void *buffer)
{
	if (heapId > 0)
		return sceKernelFreeHeapMemory(heapId, buffer);
	return heapId;
}
