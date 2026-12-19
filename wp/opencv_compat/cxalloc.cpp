#include "cxalloc_compat.h"

WpCharaAllocator *g_wpCharaAllocator = 0;
WpCvDefaultAllocator g_wpCvDefaultAllocator;
WpCvAllocator *g_wpCvAllocator = &g_wpCvDefaultAllocator;

extern "C" void *cvAllocDebug(size_t alignment, size_t size, const char *file, int line)
{
	return g_wpCvAllocator->allocateAligned(size, alignment, file, line);
}

extern "C" void cvFreeDebug(void *ptr, const char *file, int line)
{
	g_wpCvAllocator->deallocate(ptr, file, line);
}

extern "C" WpCvAllocator *wpCvSetAllocator(WpCvAllocator *allocator)
{
	g_wpCvAllocator = allocator ? allocator : &g_wpCvDefaultAllocator;
	return g_wpCvAllocator;
}
