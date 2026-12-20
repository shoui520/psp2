#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxParamGetU32(const char *params, const char *key,
			   unsigned int defaultValue, unsigned int *outValue);

typedef struct SndxListNode {
	struct SndxListNode *m_next;
	struct SndxListNode *m_prev;
} SndxListNode;

typedef struct SndxPlayerVoiceNode {
	struct SndxPlayerVoiceNode *m_selfA;
	struct SndxPlayerVoiceNode *m_selfB;
	SndxListNode m_poolNode;
	struct SndxPlayerVoiceNode *m_owner;
	SndxListNode m_listA;
	unsigned int m_padA;
	SndxListNode m_listB;
	unsigned int m_padB;
	SndxListNode m_listC;
	unsigned int m_padC;
	SndxListNode m_listD;
	unsigned int m_padD;
} SndxPlayerVoiceNode;

typedef struct SndxPlayerFaderNode {
	struct SndxPlayerFaderNode *m_next;
	struct SndxPlayerFaderNode *m_prev;
	struct SndxPlayerFaderNode *m_self;
	unsigned int m_data[7];
} SndxPlayerFaderNode;

typedef struct SndxPlayerDriver {
	unsigned int m_driverId;
	int (*m_init)(SndxArena *arena, void *params, void **outPool,
		      unsigned int *outElemSize, unsigned int *outCount);
	void (*m_term)(void *pool, unsigned int elemSize, unsigned int count);
} SndxPlayerDriver;

typedef struct SndxPlayerDriverState {
	void *m_pool;
	unsigned int m_elemSize;
	unsigned int m_count;
	const SndxPlayerDriver *m_driver;
	SndxListNode m_freeList;
	unsigned int m_freeCount;
	unsigned int m_pad;
} SndxPlayerDriverState;

typedef struct SndxPlayerState {
	unsigned int m_reserved;
	SndxPlayerDriverState *m_drivers;
	unsigned int m_driverCount;
	SndxListNode m_driverFreeList;
	unsigned int m_driverFreeCount;
	SndxPlayerFaderNode *m_faders;
	unsigned int m_faderCount;
	SndxListNode m_faderFreeList;
	unsigned int m_faderFreeCount;
	unsigned int m_tail;
} SndxPlayerState;

static SndxPlayerState *s_sndxPlayerState = NULL;
extern const SndxPlayerDriver *const g_sndxPlayerDrivers[];

