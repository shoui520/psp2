#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxLogOutput(int flags, int level, int err, const char *file,
			 int line, const char *fmt, va_list ap);
extern int sndxInstanceGetOwnerId(void *instance);
extern int sndxResourceAcquire(int ownerId, void **outResource);
extern int sndxResourceLock(void *resource);
extern int sndxResourceUnlock(void *resource);
extern int sndxResourceAddRef(void *resource);
extern int sndxResourceRelease(void *resource);
extern const void *sndxResourceGetRequest(void *resource, unsigned int index);
extern const void *sndxResourceLookupTone(void *resource, unsigned int index, int flag);
extern unsigned int sndxResourceCollectRegions(void *resource, const void *query,
					       const void **outRegions, unsigned int maxCount);
extern int sndxVoiceInit(void *voiceState);
extern int sndxVoiceCmd(void *voiceState, unsigned int cmd);
extern int sndxVoiceSetParam(void *voiceState, unsigned int paramId, int value);
extern int sndxVoiceClearDirty(void *voiceState);
extern int sndxVoiceGetParam(void *voiceState, unsigned int paramId);
extern void sndxVoiceMergeState(void *dstVoice, const void *srcVoice);
extern int sndxVoiceClampParam(unsigned int paramType, int value);
extern float sndxCalcSine(float phase);
extern float sndxCalcGainScale(int dbValue);
extern int sndxRandInt(void);
typedef struct SndxPlayerNode SndxPlayerNode;
extern int sndxPlayerPostUpdate(SndxPlayerNode *node, float scale);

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
	void *m_owner;
	unsigned int m_paramType;
	int m_curValue;
	int m_targetValue;
	float m_elapsed;
	float m_duration;
	float m_invDuration;
} SndxPlayerFaderNode;

typedef struct SndxPlayerDriver {
	unsigned int m_driverId;
	int (*m_init)(SndxArena *arena, void *params, void **outPool,
		      unsigned int *outElemSize, unsigned int *outCount);
	void (*m_term)(void *pool, unsigned int elemSize, unsigned int count);
	int (*m_setup)(void *voice, const void *param);
	int (*m_release)(void *voice);
	int (*m_notify)(void *voice, unsigned int event, int param);
	void *m_reservedA;
	void *m_reservedB;
	void *m_reservedC;
	int (*m_process)(void *voice, float dt);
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
	unsigned int m_faderListTail;
	unsigned int m_faderFreeCount;
} SndxPlayerState;

static SndxPlayerState *s_sndxPlayerState = NULL;
extern int sndxWaveDriverInit(SndxArena *arena, void *params, void **outPool,
			      unsigned int *outElemSize, unsigned int *outCount);
extern int sndxWaveDriverSetup(void *voice, const void *param);
extern int sndxWaveDriverRelease(void *voice);
extern int sndxWaveHandleNotify(void *voice, unsigned int event, int param);
extern int sndxWaveDriverProcess(void *voice, float dt);

extern int sndxSeqDriverInit(SndxArena *arena, void *params, void **outPool,
			     unsigned int *outElemSize, unsigned int *outCount);
extern int sndxSeqDriverSetup(void *voice, const void *param);
extern int sndxSeqDriverProcess(void *voice, float dt);

static const SndxPlayerDriver s_sndxWaveDriver = {
	0u,
	sndxWaveDriverInit,
	NULL,
	sndxWaveDriverSetup,
	sndxWaveDriverRelease,
	sndxWaveHandleNotify,
	NULL,
	NULL,
	NULL,
	sndxWaveDriverProcess,
};

static const SndxPlayerDriver s_sndxSeqDriver = {
	1u,
	sndxSeqDriverInit,
	NULL,
	sndxSeqDriverSetup,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	sndxSeqDriverProcess,
};

const SndxPlayerDriver *const g_sndxPlayerDrivers[] = {
	&s_sndxWaveDriver,
	&s_sndxSeqDriver,
	NULL,
};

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

	sndxParamGetInt((const SndxParamList *)params, "numFaders", 128, (int *)&numFaders);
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
	unsigned int m_header[3];
	int (*m_onInit)(struct SndxPlayerNode *node, const void *param);
	void (*m_onTerm)(struct SndxPlayerNode *node);
	int (*m_onSetParam)(struct SndxPlayerNode *node, unsigned int paramType, int value);
	int (*m_onGetParam)(struct SndxPlayerNode *node, unsigned int paramType);
	void (*m_onEvalVoice)(struct SndxPlayerNode *node, void *outVoice, unsigned int prevChanId);
	void (*m_onUpdate)(struct SndxPlayerNode *node, float scale);
	void (*m_onRender)(struct SndxPlayerNode *node, unsigned int flag);
} SndxPlayerNodeVtbl;

