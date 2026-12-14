/*
 * tzs_bridge.c: the bridge areas (smsc_proxy/tzs_bridge.h), Sony's one source for
 * both sides. The Non-secure kernel builds it here; the secure world's SceSblSmsched
 * includes it with TZS_BRIDGE_SECURE set to 1 and its imports named as the Non-secure
 * kernel's.
 *
 * Free areas are kept on a list per set. The Non-secure kernel holds its
 * lock with interrupts suspended from sceSblTzsBridgeAllocArgArea until
 * sceSblTzsBridgeFreeArgArea, the call in between.
 */
#ifndef TZS_BRIDGE_SECURE
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysroot.h>

#define TZS_BRIDGE_SECURE			0

#endif

#include <stddef.h>
#include <kernel/sysmem/debug.h>
#include <driver/smsc_proxy.h>
#include <driver/tzs_bridge.h>

/* name unknown: the links of a circular list of free areas */
typedef struct BridgeLink {
	struct BridgeLink *next;
	struct BridgeLink *prev;
} BridgeLink;

/* name unknown: a free list entry for one area */
typedef struct BridgeNode {
	BridgeLink link;
	void *area;
	SceUInt32 reserved;
} BridgeNode;

static SceKernelSpinlock s_listLock;
static BridgeNode s_intrNode[TZS_BRIDGE_AREAS];
static void *s_intrArea;
static BridgeNode s_argNode[TZS_BRIDGE_AREAS];
static void *s_argArea;
static SceUInt32 *s_intrIndex;
static BridgeLink s_intrFree;
#if !TZS_BRIDGE_SECURE
static int s_savedIntr[4];		/* by CPU, while an argument area is held */
#endif
static BridgeLink s_argFree;
static SceSblTzsBridgeMemory *s_memory;

static inline void ListInit(BridgeLink *head)
{
	head->next = head;
	head->prev = head;
}

static inline void ListAddTail(BridgeLink *head, BridgeLink *node)
{
	BridgeLink *tail = head->prev;

	node->next = head;
	head->prev = node;
	node->prev = tail;
	tail->next = node;
}

int sceSblTzsBridgeInit(void)
{
	SceSblTzsBridgeMemory *memory;
	int i;

	memory = sceKernelSysrootGetSharedMemory();
	s_memory = memory;
	if (memory == NULL)
		return SCE_SBL_ERROR_SMSCHED_NO_MEMORY;
	s_argArea = memory->argArea;
	s_intrArea = memory->intrArea;
	s_intrIndex = &memory->intrIndex;
	ListInit(&s_argFree);
	ListInit(&s_intrFree);
	for (i = 0; i < TZS_BRIDGE_AREAS; i++) {
		s_argNode[i].area = (char *)memory + i * TZS_BRIDGE_AREA_SIZE;
		s_intrNode[i].area = (char *)memory + offsetof(SceSblTzsBridgeMemory, intrArea) +
				     i * TZS_BRIDGE_AREA_SIZE;
		ListAddTail(&s_argFree, &s_argNode[i].link);
		ListAddTail(&s_intrFree, &s_intrNode[i].link);
	}
	s_listLock = 0;
	return 0;
}

#if !TZS_BRIDGE_SECURE
int sceSblTzsBridgeStart(void)
{
	int ret = sceSblTzsBridgeInit();

	if (ret >= 0) {
		sceKernelDcacheCleanRange(s_argArea, sizeof(s_memory->argArea));
		sceKernelDcacheCleanRange(s_intrArea, sizeof(s_memory->intrArea));
		sceKernelDcacheCleanRange(s_intrIndex, 0x40);
	}
	return ret;
}
#endif

