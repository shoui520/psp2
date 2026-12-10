/*
 * The stream library's memory: allocations through the memory plugin, and two kinds of block
 * pools under "lsMemPoolMutex" (names ours). A slot pool block hands out up to 32 slots tracked
 * by a bit mask; an arena block hands out its slots in order and is released when every slot
 * handed out has come back.
 */
#include "ls_globals.h"
#include "ls_mem.h"

#define LS_SLOT_POOL_SLOTS	32
#define LS_SLOT_POOL_FULL	0xFFFFFFFF
#define LS_ARENA_SLOTS_MIN	8
#define LS_POOL_ALIGNMENT_MIN	4

LsMutex *g_lsMemPoolMutex;

int lsMemPoolInit(void)
{
	g_lsMemPoolMutex = lsMutexCreate("lsMemPoolMutex");
	if (g_lsMemPoolMutex == 0)
		return LS_ERROR_NO_RESOURCES;
	return 0;
}

void lsMemPoolTerm(void)
{
	if (g_lsMemPoolMutex != 0)
		lsMutexDestroy(&g_lsMemPoolMutex);
}

void *lsAlloc(SceSize alignment, SceSize size)
{
	void *memory = 0;

	if (g_lsGlobals.memPlugin->alloc(alignment, size, &memory) != 0)
		return 0;
	return memory;
}

void lsFree(void *memory)
{
	if (memory != 0)
		g_lsGlobals.memPlugin->free(memory);
}

void *lsSlotPoolAlloc(LsSlotPoolBlock **pool, SceUInt16 alignment, SceUInt16 slotSize)
{
	LsMutex *mutex;
	LsSlotPoolBlock *block;
	SceUInt16 offset;

	if (pool == 0)
		return 0;
	if (slotSize <= 0)
		return 0;
	mutex = g_lsMemPoolMutex;
	if (mutex == 0)
		return 0;
	lsMutexLock(mutex, 0);
	for (block = *pool; block != 0; block = block->next) {
		if (block->used != LS_SLOT_POOL_FULL)
			break;
	}
	offset = 0;
	if (alignment != 0) {
		slotSize += slotSize % alignment;
		offset = sizeof(LsSlotPoolBlock) % alignment;
	}
	if (block == 0) {
		LsSlotPoolBlock *created = 0;
		SceSize blockAlignment = alignment;
		void *memory;

		if (blockAlignment < LS_POOL_ALIGNMENT_MIN)
			blockAlignment = LS_POOL_ALIGNMENT_MIN;
		if (g_lsGlobals.memPlugin->alloc(blockAlignment,
			sizeof(LsSlotPoolBlock) + offset + LS_SLOT_POOL_SLOTS * slotSize, (void **)&created) != 0) {
			lsMutexUnlock(mutex);
			return 0;
		}
		memory = &created->data[offset];
		created->next = *pool;
		*pool = created;
		created->offset = offset;
		created->slotSize = slotSize;
		created->used = 1;
		lsMutexUnlock(mutex);
		return memory;
	}
	if (slotSize != block->slotSize) {
		lsMutexUnlock(mutex);
		return 0;
	}
	if (offset != block->offset) {
		lsMutexUnlock(mutex);
		return 0;
	}
	{
		int index = 0;
		SceUInt32 bit = 1;
		void *memory;

		if (block->used & 1) {
			do
				bit = 1 << ++index;
			while (bit & block->used);
		}
		memory = &block->data[offset + index * slotSize];
		block->used |= bit;
		lsMutexUnlock(mutex);
		return memory;
	}
}