typedef struct SndxPlayerExtSlot {
	unsigned char m_modeA;
	unsigned char m_modeB;
	unsigned short m_valA;
	unsigned short m_valB;
	unsigned short m_valC;
	unsigned short m_valD;
	unsigned short m_valE;
	float m_phase;
} SndxPlayerExtSlot;

typedef struct SndxPlayerNode {
	void *m_instance;
	struct SndxPlayerNode *m_parent;
	SndxPlayerNodeLink m_sibling;
	SndxPlayerNodeLink m_global;
	SndxPlayerNodeLink m_children;
	SndxPlayerNodeLink m_faders;
	unsigned int m_extraState[3];
	SndxPlayerDriverState *m_driverState;
	const SndxPlayerNodeVtbl *m_vtbl;
	unsigned int m_ownerId;
	void *m_resource;
	unsigned int m_channelId;
	unsigned int m_handle;
	unsigned char m_nodeType;
	unsigned char m_nodeFlagsBytes[3];
	unsigned char m_stateA;
	unsigned char m_stateB;
	unsigned short m_stateWord;
	unsigned int m_nodeFlags;
	unsigned int m_voiceState[4];
	unsigned int m_activeFlag;
	unsigned int m_midState[21];
	unsigned int m_extMask;
	SndxPlayerExtSlot m_extSlots[4];
} SndxPlayerNode;

typedef struct SndxPlayerNodeReq {
	unsigned int m_header;
	int m_ownerId;
	unsigned int m_channelId;
	unsigned char m_nodeType;
	unsigned char m_driverId;
	unsigned short m_flags;
	unsigned int m_userData;
	unsigned int m_reqIndex;
	union {
		struct {
			unsigned short m_note;
			unsigned short m_velocity;
		} m_noteVel;
		unsigned int m_targetId;
	} m_param;
} SndxPlayerNodeReq;

typedef struct SndxPlayerRequestEntry {
	unsigned int m_header;
	unsigned char m_type;
	unsigned char m_reserved[3];
	unsigned int m_targetId;
} SndxPlayerRequestEntry;

typedef struct SndxPlayerRegionEntry {
	unsigned char m_type;
	unsigned char m_pitchOffset;
	short m_baseNote;
	unsigned short m_targetId;
	unsigned short m_flags;
	unsigned short m_reserved[4];
	unsigned short m_panLeft;
	unsigned short m_panRight;
} SndxPlayerRegionEntry;

typedef struct SndxPlayerInstanceHead {
	unsigned char m_header[0x7C];
	SndxPlayerNodeLink m_rootChildren;
	unsigned char m_instanceState[0x80];
	unsigned int m_voiceState[4];
} SndxPlayerInstanceHead;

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

static inline void sndxLinkRemove(SndxPlayerNodeLink *link)
{
	if (link->m_next != link) {
		link->m_next->m_prev = link->m_prev;
		link->m_prev->m_next = link->m_next;
		link->m_prev = link;
		link->m_next = link;
	}
}

static inline void sndxLinkPushHead(SndxPlayerNodeLink *head, SndxPlayerNodeLink *link)
{
	sndxLinkRemove(link);
	link->m_next = head->m_next;
	link->m_prev = head;
	head->m_next->m_prev = link;
	head->m_next = link;
}

/* 0x810902c8 */
SndxPlayerNode *sndxPlayerNodeNextSibling(SndxPlayerNode *node)
{
	return sndxNodeFromLink(node->m_sibling.m_prev);
}

/* 0x810902d8 */
int sndxPlayerLogError(int err, const char *file, int line, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, ap);
	va_end(ap);
	return err;
}