/* a free area of a set taken; its index returned */
int sceSblTzsBridgeAlloc(void *areas, SceSize size, void **area, SceSize *areaSize)
{
	BridgeLink *head;
	BridgeNode *node;
	void *nodeArea;

	if (areas == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if (size > TZS_BRIDGE_AREA_SIZE)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if (area == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if (areaSize == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	head = (areas == s_argArea) ? &s_argFree : &s_intrFree;
	node = (BridgeNode *)head->next;
	if (&node->link == head)
		return SCE_SBL_ERROR_SMSCHED_NO_MEMORY;
	nodeArea = node->area;
	node->link.next->prev = node->link.prev;
	node->link.prev->next = node->link.next;
	node->link.next = &node->link;
	node->link.prev = &node->link;
	*area = nodeArea;
	*areaSize = size;
	sceKernelDcacheInvalidateRange(nodeArea, TZS_BRIDGE_AREA_SIZE);
	return ((char *)node->area - (char *)areas) >> 7;
}

#if TZS_BRIDGE_SECURE
int sceSblTzsBridgeAllocIntrArea(SceSize size, void **area, SceSize *areaSize)
{
	int ret;

	if (s_memory == NULL && (ret = sceSblTzsBridgeInit()) < 0)
		return ret;
	sceKernelSpinlockLowLock(&s_listLock);
	ret = sceSblTzsBridgeAlloc(s_intrArea, size, area, areaSize);
	sceKernelSpinlockLowUnlock(&s_listLock);
	return ret;
}
#else
int sceSblTzsBridgeAllocArgArea(SceSize size, void **area, SceSize *areaSize)
{
	int intr, ret;

	if (s_memory == NULL && (ret = sceSblTzsBridgeInit()) < 0)
		return ret;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_listLock);
	s_savedIntr[sceKernelCpuId()] = intr;
	ret = sceSblTzsBridgeAlloc(s_argArea, size, area, areaSize);
	if (ret >= 0) {
		/* interrupts stay suspended until sceSblTzsBridgeFreeArgArea */
		sceKernelSpinlockLowUnlock(&s_listLock);
		return ret;
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_listLock, intr);
	return ret;
}
#endif

/* an area written for the other side: made visible to it */
int sceSblTzsBridgePush(void *areas, int index)
{
	if (s_memory == NULL) {
		SCE_DBG_ASSERT(0, 338);
		return SCE_SBL_ERROR_SMSCHED_NO_MEMORY;
	}
	if (areas == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if ((unsigned int)index >= TZS_BRIDGE_AREAS)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	sceKernelDcacheCleanRange((char *)areas + index * TZS_BRIDGE_AREA_SIZE,
				   TZS_BRIDGE_AREA_SIZE);
	return 0;
}

int sceSblTzsBridgePushArgArea(int index)
{
	return sceSblTzsBridgePush(s_argArea, index);
}

#if TZS_BRIDGE_SECURE
int sceSblTzsBridgePushIntrArea(int index)
{
	*s_intrIndex = index;
	sceKernelDcacheCleanRange(s_intrIndex, TZS_BRIDGE_AREA_SIZE);
	return sceSblTzsBridgePush(s_intrArea, index);
}
#endif

/* an area the other side wrote: read from memory */
int sceSblTzsBridgePop(void *areas, int index, void **area, SceSize *areaSize)
{
	if (areas == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if ((unsigned int)index >= TZS_BRIDGE_AREAS)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if (area == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if (areaSize == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	*area = (char *)areas + index * TZS_BRIDGE_AREA_SIZE;
	*areaSize = TZS_BRIDGE_AREA_SIZE;
	sceKernelDcacheInvalidateRange(*area, TZS_BRIDGE_AREA_SIZE);
	return 0;
}

int sceSblTzsBridgePopArgArea(int index, void **area, SceSize *areaSize)
{
	int ret;

	if (s_memory == NULL && (ret = sceSblTzsBridgeInit()) < 0)
		return ret;
	return sceSblTzsBridgePop(s_argArea, index, area, areaSize);
}

#if !TZS_BRIDGE_SECURE
int sceSblTzsBridgePopIntrArea(void **area, SceSize *areaSize)
{
	int ret;

	if (s_memory == NULL && (ret = sceSblTzsBridgeInit()) < 0)
		return ret;
	sceKernelDcacheInvalidateRange(s_intrIndex, TZS_BRIDGE_AREA_SIZE);
	return sceSblTzsBridgePop(s_intrArea, *s_intrIndex, area, areaSize);
}
#endif

/* an area back on its set's free list */
int sceSblTzsBridgeFree(void *areas, int index)
{
	BridgeLink *head;
	BridgeNode *nodes;

	if (s_memory == NULL) {
		SCE_DBG_ASSERT(0, 411);
		return SCE_SBL_ERROR_SMSCHED_NO_MEMORY;
	}
	if (areas == NULL)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	if ((unsigned int)index >= TZS_BRIDGE_AREAS)
		return SCE_SBL_ERROR_SMSCHED_INVALID_ARGUMENT;
	head = (areas == s_argArea) ? &s_argFree : &s_intrFree;
	nodes = (areas == s_argArea) ? s_argNode : s_intrNode;
	sceKernelDcacheCleanRange((char *)areas + index * TZS_BRIDGE_AREA_SIZE,
				   TZS_BRIDGE_AREA_SIZE);
	ListAddTail(head, &nodes[index].link);
	return 0;
}

#if TZS_BRIDGE_SECURE
int sceSblTzsBridgeFreeIntrArea(int index)
{
	int ret;

	sceKernelSpinlockLowLock(&s_listLock);
	ret = sceSblTzsBridgeFree(s_intrArea, index);
	sceKernelSpinlockLowUnlock(&s_listLock);
	return ret;
}
#else
int sceSblTzsBridgeFreeArgArea(int index)
{
	int ret;

	sceKernelSpinlockLowLock(&s_listLock);
	ret = sceSblTzsBridgeFree(s_argArea, index);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_listLock, s_savedIntr[sceKernelCpuId()]);
	return ret;
}
#endif
