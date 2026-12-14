/*
 * Temporary buffers allocated from the module's motion heap.
 */
#include <kernel/sysmem/sysmem.h>
#include <driver/motion_dev.h>

SceUID motionHeap;

void *motionAllocHeap(SceSize size)
{
	SceAllocOpt opt;

	opt.size = sizeof(opt);
	opt.align = 32;
	return sceKernelAllocHeapMemoryWithOption(motionHeap, size, &opt);
}

int motionFreeHeap(void *ptr)
{
	return sceKernelFreeHeapMemory(motionHeap, ptr);
}