/* 0x81090342 */
int sndxPlayerNodeAlloc(void *resource, SndxPlayerNode *parent, void *instance,
			const SndxPlayerNodeReq *req, SndxPlayerNode **outNode)
{
	SndxPlayerState *state;
	SndxPlayerDriverState *ds;
	SndxPlayerNode *node = NULL;
	int err = 0;

	if (outNode != NULL)
		*outNode = NULL;
	if (resource != NULL)
		sndxResourceAddRef(resource);

	state = s_sndxPlayerState;
	if (req->m_driverId >= state->m_driverCount) {
		err = -8;
	} else {
		ds = &state->m_drivers[req->m_driverId];
		node = sndxNodeFromLink((SndxPlayerNodeLink *)ds->m_freeList.m_prev);
		if (node == NULL) {
			err = -4;
		} else {
			sndxLinkRemove(&node->m_sibling);
			node->m_parent = parent;
			node->m_instance = instance;
			node->m_driverState = ds;
			node->m_vtbl = (const SndxPlayerNodeVtbl *)ds->m_driver;
			node->m_ownerId = req->m_ownerId;
			node->m_resource = resource;
			node->m_channelId = req->m_channelId;
			node->m_handle = 0;
			node->m_nodeType = req->m_nodeType;
			node->m_stateA = 0;
			node->m_stateB = 0;
			node->m_stateWord = 0;
			node->m_nodeFlags = 0;
			sndxVoiceInit(node->m_voiceState);
			node->m_extMask = 0;

			if (node->m_vtbl->m_onInit != NULL)
				err = node->m_vtbl->m_onInit(node, req);
			if (err < 0) {
				sndxLinkPushHead((SndxPlayerNodeLink *)&ds->m_freeList,
						 &node->m_sibling);
				sndxLinkRemove(&node->m_global);
			} else {
				sndxVoiceCmd(node->m_voiceState, 0u);
				if (parent != NULL) {
					sndxLinkPushHead(&parent->m_children, &node->m_sibling);
				} else {
					SndxPlayerInstanceHead *instHead =
						(SndxPlayerInstanceHead *)instance;
					sndxLinkPushHead(&instHead->m_rootChildren,
							 &node->m_sibling);
				}
				sndxLinkPushHead(
					(SndxPlayerNodeLink *)&s_sndxPlayerState->m_driverFreeList,
					&node->m_global);
				++ds->m_freeCount;
				if (outNode != NULL)
					*outNode = node;
				return 0;
			}
		}
	}

	if (resource != NULL)
		sndxResourceRelease(resource);
	return err;
}

/* 0x81090908 */
int sndxPlayerNodeSetParam(SndxPlayerNode *node, unsigned int paramType, int value)
{
	if (paramType < 0x2Du)
		return sndxVoiceSetParam(node->m_voiceState, paramType, value);

	if (paramType >= 0x1000u && paramType <= 0x1017u) {
		unsigned int slotIdx = paramType & 3u;
		unsigned int bit = 1u << slotIdx;
		SndxPlayerExtSlot *slot = &node->m_extSlots[slotIdx];
		if ((node->m_extMask & bit) == 0) {
			slot->m_modeA = 0;
			slot->m_modeB = 0;
			slot->m_valA = 0;
			slot->m_valB = 0;
			slot->m_valC = 4096u;
			slot->m_valD = 1000u;
			slot->m_valE = 0;
			slot->m_phase = 0.0f;
			node->m_extMask |= bit;
		}
		if (paramType <= 0x1003u)
			slot->m_modeA = (unsigned char)value;
		else if (paramType <= 0x1007u)
			slot->m_modeB = (unsigned char)value;
		else if (paramType <= 0x100Bu)
			slot->m_valA = (unsigned short)value;
		else if (paramType <= 0x100Fu)
			slot->m_valB = (unsigned short)value;
		else if (paramType <= 0x1013u)
			slot->m_valC = (unsigned short)value;
		else
			slot->m_valD = (unsigned short)value;
		return value;
	}

	if (node->m_vtbl->m_onSetParam != NULL)
		return node->m_vtbl->m_onSetParam(node, paramType, value);
	return value;
}

/* 0x81090a3c */
int sndxPlayerFaderFree(SndxPlayerFaderNode *fader)
{
	SndxPlayerState *state;
	SndxPlayerFaderNode *headNext;

	if (fader->m_owner != NULL)
		sndxPlayerNodeSetParam((SndxPlayerNode *)fader->m_owner,
				       fader->m_paramType, fader->m_targetValue);

	if (fader->m_next != fader) {
		fader->m_next->m_prev = fader->m_prev;
		fader->m_prev->m_next = fader->m_next;
		fader->m_prev = fader;
		fader->m_next = fader;
	}

	state = s_sndxPlayerState;
	headNext = (SndxPlayerFaderNode *)state->m_faderFreeList.m_next;
	fader->m_next = headNext;
	fader->m_prev = (SndxPlayerFaderNode *)&state->m_faderFreeList;
	headNext->m_prev = fader;
	state->m_faderFreeList.m_next = (SndxListNode *)fader;
	--state->m_faderFreeCount;
	return 0;
}