/* 0x81090064 */
int sndxPlayerSubsystemInit(SndxArena *arena, void *params, unsigned int *outAlignShift)
{
	unsigned int numFaders = 0;
	unsigned int driverCount = 0;
	SndxPlayerState *state;
	SndxPlayerDriverState *driverStates;
	const SndxPlayerDriver *const *cursor;
	void *faderMem;
	(void)outAlignShift;

	sndxParamGetU32((const char *)params, "numFaders", 128u, &numFaders);
	if (numFaders < 1u)
		numFaders = 1u;
	else if (numFaders > 1024u)
		numFaders = 1024u;

	state = (SndxPlayerState *)sndxArenaAlloc(arena, sizeof(SndxPlayerState), 1u);
	if (state != NULL)
		s_sndxPlayerState = state;

	cursor = g_sndxPlayerDrivers;
	while (*cursor != NULL) {
		unsigned int nextCount = (*cursor)->m_driverId + 1u;
		if (nextCount > driverCount)
			driverCount = nextCount;
		++cursor;
	}

	driverStates = (SndxPlayerDriverState *)sndxArenaAlloc(
		arena, driverCount * sizeof(SndxPlayerDriverState), 1u);

	cursor = g_sndxPlayerDrivers;
	while (*cursor != NULL) {
		const SndxPlayerDriver *drv = *cursor;
		void *pool = NULL;
		unsigned int elemSize = 0;
		unsigned int count = 0;
		int err = drv->m_init(arena, params, &pool, &elemSize, &count);
		if (err < 0)
			return err;

		if (driverStates != NULL) {
			SndxPlayerDriverState *ds = &driverStates[drv->m_driverId];
			unsigned int i;
			ds->m_pool = pool;
			ds->m_elemSize = elemSize;
			ds->m_count = count;
			ds->m_driver = drv;
			ds->m_freeList.m_next = &ds->m_freeList;
			ds->m_freeList.m_prev = &ds->m_freeList;
			ds->m_freeCount = 0;

			for (i = 0; i < count; ++i) {
				SndxPlayerVoiceNode *node =
					(SndxPlayerVoiceNode *)((unsigned char *)pool + i * elemSize);
				SndxListNode *headNext;
				node->m_padD = 0;
				node->m_padC = 0;
				node->m_padB = 0;
				node->m_owner = node;
				node->m_listA.m_prev = &node->m_listA;
				node->m_listA.m_next = &node->m_listA;
				node->m_listB.m_prev = &node->m_listB;
				node->m_listB.m_next = &node->m_listB;
				node->m_listC.m_prev = &node->m_listC;
				node->m_listC.m_next = &node->m_listC;
				node->m_listD.m_prev = &node->m_listD;
				node->m_listD.m_next = &node->m_listD;
				node->m_selfA = node;
				node->m_poolNode.m_prev = &node->m_poolNode;
				node->m_poolNode.m_next = &node->m_poolNode;

				headNext = ds->m_freeList.m_next;
				node->m_poolNode.m_next = headNext;
				node->m_poolNode.m_prev = &ds->m_freeList;
				headNext->m_prev = &node->m_poolNode;
				ds->m_freeList.m_next = &node->m_poolNode;
			}
		}
		++cursor;
	}

	if (driverStates != NULL) {
		SndxPlayerState *curState = s_sndxPlayerState;
		curState->m_driverFreeCount = 0;
		curState->m_driverFreeList.m_next = &curState->m_driverFreeList;
		curState->m_driverFreeList.m_prev = &curState->m_driverFreeList;
		curState->m_drivers = driverStates;
		curState->m_driverCount = driverCount;
	}

	faderMem = sndxArenaAlloc(arena, numFaders * sizeof(SndxPlayerFaderNode), 1u);
	if (faderMem != NULL) {
		SndxPlayerState *curState = s_sndxPlayerState;
		SndxPlayerFaderNode *nodes = (SndxPlayerFaderNode *)faderMem;
		unsigned int i;
		curState->m_faderFreeCount = 0;
		curState->m_faderFreeList.m_next = &curState->m_faderFreeList;
		curState->m_faderFreeList.m_prev = &curState->m_faderFreeList;

		for (i = 0; i < numFaders; ++i) {
			SndxPlayerFaderNode *node = &nodes[i];
			SndxListNode *headNext;
			node->m_next = node;
			node->m_prev = node;
			node->m_self = node;
			headNext = curState->m_faderFreeList.m_next;
			node->m_next = (SndxPlayerFaderNode *)headNext;
			node->m_prev = (SndxPlayerFaderNode *)&curState->m_faderFreeList;
			headNext->m_prev = (SndxListNode *)node;
			curState->m_faderFreeList.m_next = (SndxListNode *)node;
		}
		curState->m_faders = nodes;
		curState->m_faderCount = numFaders;
	}

	return 0;
}

/* 0x81090276 */
int sndxPlayerSubsystemTerm(void)
{
	SndxPlayerState *state = s_sndxPlayerState;
	unsigned int i;

	if (state == NULL)
		return 0;

	for (i = 0; i < state->m_driverCount; ++i) {
		SndxPlayerDriverState *ds = &state->m_drivers[i];
		if (ds->m_driver->m_term != NULL) {
			ds->m_driver->m_term(ds->m_pool, ds->m_elemSize, ds->m_count);
			state = s_sndxPlayerState;
		}
	}

	sndxMemZero(state, sizeof(SndxPlayerState));
	s_sndxPlayerState = NULL;
	return 0;
}
