/*
 * BECore's memory: every allocation of the player goes to the allocator its host sets.
 */
#include "be_mem.h"

static BeAllocFunc s_allocFunc = 0;
static BeMemalignFunc s_memalignFunc = 0;
static BeFreeFunc s_freeFunc = 0;
BeMemAvailableFunc g_beMemAvailableFunc = 0;

SceSize beGetMemBlockSize(int heap, SceSize *size)
{
	*size = 0x10000;
	return 0x10000;
}

void *BeMemObject::operator new(SceSize size)
{
	return s_allocFunc(size);
}

void *BeMemObject::operator new[](SceSize size)
{
	return s_allocFunc(size);
}

void BeMemObject::operator delete(void *pointer)
{
	s_freeFunc(pointer);
}

void BeMemObject::operator delete[](void *pointer)
{
	s_freeFunc(pointer);
}

void beSetAllocator(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc)
{
	if (allocFunc == 0 || memalignFunc == 0 || freeFunc == 0)
		return;
	s_allocFunc = allocFunc;
	s_memalignFunc = memalignFunc;
	s_freeFunc = freeFunc;
}

void beSetMemAvailableFunc(BeMemAvailableFunc func)
{
	g_beMemAvailableFunc = func;
}

void *beMalloc(SceSize size)
{
	return s_allocFunc(size);
}

void *beMemalign(SceSize alignment, SceSize size)
{
	return s_memalignFunc(alignment, size);
}

void beFree(void *pointer)
{
	s_freeFunc(pointer);
}