/* 0x81090a84 */
int sndxPlayerNodeFree(SndxPlayerNode *node)
{
	SndxPlayerDriverState *ds;
	SndxPlayerNode *child;
	SndxPlayerFaderNode *fader;

	for (;;) {
		child = sndxNodeFromLink(node->m_children.m_prev);
		if (child == NULL)
			break;
		sndxPlayerNodeFree(child);
	}

	if (node->m_vtbl->m_onTerm != NULL)
		node->m_vtbl->m_onTerm(node);

	if (node->m_resource != NULL) {
		sndxResourceRelease(node->m_resource);
		node->m_resource = NULL;
	}

	for (;;) {
		fader = (SndxPlayerFaderNode *)node->m_faders.m_prev->m_owner;
		if (fader == NULL)
			break;
		sndxPlayerFaderFree(fader);
	}

	node->m_stateWord = 0;
	ds = node->m_driverState;
	sndxLinkPushHead((SndxPlayerNodeLink *)&ds->m_freeList, &node->m_sibling);
	sndxLinkRemove(&node->m_global);
	--ds->m_freeCount;
	return 0;
}

/* 0x81090b28 */
int sndxPlayerNodeCallback(SndxPlayerNode *node, const unsigned int *cmd, unsigned int flags)
{
	if (*cmd != 3u || (node->m_nodeFlags & 1u) == 0) {
		sndxVoiceCmd(node->m_voiceState, *cmd);
		if (*cmd != 3u || (node->m_nodeFlags & 2u) == 0) {
			SndxPlayerNode *child = sndxNodeFromLink(node->m_children.m_prev);
			while (child != NULL) {
				sndxPlayerNodeCallback(child, cmd, flags);
				child = sndxNodeFromLink(child->m_sibling.m_prev);
			}
		}
	}
	return 0;
}

