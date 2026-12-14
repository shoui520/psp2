/* GPU heap objects, their spans and ordered allocation ranges. */
#include <stdint.h>
#include <kernel/sysmem/debug.h>

#include <graphics/gxm/gpu-heap.h>
#include "../../gpu_es4/srvkm/gpu-blockheap.h"
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/sysclib.h>
#include <graphics/gxm/sce_ddk_port.h>

#undef __FILE_NAME__
#define __FILE_NAME__ "../../../../driver/src/gpu/memory/heap.c"

extern void *AllocProcessGpuMemory(unsigned size);
extern int FreeProcessGpuMemory(void *address);
GpuMemBlockHeap *GetProcessMemBlockHeap(void);

/* SceSysclibForDriver A46CB7DE returns quotient/remainder in R0/R1. */
extern uint64_t GpuUnsignedDivideWithRemainder(unsigned numerator,
					      unsigned denominator)
	__asm__("__aeabi_uidivmod");

GpuHeapRange *FindGpuHeapGap(unsigned base, unsigned offset,
			    unsigned available, unsigned size,
			    unsigned alignment, unsigned boundary)
{
	GpuHeapRange *range;
	unsigned remainder, padding;

	remainder = GpuUnsignedDivideWithRemainder(base + offset, alignment) >> 32;
	padding = remainder ? alignment - remainder : 0;
	if (boundary && ((base + offset + padding) & (boundary - 1)) + size > boundary)
		return 0;
	if (padding + size > available)
		return 0;
	range = AllocProcessGpuMemory(sizeof(*range));
	if (!range)
		return 0;
	memset(range, 0, sizeof(*range));
	range->offset = offset + padding;
	range->size = size;
	return range;
}

int AllocateGpuHeapRange(GpuHeapSpan *span, unsigned *offsetOut,
			 unsigned size, unsigned alignment, unsigned boundary)
{
	GpuHeapRange *previous = span->allocations;
	GpuHeapRange *range;
	unsigned offset, limit;

	if (!previous) {
		range = FindGpuHeapGap(span->base, 0, span->size, size,
				       alignment, boundary);
		if (!range)
			return SCE_GPU_ERROR_OUT_OF_MEMORY;
		span->allocations = range;
		*offsetOut = range->offset;
		return 0;
	}
	for (; previous; previous = previous->next) {
		offset = previous->offset + previous->size;
		limit = previous->next ? previous->next->offset : span->size;
		range = FindGpuHeapGap(span->base, offset, limit - offset,
				       size, alignment, boundary);
		if (!range)
			continue;
		range->next = previous->next;
		previous->next = range;
		*offsetOut = range->offset;
		return 0;
	}
	return SCE_GPU_ERROR_OUT_OF_MEMORY;
}

/* Native heap factory; attributes come from DEVICE_MEMORY_HEAP_INFO. */
int CreateGpuHeap(unsigned base, unsigned size, unsigned lookupKey,
		  unsigned attributes, GpuHeap **output)
{
	GpuHeap *heap;

	if (!output)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (!base)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (!size)
		return SCE_GPU_ERROR_INVALID_PARAM;
	heap = AllocProcessGpuMemory(sizeof(*heap));
	if (!heap)
		return SCE_GPU_ERROR_OUT_OF_MEMORY;
	memset(heap, 0, sizeof(*heap));
	heap->base = base;
	heap->size = size;
	heap->lookupKey = lookupKey;
	heap->attributes = attributes;
	*output = heap;
	return 0;
}

int DestroyGpuHeap(GpuHeap *heap)
{
	GpuHeapSpan *span, *nextSpan;
	GpuHeapRange *range, *nextRange;

	if (!heap)
		return SCE_GPU_ERROR_INVALID_PARAM;
	for (span = heap->spans; span; span = nextSpan) {
		for (range = span->allocations; range; range = nextRange) {
			nextRange = range->next;
			FreeProcessGpuMemory(range);
		}
		nextSpan = span->next;
		FreeProcessGpuMemory(span);
	}
	FreeProcessGpuMemory(heap);
	return 0;
}

