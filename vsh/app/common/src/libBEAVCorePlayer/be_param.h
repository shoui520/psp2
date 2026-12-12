/*
 * BECore's player parameters, a table the host reads and writes through the library by index,
 * and the aligned buffer allocators the host sets for the decoders. The names are ours: the
 * binary names neither.
 */
#ifndef BE_PARAM_H
#define BE_PARAM_H

#include <scetypes.h>
#include "be_mem.h"

#define BE_PARAM_COUNT	33

/* A parameter: most hold a number, a few a flag. */
typedef union BeParam {
	int value;
	SceUChar8 flag;
} BeParam;

void beParamInit(void);
BeParam *beParamGet(int index);
bool beParamSet(int index, ...);

typedef void *(*BeBufferAllocFunc)(SceSize size, SceSize alignment);
typedef void *(*BeBufferAllocOverrideFunc)(SceSize size, SceSize alignment, void *arg);
typedef void (*BeBufferFreeOverrideFunc)(void *pointer, void *arg);

void beSetBufferAllocator(BeBufferAllocFunc allocFunc, BeFreeFunc freeFunc);
void *beBufferAlloc(SceSize size, SceSize alignment);
void beBufferFree(void *pointer);
void beSetSubBufferAllocator(BeBufferAllocFunc allocFunc, BeFreeFunc freeFunc);
void *beSubBufferAlloc(SceSize size, SceSize alignment);
void beSubBufferFree(void *pointer);
void beSetBufferAllocatorOverride(BeBufferAllocOverrideFunc allocFunc, BeBufferFreeOverrideFunc freeFunc);
void *beBufferAllocOverridable(SceSize size, SceSize alignment, void *arg);
void beBufferFreeOverridable(void *pointer, void *arg);
void beSetSubBufferAllocatorOverride(BeBufferAllocOverrideFunc allocFunc, BeBufferFreeOverrideFunc freeFunc);
void *beSubBufferAllocOverridable(SceSize size, SceSize alignment, void *arg);
void beSubBufferFreeOverridable(void *pointer, void *arg);

#endif