int lsSlotPoolFree(LsSlotPoolBlock **pool, void *memory)
{
	LsMutex *mutex;
	LsSlotPoolBlock *block;
	LsSlotPoolBlock *previous;
	SceUInt8 *slot = (SceUInt8 *)memory;

	if (pool == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (memory == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsMemPoolMutex;
	if (mutex == 0)
		return LS_ERROR_NOT_INITIALIZED;
	previous = 0;
	lsMutexLock(mutex, 0);
	for (block = *pool; block != 0; block = block->next) {
		if (memory >= (void *)block &&
			slot < &block->data[block->offset + LS_SLOT_POOL_SLOTS * block->slotSize])
			break;
		previous = block;
	}
	if (block == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NOT_FOUND;
	}
	block->used &= ~(1 << ((SceUInt32)(slot - &block->data[block->offset]) / block->slotSize));
	if (block->used == 0) {
		if (previous != 0)
			previous->next = block->next;
		else
			*pool = block->next;
		g_lsGlobals.memPlugin->free(block);
	}
	lsMutexUnlock(mutex);
	return 0;
}

void *lsArenaAlloc(LsArenaBlock **arena, SceUInt16 slotCount, SceUInt16 alignment, SceUInt16 slotSize)
{
	LsMutex *mutex;
	LsArenaBlock *block;
	SceUInt16 offset;
	void *memory;

	if (arena == 0)
		return 0;
	if (slotCount < LS_ARENA_SLOTS_MIN)
		return 0;
	if (slotSize <= 0)
		return 0;
	mutex = g_lsMemPoolMutex;
	if (mutex == 0)
		return 0;
	lsMutexLock(mutex, 0);
	for (block = *arena; block != 0; block = block->next) {
		if (block->used != block->slotCount)
			break;
	}
	offset = 0;
	if (alignment != 0) {
		slotSize += slotSize % alignment;
		offset = sizeof(LsArenaBlock) % alignment;
	}
	if (block == 0) {
		LsArenaBlock *created = 0;
		SceSize blockAlignment = alignment;

		if (blockAlignment < LS_POOL_ALIGNMENT_MIN)
			blockAlignment = LS_POOL_ALIGNMENT_MIN;
		if (g_lsGlobals.memPlugin->alloc(blockAlignment, sizeof(LsArenaBlock) + offset + slotCount * slotSize,
			(void **)&created) != 0) {
			lsMutexUnlock(mutex);
			return 0;
		}
		block = created;
		created->next = *arena;
		created->slotSize = slotSize;
		created->offset = offset;
		created->slotCount = slotCount;
		created->used = 0;
		created->freed = 0;
		*arena = block;
	} else {
		if (slotSize != block->slotSize) {
			lsMutexUnlock(mutex);
			return 0;
		}
		if (offset != block->offset) {
			lsMutexUnlock(mutex);
			return 0;
		}
	}
	memory = &block->data[offset + block->used * slotSize];
	block->used++;
	lsMutexUnlock(mutex);
	return memory;
}

int lsArenaFree(LsArenaBlock **arena, void *memory)
{
	LsMutex *mutex;
	LsArenaBlock *block;
	LsArenaBlock *previous;
	SceUInt8 *slot = (SceUInt8 *)memory;

	if (arena == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (*arena == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (memory == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsMemPoolMutex;
	if (mutex == 0)
		return LS_ERROR_NOT_INITIALIZED;
	lsMutexLock(mutex, 0);
	previous = 0;
	for (block = *arena; block != 0; block = block->next) {
		if (memory >= (void *)block &&
			slot < &block->data[block->offset + block->slotCount * block->slotSize])
			break;
		previous = block;
	}
	if (block == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NOT_FOUND;
	}
	if (++block->freed == block->slotCount) {
		if (previous != 0)
			previous->next = block->next;
		else
			*arena = block->next;
		g_lsGlobals.memPlugin->free(block);
	}
	lsMutexUnlock(mutex);
	return 0;
}

int lsArenaFreeAll(LsArenaBlock **arena)
{
	LsMutex *mutex;
	LsArenaBlock *block;

	if (arena == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsMemPoolMutex;
	if (mutex == 0)
		return LS_ERROR_NOT_INITIALIZED;
	lsMutexLock(mutex, 0);
	block = *arena;
	while (block != 0) {
		LsArenaBlock *next = block->next;

		g_lsGlobals.memPlugin->free(block);
		block = next;
	}
	lsMutexUnlock(mutex);
	*arena = 0;
	return 0;
}