int AddSpanToHeap(GpuHeap *heap, unsigned gpuAddress, unsigned address,
		  unsigned size, unsigned allocationType, unsigned flags,
		  unsigned blockGroupId, unsigned useAlternateAddress,
		  GpuHeapSpan **output)
{
	volatile GpuHeap *gpuHeap = heap;
	volatile GpuHeapSpan *span, *current, *previous;
	GpuHeapSpan *next;
	unsigned pid;

	if (!heap)
		return SCE_GPU_ERROR_INVALID_PARAM;
	span = AllocProcessGpuMemory(sizeof(*span));
	if (!span)
		return SCE_GPU_ERROR_OUT_OF_MEMORY;
	memset((void *)span, 0, sizeof(*span));
	pid = blockGroupId == 1 ? 0x10005 : sceKernelGetProcessId();
	span->pid = pid;
	span->blockGroupId = blockGroupId;
	span->base = gpuAddress;
	if (useAlternateAddress) {
		span->primaryAddress = 0;
		span->alternateAddress = address;
	} else {
		span->primaryAddress = address;
		span->alternateAddress = 0;
	}
	span->size = size;
	span->allocationType = allocationType;
	span->flags = flags;
	current = gpuHeap->spans;
	previous = 0;
	if (!current) {
		gpuHeap->spans = (GpuHeapSpan *)span;
	} else {
		for (;;) {
			SCE_DBG_ASSERT(span->base != current->base, 36);
			if (span->base < current->base) {
				span->next = (GpuHeapSpan *)current;
				if (previous) {
					previous->next = (GpuHeapSpan *)span;
				} else {
					SCE_DBG_ASSERT(gpuHeap->spans == current, 49);
					gpuHeap->spans = (GpuHeapSpan *)span;
				}
				break;
			}
			next = current->next;
			if (!next) {
				SCE_DBG_ASSERT(1, 44);
				current->next = (GpuHeapSpan *)span;
				break;
			}
			previous = current;
			current = next;
		}
	}
	if (output)
		*output = (GpuHeapSpan *)span;
	return 0;
}

/* SCE heap allocation reuses compatible spans before acquiring backing memory. */
int sceGpuHeapAlloc(GpuHeap *heap, unsigned size, unsigned alignment,
		unsigned allocationType, unsigned flags, unsigned blockGroupId,
		GpuHeapAllocation *output, unsigned boundary)
{
	GpuHeapSpan *span, *next;
	GpuMemBlockHeap *blockHeap;
	unsigned pid, offset, spanSize, gpuAddress, boundaryMask;
	unsigned primaryAddress, alternateAddress, attributes;
	int ret;

	SCE_DBG_ASSERT((flags & 0x400000) || allocationType == 7, 339);
	if (!heap || !size || (size & 3) || !output || allocationType - 1 > 6)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (size > heap->size)
		return SCE_GPU_ERROR_OUT_OF_MEMORY;
	if (size + alignment < size || size + alignment < alignment)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (!alignment)
		alignment = 1;
	span = heap->spans;
	pid = flags & 0x200000 ? 0x10005 : sceKernelGetProcessId();
	for (; span; span = span->next) {
		if (span->allocationType != allocationType || span->flags != flags ||
		    span->pid != pid || span->blockGroupId != blockGroupId)
			continue;
		ret = AllocateGpuHeapRange(span, &offset, size, alignment, boundary);
		if (ret != 0)
			continue;
		output->primaryAddress = span->primaryAddress + offset;
		output->alternateAddress = span->alternateAddress + offset;
		output->heap = heap;
		output->releasedBackingAddress = 0;
		output->releasedSpanBase = 0;
		output->releasedSpanSize = 0;
		output->gpuAddress = span->base + offset;
		return 0;
	}
	spanSize = (size + 4095) & ~4095u;
	if (boundary && spanSize > boundary)
		return SCE_GPU_ERROR_OUT_OF_MEMORY;
	span = heap->spans;
	boundaryMask = boundary - 1;
	if (!span) {
		gpuAddress = (heap->base - 1 + alignment) & -alignment;
		if (boundary && (gpuAddress & boundaryMask) + spanSize > boundary)
			gpuAddress = (gpuAddress + boundaryMask) & ~boundaryMask;
		if (gpuAddress < heap->base ||
		    gpuAddress + spanSize > heap->base + heap->size)
			return SCE_GPU_ERROR_OUT_OF_MEMORY;
	} else {
		for (;;) {
			next = span->next;
			gpuAddress = (span->base + span->size - 1 + alignment) & -alignment;
			if (boundary && (gpuAddress & boundaryMask) + spanSize > boundary)
				gpuAddress = (gpuAddress + boundaryMask) & ~boundaryMask;
			if (gpuAddress < heap->base ||
			    gpuAddress + spanSize > heap->base + heap->size)
				return SCE_GPU_ERROR_OUT_OF_MEMORY;
			if (!next || gpuAddress + spanSize <= next->base)
				break;
			span = next;
		}
	}
	if (allocationType == 7) {
		ret = AddSpanToHeap(heap, gpuAddress, 0xaa000000, spanSize,
				allocationType, flags, blockGroupId, 0, &span);
		if (ret < 0)
			return ret;
	} else {
		blockHeap = blockGroupId == 1 ? GetKernelMemBlockHeap() :
				GetProcessMemBlockHeap();
		if (!blockHeap)
			return SCE_GPU_ERROR_OUT_OF_MEMORY;
		SCE_DBG_ASSERT(!(flags & 0x1000), 420);
		attributes = flags & 0x100000 ? 0x408000 : 0x208000;
		ret = sceGpuMemBlockHeapAlloc(blockHeap, blockGroupId, attributes,
				spanSize, &primaryAddress, &alternateAddress);
		if (ret != 0)
			return SCE_GPU_ERROR_OUT_OF_MEMORY;
		ret = AddSpanToHeap(heap, gpuAddress, primaryAddress, spanSize,
				allocationType, flags, blockGroupId, 0, &span);
		if (ret < 0) {
			sceGpuMemBlockHeapFree(blockHeap, primaryAddress, spanSize);
			return ret;
		}
		span->alternateAddress = alternateAddress;
		span->blockHeap = blockHeap;
	}
	ret = AllocateGpuHeapRange(span, &offset, size, alignment, boundary);
	if (ret < 0)
		return ret;
	output->primaryAddress = span->primaryAddress + offset;
	output->alternateAddress = span->alternateAddress + offset;
	output->heap = heap;
	output->gpuAddress = span->base + offset;
	output->releasedBackingAddress = span->alternateAddress ?
			span->alternateAddress : span->primaryAddress;
	output->releasedSpanBase = span->base;
	output->releasedSpanSize = spanSize;
	return 0;
}

