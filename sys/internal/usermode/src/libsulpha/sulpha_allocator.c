/*
 * SceSulpha bump allocator: hands out consecutive pieces of one caller buffer.
 */

#include "sulpha_internal.h"

void *sulphaBumpAlloc(SulphaAllocator *alloc, SceUInt32 size, SceUInt32 align)
{
	SceUIntPtr cur = alloc->current;
	SceUIntPtr aligned;
	SceUInt32 step;

	if (align != 0) {
		step = (size + align - 1U) & ~(align - 1U);
		aligned = (cur + align - 1U) & ~(SceUIntPtr)(align - 1U);
	} else {
		step = size;
		aligned = cur;
	}

	alloc->current = cur + step;
	if (alloc->base == 0 || size == 0)
		return NULL;
	return (void *)aligned;
}

SulphaAllocator *sulphaBumpAllocInit(SulphaAllocator *alloc, void *buf, SceUInt32 size)
{
	alloc->magic = SULPHA_ALLOC_MAGIC_LIVE;
	alloc->totalSize = size;
	alloc->current = (SceUIntPtr)buf;
	alloc->end = (SceUIntPtr)buf + size;
	alloc->base = (SceUIntPtr)buf;
	alloc->alloc = sulphaBumpAlloc;
	return alloc;
}
