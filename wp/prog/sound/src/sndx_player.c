#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxParamGetU32(const char *params, const char *key,
			   unsigned int defaultValue, unsigned int *outValue);
extern int sndxLogOutput(int flags, int level, int err, const char *file,
			 int line, const char *fmt, va_list ap);
extern int sndxInstanceGetOwnerId(void *instance);
extern int sndxVoiceClearDirty(void *voiceState);
extern int sndxVoiceGetParam(void *voiceState, unsigned int paramId);
extern int sndxPlayerNodeCallback(void *node, const void *arg, unsigned int flags);
extern int sndxPlayerControlCallback(void *node, const void *arg, unsigned int flags);
extern int sndxPlayerPostUpdate(void *node, float scale);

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

typedef struct SndxPlayerNodeLink {
	struct SndxPlayerNodeLink *m_next;
	struct SndxPlayerNodeLink *m_prev;
	struct SndxPlayerNode *m_owner;
} SndxPlayerNodeLink;

typedef struct SndxPlayerNodeVtbl {
	unsigned int m_header[8];
	void (*m_onUpdate)(struct SndxPlayerNode *node, float scale);
	void (*m_onRender)(struct SndxPlayerNode *node, unsigned int flag);
} SndxPlayerNodeVtbl;

typedef struct SndxPlayerNode {
	void *m_instance;
	struct SndxPlayerNode *m_parent;
	SndxPlayerNodeLink m_sibling;
	SndxPlayerNodeLink m_global;
	SndxPlayerNodeLink m_children;
	unsigned int m_extraState[7];
	const SndxPlayerNodeVtbl *m_vtbl;
	unsigned int m_ownerId;
	void *m_resource;
	unsigned int m_channelId;
	unsigned int m_handle;
	unsigned char m_nodeType;
	unsigned char m_nodeFlags[11];
	unsigned int m_voiceState[4];
	unsigned int m_activeFlag;
	unsigned int m_midState[21];
	unsigned int m_busyFlag;
} SndxPlayerNode;

typedef struct SndxPlayerControlArg {
	unsigned int m_paramType;
	float m_fadeTime;
	int m_value;
} SndxPlayerControlArg;

typedef int (*SndxPlayerVisitFn)(SndxPlayerNode *node, void *arg, unsigned int flags);

static inline SndxPlayerNode *sndxNodeFromLink(SndxPlayerNodeLink *link)
{
	return (link != NULL) ? link->m_owner : NULL;
}

/* 0x81090b8c */
int sndxPlayerNodeCallSingle(void *node, int value)
{
	int arg = value;
	return sndxPlayerNodeCallback(node, &arg, 0u);
}

/* 0x81090b9e */
int sndxPlayerVisitNodes(SndxPlayerNode *root, unsigned int targetId,
			 SndxPlayerVisitFn callback, void *arg, unsigned int flags)
{
	for (;;) {
		int count = 0;

		if ((flags & 0x01000000u) != 0 || (flags & 0x02000000u) != 0) {
			int matchByChannel = ((flags & 0x01000000u) != 0);
			SndxPlayerNode *node = sndxNodeFromLink(
				(SndxPlayerNodeLink *)s_sndxPlayerState->m_driverFreeList.m_prev);
			while (node != NULL) {
				unsigned int nodeId = matchByChannel ? node->m_channelId
								     : node->m_handle;
				if (nodeId == targetId && node->m_ownerId == root->m_ownerId) {
					if (callback != NULL) {
						int err = callback(node, arg, flags);
						if (err < 0)
							return err;
					}
					++count;
					if ((flags & 2u) != 0)
						return count;
				}
				node = sndxNodeFromLink(node->m_global.m_prev);
			}
			return count;
		}

		if ((flags & 0x04000000u) == 0) {
			if ((flags & 0x08000000u) != 0) {
				SndxPlayerNode *node = sndxNodeFromLink(root->m_children.m_prev);
				while (node != NULL) {
					int childCount = 0;
					if (node->m_channelId == targetId) {
						if (callback != NULL) {
							int err = callback(node, arg, flags);
							if (err < 0)
								return err;
						}
						++count;
						if ((flags & 2u) != 0)
							return count;
					}
					if (node->m_children.m_prev->m_owner != NULL) {
						childCount = sndxPlayerVisitNodes(
							node, targetId, callback, arg, flags);
						if (childCount < 0)
							return childCount;
					}
					count += childCount;
					node = sndxNodeFromLink(node->m_sibling.m_prev);
				}
			} else if ((flags & 0x10000000u) != 0) {
				SndxPlayerNode *node = sndxNodeFromLink(root->m_children.m_prev);
				while (node != NULL) {
					if (node->m_channelId == targetId) {
						if (callback != NULL) {
							int err = callback(node, arg, flags);
							if (err < 0)
								return err;
						}
						++count;
						if ((flags & 2u) != 0)
							return count;
					}
					node = sndxNodeFromLink(node->m_sibling.m_prev);
				}
			} else if ((flags & 0x20000000u) != 0) {
				SndxPlayerNode *node = sndxNodeFromLink(root->m_children.m_prev);
				while (node != NULL) {
					if (node->m_nodeType == targetId) {
						if (callback != NULL) {
							int err = callback(node, arg, flags);
							if (err < 0)
								return err;
						}
						++count;
						if ((flags & 2u) != 0)
							return count;
					}
					node = sndxNodeFromLink(node->m_sibling.m_prev);
				}
			}
			return count;
		}

		while (root->m_parent != NULL)
			root = root->m_parent;
		flags = (flags & 0x00FFFFFFu) | 0x08000000u;
	}
}

