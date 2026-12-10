/*
 * The stream library's block pools (names ours).
 */
#ifndef LS_MEM_H
#define LS_MEM_H

#include <scetypes.h>
#include "ls_plugin.h"

/* Up to 32 slots of one size: a set bit of used marks a slot handed out. */
typedef struct LsSlotPoolBlock {
	struct LsSlotPoolBlock *next;
	SceUInt32 used;
	SceUInt16 slotSize;
	SceUInt16 offset;	/* the slots' start in data, aligned */
	SceUInt8 data[];
} LsSlotPoolBlock;

/* Slots handed out in order; the block goes when as many came back as it holds. */
typedef struct LsArenaBlock {
	struct LsArenaBlock *next;
	SceUInt16 slotSize;
	SceUInt16 offset;
	SceUInt16 slotCount;
	SceUInt16 used;
	SceUInt16 freed;
	SceUInt8 data[] __attribute__((aligned(4)));
} LsArenaBlock;

extern LsMutex *g_lsMemPoolMutex;

int lsMemPoolInit(void);
void lsMemPoolTerm(void);
void *lsSlotPoolAlloc(LsSlotPoolBlock **pool, SceUInt16 alignment, SceUInt16 slotSize);
int lsSlotPoolFree(LsSlotPoolBlock **pool, void *memory);
void *lsArenaAlloc(LsArenaBlock **arena, SceUInt16 slotCount, SceUInt16 alignment, SceUInt16 slotSize);
int lsArenaFree(LsArenaBlock **arena, void *memory);
int lsArenaFreeAll(LsArenaBlock **arena);

#endif
