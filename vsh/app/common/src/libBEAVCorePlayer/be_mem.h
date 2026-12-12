/*
 * BECore's memory: the allocator the host sets with the library, and the base class whose
 * objects come from it.
 */
#ifndef BE_MEM_H
#define BE_MEM_H

#include <scetypes.h>

typedef void *(*BeAllocFunc)(SceSize size);
typedef void *(*BeMemalignFunc)(SceSize alignment, SceSize size);
typedef void (*BeFreeFunc)(void *pointer);
typedef SceSize (*BeMemAvailableFunc)(void);

class BeMemObject {
public:
	static void *operator new(SceSize size);
	static void *operator new[](SceSize size);
	static void operator delete(void *pointer);
	static void operator delete[](void *pointer);
};

void beSetAllocator(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc, BeFreeFunc freeFunc);
void beSetMemAvailableFunc(BeMemAvailableFunc func);
/* Unused in the player: reports a fixed 64 KiB block as available. */
SceSize beGetMemBlockSize(int heap, SceSize *size);
void *beMalloc(SceSize size);
void *beMemalign(SceSize alignment, SceSize size);
void beFree(void *pointer);

extern BeMemAvailableFunc g_beMemAvailableFunc;

#endif