/* 0x81090b8c */
int sndxPlayerNodeCallSingle(void *node, int value)
{
	unsigned int arg = (unsigned int)value;
	return sndxPlayerNodeCallback((SndxPlayerNode *)node, &arg, 0u);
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

static inline int sndxPlayerNodeGetParam(SndxPlayerNode *node, unsigned int paramType)
{
	if (paramType < 0x2Du)
		return sndxVoiceGetParam(node->m_voiceState, paramType);
	if (paramType >= 0x1000u && paramType <= 0x1017u) {
		unsigned int slotIdx = paramType & 3u;
		SndxPlayerExtSlot *slot = &node->m_extSlots[slotIdx];
		if ((node->m_extMask & (1u << slotIdx)) == 0) {
			slot->m_modeA = 0;
			slot->m_modeB = 0;
			slot->m_valA = 0;
			slot->m_valB = 0;
			slot->m_valC = 4096u;
			slot->m_valD = 1000u;
			slot->m_valE = 0;
			slot->m_phase = 0.0f;
		}
		if (paramType <= 0x1003u)
			return slot->m_modeA;
		if (paramType <= 0x1007u)
			return slot->m_modeB;
		if (paramType <= 0x100Bu)
			return slot->m_valA;
		if (paramType <= 0x100Fu)
			return slot->m_valB;
		if (paramType <= 0x1013u)
			return slot->m_valC;
		return slot->m_valD;
	}
	if (node->m_vtbl->m_onGetParam != NULL)
		return node->m_vtbl->m_onGetParam(node, paramType);
	return 0;
}

static inline int sndxPlayerNodeClampParam(unsigned int paramType, int value)
{
	if (paramType < 0x1000u || paramType > 0x1017u)
		return sndxVoiceClampParam(paramType, value);
	if (paramType >= 0x1008u && paramType <= 0x100Bu) {
		if (value < -16384)
			return -16384;
		if (value > 0x4000)
			return 0x4000;
		return value;
	}
	if (paramType >= 0x100Cu && paramType <= 0x1013u) {
		if (value < 0)
			return 0;
		if (value > 0x4000)
			return 0x4000;
		return value;
	}
	if (paramType >= 0x1014u)
		return (value > 1) ? value : 1;
	return value;
}

__attribute__((always_inline))
static inline int sndxPlayerSetParamFadeImpl(SndxPlayerNode *node, unsigned int paramType,
				      int value, float fadeTime, unsigned int flags)
{
	SndxPlayerFaderNode *fader = (SndxPlayerFaderNode *)node->m_faders.m_prev->m_owner;
	int curValue;
	int targetValue;

	while (fader != NULL) {
		if (fader->m_paramType == paramType) {
			sndxPlayerFaderFree(fader);
			break;
		}
		fader = (SndxPlayerFaderNode *)fader->m_prev->m_self;
	}

	curValue = sndxPlayerNodeGetParam(node, paramType);
	targetValue = ((flags & 1u) != 0) ? (curValue + value) : value;
	targetValue = sndxPlayerNodeClampParam(paramType, targetValue);

	if (curValue == targetValue)
		return 0;

	if (fadeTime > 0.0f) {
		SndxPlayerState *state = s_sndxPlayerState;
		SndxPlayerFaderNode *newFader =
			(SndxPlayerFaderNode *)((SndxPlayerNodeLink *)state->m_faderFreeList.m_prev)->m_owner;
		if (newFader != NULL) {
			if (newFader->m_next != newFader) {
				newFader->m_next->m_prev = newFader->m_prev;
				newFader->m_prev->m_next = newFader->m_next;
				newFader->m_prev = newFader;
				newFader->m_next = newFader;
			}
			newFader->m_owner = node;
			newFader->m_paramType = paramType;
			newFader->m_curValue = curValue;
			newFader->m_targetValue = targetValue;
			newFader->m_elapsed = 0.0f;
			newFader->m_duration = fadeTime;
			newFader->m_invDuration = 1.0f / fadeTime;
			newFader->m_next = (SndxPlayerFaderNode *)node->m_faders.m_next;
			newFader->m_prev = (SndxPlayerFaderNode *)&node->m_faders;
			node->m_faders.m_next->m_prev = (SndxPlayerNodeLink *)newFader;
			node->m_faders.m_next = (SndxPlayerNodeLink *)newFader;
			++state->m_faderFreeCount;
			return 0;
		}
		sndxPlayerNodeSetParam(node, paramType, targetValue);
		return sndxPlayerLogWarn(-4, "c:/projects/sndx_systems/source/sndx/sndx_player.c",
					 1187, "Empty fader count (%d,%f,%d,%X)\n",
					 paramType, (double)fadeTime, value, flags);
	}

	sndxPlayerNodeSetParam(node, paramType, targetValue);
	return 0;
}

/* 0x81090e0e */
int sndxPlayerSetParamFade(SndxPlayerNode *node, unsigned int paramType,
			   int value, float fadeTime, unsigned int flags)
{
	return sndxPlayerSetParamFadeImpl(node, paramType, value, fadeTime, flags);
}

/* 0x810918a4 */
int sndxPlayerControlCallback(SndxPlayerNode *node, const SndxPlayerControlArg *arg,
			      unsigned int flags)
{
	return sndxPlayerSetParamFadeImpl(node, arg->m_paramType, arg->m_value,
					  arg->m_fadeTime, flags);
}

/* 0x81091188 */
float sndxPlayerEvalLfo(SndxPlayerNode *node, unsigned int slotIdx,
			unsigned char unipolar, unsigned int visitedMask)
{
	SndxPlayerExtSlot *slot = &node->m_extSlots[slotIdx];
	unsigned int nextMask = visitedMask | (1u << slotIdx);
	float phase = slot->m_phase + (float)slot->m_valA * 0.00006103515625f;
	float depth = (float)slot->m_valB * 0.00006103515625f;
	unsigned int targetPhaseMod = slotIdx + 0x100Cu;
	unsigned int targetDepthMod = slotIdx + 0x1008u;
	float wrapped;
	float wave = 0.0f;
	unsigned int i;

	for (i = 0; i < 4u; ++i) {
		if (i != slotIdx && (nextMask & (1u << i)) == 0 &&
		    (node->m_extMask & (1u << i)) != 0) {
			unsigned char mode = node->m_extSlots[i].m_modeA;
			if (mode == (unsigned char)targetPhaseMod) {
				depth *= sndxPlayerEvalLfo(node, i, 1u, nextMask);
			} else if (mode == (unsigned char)targetDepthMod) {
				phase += sndxPlayerEvalLfo(node, i, 0u, nextMask);
			}
		}
	}

	if (unipolar != 0)
		phase += 0.5f;
	wrapped = phase - (float)(int)phase;
	if (phase < 0.0f)
		wrapped += 1.0f;

	switch (slot->m_modeB) {
	case 0:
		wave = sndxCalcSine(wrapped);
		break;
	case 1:
		wave = (wrapped < 0.5f) ? (wrapped * 2.0f) : (wrapped * 2.0f - 1.0f);
		break;
	case 2:
		wave = (wrapped < 0.5f) ? (wrapped * -2.0f) : (1.0f - wrapped * 2.0f);
		break;
	case 3:
		if (wrapped < 0.25f)
			wave = wrapped * 4.0f;
		else if (wrapped < 0.75f)
			wave = 2.0f - wrapped * 4.0f;
		else
			wave = wrapped * 4.0f - 4.0f;
		break;
	case 4:
		wave = (wrapped < 0.5f) ? 1.0f : -1.0f;
		break;
	case 5:
		wave = (float)slot->m_valE * 0.00006103515625f;
		break;
	default:
		wave = 0.0f;
		break;
	}

	wave *= depth;
	if (unipolar != 0)
		wave = (1.0f - depth * 0.5f) + wave;
	return wave;
}

/* 0x81091392 */
int sndxPlayerPostUpdate(SndxPlayerNode *node, float scale)
{
	float dt = scale * ((float)sndxVoiceGetParam(node->m_voiceState, 14u) * 0.000244140625f);
	SndxPlayerFaderNode *fader = (SndxPlayerFaderNode *)node->m_faders.m_prev->m_owner;
	unsigned int i;
	SndxPlayerNode *child;

	while (fader != NULL) {
		float nextTime = fader->m_elapsed + dt;
		int delta = fader->m_targetValue - fader->m_curValue;
		SndxPlayerFaderNode *next;

		if (nextTime >= fader->m_duration)
			nextTime = fader->m_duration;
		fader->m_elapsed = nextTime;
		sndxPlayerNodeSetParam(node, fader->m_paramType,
				       (int)((float)fader->m_curValue +
					     ((float)delta * nextTime) * fader->m_invDuration));
		next = (SndxPlayerFaderNode *)fader->m_prev->m_self;
		if (fader->m_duration <= fader->m_elapsed)
			sndxPlayerFaderFree(fader);
		fader = next;
	}

	if (node->m_extMask != 0) {
		for (i = 0; i < 4u; ++i) {
			SndxPlayerExtSlot *slot = &node->m_extSlots[i];
			if ((node->m_extMask & (1u << i)) != 0 && slot->m_valB != 0) {
				float rateScale = dt * ((float)slot->m_valC * 0.000244140625f);
				float step = rateScale * (1000.0f / (float)slot->m_valD);
				unsigned int j;
				for (j = 0; j < 4u; ++j) {
					if (j != i && (node->m_extMask & (1u << j)) != 0) {
						unsigned char mode = node->m_extSlots[j].m_modeA;
						if (mode == (unsigned char)(i + 0x1010u) ||
						    mode == (unsigned char)(i + 0x1014u)) {
							float mod = sndxPlayerEvalLfo(node, j, 0u, 0u);
							step *= sndxCalcGainScale((int)(mod * 3072.0f));
						}
					}
				}
				slot->m_phase += step;
				if (slot->m_phase >= 1.0f) {
					if (slot->m_modeB == 5u)
						slot->m_valE = (unsigned short)(sndxRandInt() & 0x3FFFu);
					slot->m_phase = slot->m_phase - (float)(int)slot->m_phase;
					if (slot->m_phase < 0.0f)
						slot->m_phase += 1.0f;
				}
			}
		}
	}

	child = sndxNodeFromLink(node->m_children.m_prev);
	while (child != NULL) {
		SndxPlayerNode *next = sndxNodeFromLink(child->m_sibling.m_prev);
		sndxPlayerPostUpdate(child, dt);
		child = next;
	}
	return 0;
}

/* 0x81091666 */
int sndxPlayerEvalVoiceHierarchy(SndxPlayerNode *node, void *outVoice)
{
	SndxPlayerNode *cur = node;
	unsigned int prevChanId = 0xFFFFFFFFu;
	SndxPlayerInstanceHead *inst;

	sndxVoiceInit(outVoice);
	while (cur != NULL) {
		sndxVoiceMergeState(outVoice, cur->m_voiceState);
		if (cur->m_extMask != 0) {
			unsigned int i;
			for (i = 0; i < 4u; ++i) {
				if ((cur->m_extMask & (1u << i)) != 0) {
					unsigned char paramId = cur->m_extSlots[i].m_modeA;
					float baseVal = (float)sndxVoiceGetParam(outVoice, paramId);
					float result;
					switch (paramId) {
					case 3:
					case 4:
					case 5:
					case 6:
					case 0xF:
					case 0x10:
					case 0x1D:
					case 0x1E:
					case 0x1F:
					case 0x20:
					case 0x21:
					case 0x22:
					case 0x23:
					case 0x24:
					case 0x29:
					case 0x2A:
					case 0x2B:
					case 0x2C:
						result = sndxPlayerEvalLfo(cur, i, 1u, 0u) * baseVal;
						sndxVoiceSetParam(outVoice, paramId,
								  sndxVoiceClampParam(paramId, (int)result));
						break;
					case 7:
						result = baseVal + sndxPlayerEvalLfo(cur, i, 0u, 0u) * 4096.0f;
						sndxVoiceSetParam(outVoice, paramId,
								  sndxVoiceClampParam(paramId, (int)result));
						break;
					case 8:
						result = baseVal + sndxPlayerEvalLfo(cur, i, 0u, 0u) * 16384.0f;
						sndxVoiceSetParam(outVoice, paramId,
								  sndxVoiceClampParam(paramId, (int)result));
						break;
					case 9:
					case 0xE:
					case 0x19:
					case 0x1A:
					case 0x1B:
					case 0x1C: {
						float mod = sndxPlayerEvalLfo(cur, i, 0u, 0u);
						result = sndxCalcGainScale((int)(mod * 3072.0f)) * baseVal;
						sndxVoiceSetParam(outVoice, paramId,
								  sndxVoiceClampParam(paramId, (int)result));
						break;
					}
					case 0xD: {
						int panBase = sndxVoiceGetParam(outVoice, 10u);
						float mod = sndxPlayerEvalLfo(cur, i, 0u, 0u);
						int panRange = sndxVoiceGetParam(
							cur->m_voiceState, (mod < 0.0f) ? 11u : 12u);
						sndxVoiceSetParam(outVoice, 10u,
								  panBase + (int)(mod * (float)panRange));
						break;
					}
					default:
						break;
					}
				}
			}
		}
		if (cur->m_vtbl->m_onEvalVoice != NULL)
			cur->m_vtbl->m_onEvalVoice(cur, outVoice, prevChanId);
		prevChanId = cur->m_channelId;
		cur = cur->m_parent;
	}

	inst = (SndxPlayerInstanceHead *)node->m_instance;
	if (inst != NULL)
		sndxVoiceMergeState(outVoice, inst->m_voiceState);
	return 0;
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
	if (node->m_extMask != 0)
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

/* 0x8109052e */
int sndxPlayerCreateNode(SndxPlayerNode *parent, void *instance,
			 const SndxPlayerNodeReq *req, SndxPlayerNode **outNode)
{
	void *resource = NULL;
	void *lockedRes = NULL;
	int err = 0;

	if (req->m_ownerId >= 0) {
		err = sndxResourceAcquire(req->m_ownerId, &resource);
		if (err < 0) {
			if (resource != NULL) {
				sndxResourceUnlock(resource);
				sndxResourceRelease(resource);
			}
			return err;
		}
		sndxResourceLock(resource);
		lockedRes = resource;
	}

	if (req->m_driverId == 0x80u || req->m_driverId == 0x81u) {
		const SndxPlayerRequestEntry *entry;
		if (req->m_driverId == 0x80u) {
			entry = (const SndxPlayerRequestEntry *)sndxResourceGetRequest(
				lockedRes, req->m_reqIndex);
			if (entry == NULL) {
				err = sndxPlayerLogError(
					-11,
					"c:/projects/sndx_systems/source/sndx/sndx_player.c",
					415, "Unknown request index (%d)\n",
					req->m_reqIndex);
				if (resource != NULL) {
					sndxResourceUnlock(resource);
					sndxResourceRelease(resource);
				}
				return err;
			}
		} else {
			entry = (const SndxPlayerRequestEntry *)sndxResourceLookupTone(
				lockedRes, req->m_reqIndex, 0);
			if (entry == NULL) {
				err = sndxPlayerLogError(
					-11,
					"c:/projects/sndx_systems/source/sndx/sndx_player.c",
					427, "Unknown request index (%d)\n",
					req->m_reqIndex);
				if (resource != NULL) {
					sndxResourceUnlock(resource);
					sndxResourceRelease(resource);
				}
				return err;
			}
		}

		if (entry->m_type == 0) {
			SndxPlayerNodeReq childReq;
			childReq.m_header = 40u;
			childReq.m_ownerId = req->m_ownerId;
			childReq.m_channelId = req->m_channelId;
			childReq.m_nodeType = req->m_nodeType;
			childReq.m_driverId = 0;
			childReq.m_flags = req->m_flags;
			childReq.m_userData = req->m_userData;
			childReq.m_reqIndex = 0;
			childReq.m_param.m_targetId = entry->m_targetId;
			err = sndxPlayerNodeAlloc(resource, parent, instance, &childReq, outNode);
		} else if (entry->m_type == 1) {
			SndxPlayerNodeReq childReq;
			childReq.m_header = 28u;
			childReq.m_ownerId = req->m_ownerId;
			childReq.m_channelId = req->m_channelId;
			childReq.m_nodeType = req->m_nodeType;
			childReq.m_driverId = 1;
			childReq.m_flags = req->m_flags;
			childReq.m_userData = req->m_userData;
			childReq.m_reqIndex = 0;
			childReq.m_param.m_targetId = entry->m_targetId;
			err = sndxPlayerNodeAlloc(resource, parent, instance, &childReq, outNode);
		} else {
			err = sndxPlayerLogError(
				-11,
				"c:/projects/sndx_systems/source/sndx/sndx_player.c",
				485, "Unknown request type (%d)\n", entry->m_type);
		}
	} else if (req->m_driverId == 0x82u) {
		const void *regions[32];
		unsigned int count = sndxResourceCollectRegions(
			lockedRes, &req->m_reqIndex, regions, 32u);
		unsigned int i;
		unsigned int created = 0;

		if (count > 32u)
			count = 32u;

		for (i = 0; i < count; ++i) {
			const SndxPlayerRegionEntry *region =
				(const SndxPlayerRegionEntry *)regions[i];
			SndxPlayerNode *child = NULL;
			int rc;

			if (region->m_type == 0) {
				SndxPlayerNodeReq childReq;
				childReq.m_header = 40u;
				childReq.m_ownerId = req->m_ownerId;
				childReq.m_channelId = req->m_channelId;
				childReq.m_nodeType = req->m_nodeType;
				childReq.m_driverId = 0;
				childReq.m_flags = req->m_flags;
				childReq.m_userData = req->m_userData;
				childReq.m_reqIndex = 0;
				childReq.m_param.m_targetId = region->m_targetId;
				rc = sndxPlayerNodeAlloc(resource, parent, instance,
							 &childReq, &child);
			} else if (region->m_type == 1) {
				SndxPlayerNodeReq childReq;
				childReq.m_header = 28u;
				childReq.m_ownerId = req->m_ownerId;
				childReq.m_channelId = req->m_channelId;
				childReq.m_nodeType = req->m_nodeType;
				childReq.m_driverId = 1;
				childReq.m_flags = req->m_flags;
				childReq.m_userData = req->m_userData;
				childReq.m_reqIndex = 0;
				childReq.m_param.m_targetId = region->m_targetId;
				rc = sndxPlayerNodeAlloc(resource, parent, instance,
							 &childReq, &child);
			} else if (region->m_type == 0xFFu) {
				SndxPlayerNodeReq childReq;
				childReq.m_header = 24u;
				childReq.m_ownerId = req->m_ownerId;
				childReq.m_channelId = req->m_channelId;
				childReq.m_nodeType = req->m_nodeType;
				childReq.m_driverId = 0x80u;
				childReq.m_flags = req->m_flags;
				childReq.m_userData = req->m_userData;
				childReq.m_reqIndex = region->m_targetId;
				rc = sndxPlayerCreateNode(parent, instance, &childReq, &child);
			} else {
				err = sndxPlayerLogError(
					-11,
					"c:/projects/sndx_systems/source/sndx/sndx_player.c",
					576, "Unsupported region type (%d)\n",
					region->m_type);
				if (resource != NULL) {
					sndxResourceUnlock(resource);
					sndxResourceRelease(resource);
				}
				return err;
			}

			if (rc >= 0) {
				if (req->m_param.m_noteVel.m_velocity != 0x4000u)
					sndxVoiceSetParam(child->m_voiceState, 1u,
							  req->m_param.m_noteVel.m_velocity);
				if (region->m_baseNote >= 0)
					sndxVoiceSetParam(
						child->m_voiceState, 2u,
						region->m_pitchOffset +
							(((int)req->m_param.m_noteVel.m_note -
							  region->m_baseNote) << 7));
				if ((region->m_flags & 1u) != 0) {
					sndxVoiceSetParam(child->m_voiceState, 11u,
							  region->m_panLeft);
					sndxVoiceSetParam(child->m_voiceState, 12u,
							  region->m_panRight);
				}
				if ((region->m_flags & 0x10u) != 0)
					child->m_nodeFlags |= 1u;
				if (outNode != NULL)
					outNode[created] = child;
				++created;
			}
		}

		err = (created != 0) ? (int)created : -4;
	} else {
		err = sndxPlayerNodeAlloc(resource, parent, instance, req, outNode);
	}

	if (resource != NULL) {
		sndxResourceUnlock(resource);
		sndxResourceRelease(resource);
	}
	return err;
}