/* Native GPU heap span insertion, address lookup and range release. */
/* Native private name unavailable; this searches unsigned half-open spans. */
int FindGpuHeapSpanForAddress(GpuHeap *heap, unsigned address,
			     GpuHeapSpan **output, GpuHeapSpan **previousOut)
{
	volatile GpuHeapSpan *span;
	GpuHeapSpan *previous = 0;
	unsigned base;

	if (!heap)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (!address)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (!output)
		return SCE_GPU_ERROR_INVALID_PARAM;
	if (!previousOut)
		return SCE_GPU_ERROR_INVALID_PARAM;
	for (span = heap->spans; span; span = span->next) {
		base = span->base;
		if (address >= base && address < base + span->size) {
			*output = (GpuHeapSpan *)span;
			*previousOut = previous;
			return 0;
		}
		previous = (GpuHeapSpan *)span;
	}
	return SCE_GPU_ERROR_INVALID_PARAM;
}

int sceGpuHeapFreeByGpuVA(GpuHeap *heap, unsigned address,
			GpuHeapAllocation *output)
{
	GpuHeapSpan *span, *previousSpan;
	GpuHeapRange *range, *previous, *next;
	unsigned offset, backingAddress;
	int ret;

	ret = FindGpuHeapSpanForAddress(heap, address, &span, &previousSpan);
	if (ret < 0)
		return ret;
	if (!heap || !span || !address)
		return SCE_GPU_ERROR_INVALID_PARAM;
	offset = address - span->base;
	previous = NULL;
	for (range = span->allocations; range; range = range->next) {
		if (range->offset == offset)
			break;
		previous = range;
	}
	if (!range)
		return SCE_GPU_ERROR_NOT_FOUND;
	next = range->next;
	if (previous)
		previous->next = next;
	else
		span->allocations = next;
	FreeProcessGpuMemory(range);
	if (span->allocations) {
		output->releasedBackingAddress = 0;
		output->releasedSpanBase = 0;
		output->releasedSpanSize = 0;
		return 0;
	}
	backingAddress = span->alternateAddress;
	if (!backingAddress)
		backingAddress = span->primaryAddress;
	output->releasedBackingAddress = backingAddress;
	output->releasedSpanBase = span->base;
	output->releasedSpanSize = span->size;
	if (span->allocationType != 7) {
		ret = sceGpuMemBlockHeapFree(span->blockHeap, span->primaryAddress,
					   span->size);
		if (ret < 0) {
			SCE_DBG_PRINTF(0, 530,
				"Failed to free with error %08x for %p %08x\n",
				ret, (void *)span->primaryAddress, span->size);
		}
	}
	if (previousSpan)
		previousSpan->next = span->next;
	else
		heap->spans = span->next;
	FreeProcessGpuMemory(span);
	return 0;
}