/* 0x81090d8a */
int sndxPlayerVisitWithCallback(SndxPlayerNode *root, unsigned int targetId,
				int value, unsigned int flags)
{
	int arg = value;
	return sndxPlayerVisitNodes(root, targetId,
				    (SndxPlayerVisitFn)sndxPlayerNodeCallback,
				    &arg, flags);
}

/* 0x81090da4 */
int sndxPlayerLogWarn(int err, const char *file, int line, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if ((g_sndxApiFlags & 2u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 2, err, file, line, fmt, ap);
	va_end(ap);
	return err;
}

/* 0x810910d8 */
int sndxPlayerDispatchControl(SndxPlayerNode *root, unsigned int targetId,
			      unsigned int paramType, int value, float fadeTime,
			      unsigned int flags)
{
	SndxPlayerControlArg arg;
	arg.m_paramType = paramType;
	arg.m_fadeTime = fadeTime;
	arg.m_value = value;
	return sndxPlayerVisitNodes(root, targetId,
				    (SndxPlayerVisitFn)sndxPlayerControlCallback,
				    &arg, flags);
}

/* 0x81091104 */
int sndxPlayerCountNodes(SndxPlayerNode *root, unsigned int targetId, unsigned int flags)
{
	return sndxPlayerVisitNodes(root, targetId, NULL, NULL, flags);
}

/* 0x81091116 */
int sndxPlayerUpdateSubtree(SndxPlayerNode *node, float scale)
{
	int gain = sndxVoiceGetParam(node->m_voiceState, 14u);
	float scaled = scale * ((float)gain * 0.000244140625f);
	SndxPlayerNode *child;

	if (node->m_vtbl->m_onUpdate != NULL)
		node->m_vtbl->m_onUpdate(node, scaled);

	child = sndxNodeFromLink(node->m_children.m_prev);
	while (child != NULL) {
		SndxPlayerNode *next = sndxNodeFromLink(child->m_sibling.m_prev);
		sndxPlayerUpdateSubtree(child, scaled);
		child = next;
	}
	return 0;
}

/* 0x810915e4 */
int sndxPlayerUpdateTree(SndxPlayerNode *node, float scale)
{
	sndxPlayerUpdateSubtree(node, scale);
	sndxPlayerPostUpdate(node, scale);
	return 0;
}

/* 0x81091606 */
int sndxPlayerRenderSubtree(SndxPlayerNode *node, unsigned char flag)
{
	unsigned char curFlag = flag;
	SndxPlayerNode *child;

	if (node->m_activeFlag != 0)
		curFlag = 1u;
	if (node->m_busyFlag != 0)
		curFlag = 1u;
	if (node->m_vtbl->m_onRender != NULL)
		node->m_vtbl->m_onRender(node, curFlag);

	child = sndxNodeFromLink(node->m_children.m_prev);
	while (child != NULL) {
		SndxPlayerNode *next = sndxNodeFromLink(child->m_sibling.m_prev);
		sndxPlayerRenderSubtree(child, curFlag);
		child = next;
	}
	return 0;
}

/* 0x8109165a */
int sndxPlayerRenderTree(SndxPlayerNode *node, unsigned char flag)
{
	sndxPlayerRenderSubtree(node, flag);
	return 0;
}

/* 0x81091860 */
int sndxPlayerNodeGetOwnerId(SndxPlayerNode *node)
{
	return sndxInstanceGetOwnerId(node->m_instance);
}

/* 0x8109186a */
int sndxPlayerClearDirtySubtree(SndxPlayerNode *node)
{
	SndxPlayerNode *child;

	sndxVoiceClearDirty(node->m_voiceState);
	child = sndxNodeFromLink(node->m_children.m_prev);
	while (child != NULL) {
		sndxPlayerClearDirtySubtree(child);
		child = sndxNodeFromLink(child->m_sibling.m_prev);
	}
	return 0;
}
