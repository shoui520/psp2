#include "sndx_resource.h"

#include "sndx_helpers.h"
#include "sndx_system.h"

#include <kernel.h>
#include <stdarg.h>

extern void sndxMemZero(void *dst, unsigned int size);
extern void sndxMemMove(void *dst, const void *src, unsigned int size);
extern void sndxStrCopyN(char *dst, unsigned int size, const char *src);
extern int sndxMemCmp(const void *a, const void *b, unsigned int size);
extern int sndxStrCmp(const char *a, const char *b);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);

extern void sndxSystemStopResource(int handle);
extern void sndxSystemRebindAlias(int handle);
extern int sndxSystemGetUpdateThreadId(void);
extern int sndxSystemUpdateInternal(float deltaTime);
extern int sndxSystemReleaseRandomByOwner(uint32_t owner);
extern __attribute__((noinline))
int sndxResourceValidateHeader(const void *data);
extern int sndxResourceParseSections(SndxResource *res, const void *data);
extern int sndxResourceRegisterActive(SndxResource *res);
extern unsigned int sndxResourceCollectHandles(int *outHandles, unsigned int maxCount);
extern void *sndxResourceGetRequest(const void *target, unsigned int index);
extern void *sndxResourceLookupTone(const void *target, const char *name, int *outIndex);

SndxResourceManager *g_sndxResourceMgr = NULL;

static int sndxEnterApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value + 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

static int sndxLeaveApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value - 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

static void sndxSpinLock(unsigned int *lock)
{
	unsigned int tries = 0;
	unsigned int cur;

	while (1) {
		do {
			cur = __ldrex(lock);
		} while (cur == 0 && __strex(1u, lock) != 0);
		if (cur == 0)
			break;
		if (tries > 0x80u)
			sceKernelDelayThread(1000);
		else if (tries > 0x40u)
			sceKernelDelayThread(500);
		else if (tries > 0x20u)
			sceKernelDelayThread(199);
		else if (tries > 0x10u)
			sceKernelDelayThread(100);
		tries++;
	}
}

static void sndxSpinUnlock(unsigned int *lock)
{
	unsigned int cur;

	do {
		do {
			cur = __ldrex(lock);
		} while (cur == 1 && __strex(0u, lock) != 0);
	} while (cur != 1);
}

static int sndxResourceLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

int sndxResourceInit(SndxArena *arena, const SndxParamList *params,
		     SndxResourceHandleLayout *layout)
{
	int maxResources = 32;
	SndxResourceManager *mgr;
	SndxResource *pool;

	mgr = (SndxResourceManager *)sndxArenaAlloc(arena, sizeof(SndxResourceManager), 1);
	if (mgr != NULL)
		g_sndxResourceMgr = mgr;

	sndxParamGetInt(params, "maxResources", 32, &maxResources);
	if (maxResources < 1)
		maxResources = 1;
	else if (maxResources > 1024)
		maxResources = 1024;

	pool = (SndxResource *)sndxArenaAlloc(arena, (unsigned int)maxResources * 528u, 1);
	if (pool != NULL) {
		unsigned int i;
		mgr = g_sndxResourceMgr;
		mgr->m_listLock = 0;
		mgr->m_usedList.m_next = &mgr->m_usedList;
		mgr->m_usedList.m_prev = &mgr->m_usedList;
		mgr->m_usedList.m_owner = NULL;
		mgr->m_freeList.m_next = &mgr->m_freeList;
		mgr->m_freeList.m_prev = &mgr->m_freeList;
		mgr->m_freeList.m_owner = NULL;
		mgr->m_handleBase = layout->m_nextBase;
		mgr->m_handleEnd = layout->m_nextBase + (unsigned int)maxResources;
		mgr->m_handleMask = (1u << layout->m_indexBits) - 1u;
		mgr->m_genShift = layout->m_indexBits + 1u;

		for (i = 0; i < (unsigned int)maxResources; i++) {
			SndxResource *res = &pool[i];
			res->m_listNode.m_owner = res;
			res->m_refCount = i;
			res->m_handle = -1;
			res->m_generation = 0;
			res->m_lockWord = (int)0x80000000u;
			res->m_listNode.m_next = &res->m_listNode;
			res->m_listNode.m_prev = &res->m_listNode;

			res->m_listNode.m_next = mgr->m_freeList.m_next;
			res->m_listNode.m_prev = &mgr->m_freeList;
			res->m_listNode.m_next->m_prev = &res->m_listNode;
			res->m_listNode.m_prev->m_next = &res->m_listNode;
		}
		mgr->m_pool = pool;
		mgr->m_poolCount = (unsigned int)maxResources;
	}
	layout->m_nextBase += (unsigned int)maxResources;
	return 0;
}

int sndxResourceTerm(void)
{
	if (g_sndxResourceMgr != NULL) {
		sndxMemZero(g_sndxResourceMgr, sizeof(SndxResourceManager));
		g_sndxResourceMgr = NULL;
	}
	return 0;
}

unsigned int sndxResourceEnumActive(SndxResource **outList, unsigned int maxCount,
				    unsigned char lockList)
{
	SndxResourceManager *mgr = g_sndxResourceMgr;
	SndxResource *cur;
	unsigned int count = 0;

	if (lockList != 0) {
		sndxSpinLock(&mgr->m_listLock);
		mgr = g_sndxResourceMgr;
	}

	cur = mgr->m_usedList.m_prev->m_owner;
	while (cur != NULL) {
		if (outList != NULL && count < maxCount)
			outList[count] = cur;
		count++;
		cur = cur->m_listNode.m_prev->m_owner;
	}

	if (lockList != 0)
		sndxSpinUnlock(&mgr->m_listLock);
	return count;
}

static int sndxResourceLookupAndLock(int handle, unsigned char requireActive, const char *funcName,
				     SndxResource **outRes)
{
	SndxResourceManager *mgr = g_sndxResourceMgr;
	unsigned int masked = (unsigned int)handle & mgr->m_handleMask;
	SndxResource *res;
	int idx;
	int lockWord;
	unsigned int cur;

	*outRes = NULL;
	if (masked < mgr->m_handleBase || masked > mgr->m_handleEnd) {
		if (funcName != NULL) {
			sndxResourceLogLocal(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 374,
				"sceSndxResource%s() invalid handle (%d)\n", funcName, handle);
		}
		return -9;
	}
	idx = (int)(masked - mgr->m_handleBase);
	if (idx < 0) {
		if (funcName != NULL) {
			sndxResourceLogLocal(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 374,
				"sceSndxResource%s() invalid handle (%d)\n", funcName, handle);
		}
		return -9;
	}

	res = &mgr->m_pool[idx];
	do {
		lockWord = res->m_lockWord;
		if (lockWord < 0) {
			if (funcName != NULL) {
				sndxResourceLogLocal(
					-9, "c:/projects/sndx_systems/source/sndx/sndx_resource.c",
					384, "sceSndxResource%s() unknown handle (%d)\n", funcName,
					handle);
			}
			return -9;
		}
		do {
			cur = __ldrex((unsigned int *)&res->m_lockWord);
		} while (cur == (unsigned int)lockWord &&
			 __strex((unsigned int)(lockWord + 1),
				 (unsigned int *)&res->m_lockWord) != 0);
	} while (cur != (unsigned int)lockWord);

	if (res->m_handle != handle) {
		do {
			lockWord = res->m_lockWord;
			do {
				cur = __ldrex((unsigned int *)&res->m_lockWord);
			} while (cur == (unsigned int)lockWord &&
				 __strex(((unsigned int)lockWord & 0x80000000u) |
						 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
					 (unsigned int *)&res->m_lockWord) != 0);
		} while (cur != (unsigned int)lockWord);
		if (funcName != NULL) {
			sndxResourceLogLocal(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 384,
				"sceSndxResource%s() unknown handle (%d)\n", funcName, handle);
		}
		return -9;
	}

	if (requireActive != 0 && res->m_state != 1u) {
		do {
			lockWord = res->m_lockWord;
			do {
				cur = __ldrex((unsigned int *)&res->m_lockWord);
			} while (cur == (unsigned int)lockWord &&
				 __strex(((unsigned int)lockWord & 0x80000000u) |
						 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
					 (unsigned int *)&res->m_lockWord) != 0);
		} while (cur != (unsigned int)lockWord);
		if (funcName != NULL) {
			sndxResourceLogLocal(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 396,
				"sceSndxResource%s() unregistering handle (%d)\n", funcName,
				handle);
		}
		return -9;
	}

	*outRes = res;
	return 0;
}

typedef struct SxdBussEntry {
	uint32_t m_id;
	uint8_t m_bussId;
	uint8_t m_flags;
	uint16_t m_reserved;
	uint32_t m_paramA;
	uint32_t m_paramB;
} SxdBussEntry;

typedef struct SxdFxEntry {
	uint32_t m_id;
	uint8_t m_stage;
	uint8_t m_flags[3];
	uint32_t m_typeNameOff;
	uint32_t m_paramsOff;
	uint32_t m_extraA;
	uint32_t m_extraB;
} SxdFxEntry;

typedef struct SxdPatchBussItem {
	uint32_t m_nameOff;
	uint8_t m_bussId;
	uint8_t m_flags[3];
} SxdPatchBussItem;

typedef struct SxdPatchSendItem {
	uint8_t m_destId;
	uint8_t m_flags;
	int16_t m_gainQ7;
} SxdPatchSendItem;

typedef struct SxdPatchFxItem {
	uint32_t m_id;
	uint32_t m_nameOff;
	uint16_t m_fxIndex;
	uint8_t m_mode;
	uint8_t m_sendCount;
	uint32_t m_paramsOff;
	uint32_t m_sendsOff;
	uint32_t m_extra[3];
} SxdPatchFxItem;

typedef struct SxdPatchEntry {
	uint32_t m_id;
	uint32_t m_nameOff;
	uint32_t m_descOff;
	uint8_t m_stage;
	uint8_t m_bussCount;
	uint8_t m_fxCount;
	uint8_t m_masterMode;
	uint32_t m_bussOff;
	uint32_t m_fxOff;
	uint32_t m_masterParamsOff;
	uint32_t m_extra[5];
} SxdPatchEntry;

typedef struct SxdBussFxSection {
	uint32_t m_header;
	uint32_t m_bussCount;
	uint32_t m_bussOff;
	uint32_t m_fxCount;
	uint32_t m_fxOff;
	uint32_t m_patchCount;
	uint32_t m_patchOff;
} SxdBussFxSection;

__attribute__((noinline)) static int sndxResourceUnlinkAndRebind(SndxResource *res)
{
	SndxResourceManager *mgr;
	SndxResource *rebindTarget = NULL;
	SndxResourceNode *node = &res->m_listNode;

	sndxSpinLock(&g_sndxResourceMgr->m_listLock);
	mgr = g_sndxResourceMgr;

	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
	}
	node->m_next = mgr->m_freeList.m_next;
	node->m_prev = &mgr->m_freeList;
	node->m_next->m_prev = node;
	node->m_prev->m_next = node;

	if (res->m_aliasNode.m_tail != res) {
		SndxResource *child = res->m_aliasNode.m_tail;
		SndxResource *best = NULL;
		SndxResource *iter;

		rebindTarget = child;
		child->m_aliasTarget = (SndxResource *)&child->m_aliasNode;

		iter = mgr->m_usedList.m_prev->m_owner;
		while (iter != NULL) {
			if (iter != res) {
				int matched = 0;
				if ((iter->m_flags & 2u) != 0 &&
				    sndxStrCmp(iter->m_name, res->m_name) == 0)
					matched = 1;
				else if ((iter->m_flags & 4u) != 0 &&
					 sndxMemCmp(iter->m_digest, res->m_digest, 16) == 0)
					matched = 1;
				if (matched != 0 && (best == NULL || best->m_handle < iter->m_handle))
					best = iter;
			}
			iter = iter->m_listNode.m_prev->m_owner;
		}
		if (best != NULL) {
			child->m_aliasTarget = (SndxResource *)&best->m_aliasNode;
			best->m_aliasNode.m_tail = child;
		}
	}

	res->m_aliasTarget = (SndxResource *)&res->m_aliasNode;

	if ((res->m_flags & 6u) != 0) {
		int oldCount;
		unsigned int cur;
		do {
			oldCount = mgr->m_namedCount;
			do {
				cur = __ldrex((unsigned int *)&mgr->m_namedCount);
			} while (cur == (unsigned int)oldCount &&
				 __strex((unsigned int)(oldCount - 1),
					 (unsigned int *)&mgr->m_namedCount) != 0);
		} while (cur != (unsigned int)oldCount);
	}

	sndxSpinUnlock(&mgr->m_listLock);

	if (rebindTarget != NULL)
		sndxSystemRebindAlias(rebindTarget->m_handle);
	return 0;
}

__attribute__((noinline)) static int sndxResourceUnregisterInternal(int handle, void **outData,
								    unsigned int *outSize)
{
	SndxResource *res = NULL;
	int ret;
	int lockWord;
	unsigned int cur;
	int claimed;

	if (outData != NULL)
		*outData = NULL;
	if (outSize != NULL)
		*outSize = 0;

	if (sceKernelGetThreadId() == sndxSystemGetUpdateThreadId()) {
		return sndxResourceLogLocal(
			-6, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 881,
			"Resource unregister is called in updating (%X)",
			sndxSystemGetUpdateThreadId());
	}

	ret = sndxResourceLookupAndLock(handle, 1, NULL, &res);
	if (ret < 0)
		return ret;

	claimed = 1;
	do {
		lockWord = res->m_lockWord;
		if (lockWord < 0) {
			claimed = 0;
			break;
		}
		do {
			cur = __ldrex((unsigned int *)&res->m_lockWord);
		} while (cur == (unsigned int)lockWord &&
			 __strex((unsigned int)lockWord | 0x80000000u,
				 (unsigned int *)&res->m_lockWord) != 0);
	} while (cur != (unsigned int)lockWord);

	do {
		lockWord = res->m_lockWord;
		do {
			cur = __ldrex((unsigned int *)&res->m_lockWord);
		} while (cur == (unsigned int)lockWord &&
			 __strex(((unsigned int)lockWord & 0x80000000u) |
					 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
				 (unsigned int *)&res->m_lockWord) != 0);
	} while (cur != (unsigned int)lockWord);

	if (claimed == 0)
		return -7;

	while (((unsigned int)res->m_lockWord & 0x7FFFFFFFu) != 0)
		sceKernelDelayThread(1000);

	sndxResourceUnlinkAndRebind(res);
	res->m_state = 2u;

	if (res->m_activeVoiceCount > 0) {
		int waitTick = 0;
		do {
			if (waitTick-- == 0) {
				sndxSystemStopResource(handle);
				if (res->m_aliasNode.m_tail != res)
					sndxSystemStopResource(res->m_aliasNode.m_tail->m_handle);
				waitTick = 1000;
			}
			sndxSystemUpdateInternal(0.0f);
			sceKernelDelayThread(1000);
		} while (res->m_activeVoiceCount > 0);
	}

	if (res->m_copyBuffer != NULL) {
		sndxSystemFree(res->m_copyBuffer);
		res->m_copyBuffer = NULL;
	} else {
		if (outData != NULL)
			*outData = res->m_userData;
		if (outSize != NULL)
			*outSize = res->m_userSize;
	}

	sndxSystemReleaseRandomByOwner((uint32_t)handle);
	res->m_state = 0;
	return 0;
}

int sndxResourceAcquire(int handle, SndxResource **outRes)
{
	SndxResource *res = NULL;
	int ret;
	int lockWord;
	unsigned int cur;

	if (outRes == NULL)
		return -7;
	ret = sndxResourceLookupAndLock(handle, 1, NULL, &res);
	if (ret < 0)
		return ret;

	if (res->m_state == 1u) {
		SndxResource *target = res->m_aliasTarget;
		sndxResourceAddRef(target);
		*outRes = target;
	} else {
		*outRes = NULL;
	}

	do {
		lockWord = res->m_lockWord;
		do {
			cur = __ldrex((unsigned int *)&res->m_lockWord);
		} while (cur == (unsigned int)lockWord &&
			 __strex(((unsigned int)lockWord & 0x80000000u) |
					 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
				 (unsigned int *)&res->m_lockWord) != 0);
	} while (cur != (unsigned int)lockWord);

	return (*outRes != NULL) ? 0 : -9;
}

int sndxResourceAddRef(SndxResource *res)
{
	unsigned int oldVal;
	unsigned int cur;

	if (res == NULL)
		return -7;
	do {
		oldVal = res->m_refCount;
		do {
			cur = __ldrex(&res->m_refCount);
		} while (cur == oldVal && __strex(oldVal + 1u, &res->m_refCount) != 0);
	} while (cur != oldVal);
	return 0;
}

int sndxResourceRelease(SndxResource *res)
{
	unsigned int oldVal;
	unsigned int cur;

	if (res == NULL)
		return -7;
	do {
		oldVal = res->m_refCount;
		do {
			cur = __ldrex(&res->m_refCount);
		} while (cur == oldVal && __strex(oldVal - 1u, &res->m_refCount) != 0);
	} while (cur != oldVal);
	return 0;
}

int sndxResourceLock(SndxResource *res)
{
	unsigned int tries = 0;
	unsigned int lockWord;
	unsigned int nextWord;
	unsigned int cur;

	if (res == NULL)
		return -7;
	do {
		for (lockWord = (unsigned int)res->m_lockWord; (lockWord & 0x7FFF0000u) != 0;
		     lockWord = (unsigned int)res->m_lockWord) {
			if (tries > 0x80u)
				sceKernelDelayThread(1000);
			else if (tries > 0x40u)
				sceKernelDelayThread(500);
			else if (tries > 0x20u)
				sceKernelDelayThread(199);
			else if (tries > 0x10u)
				sceKernelDelayThread(100);
			tries++;
		}
		nextWord = lockWord + 1u;
		if (lockWord == 0)
			nextWord |= 0x80000000u;
		do {
			cur = __ldrex((unsigned int *)&res->m_lockWord);
		} while (cur == lockWord && __strex(nextWord, (unsigned int *)&res->m_lockWord) != 0);
	} while (cur != lockWord);
	return 0;
}

int sndxResourceUnlock(SndxResource *res)
{
	unsigned int oldVal;
	unsigned int nextVal;
	unsigned int cur;

	if (res == NULL)
		return -7;
	do {
		oldVal = (unsigned int)res->m_lockWord;
		nextVal = oldVal - 1u;
		if ((uint16_t)oldVal == 1u)
			nextVal = 0;
		do {
			cur = __ldrex((unsigned int *)&res->m_lockWord);
		} while (cur == oldVal && __strex(nextVal, (unsigned int *)&res->m_lockWord) != 0);
	} while (cur != oldVal);
	return 0;
}

int sndxResourceGetBussFxSetup(SndxResource *res, void *outParam, unsigned int *outSize)
{
	const SxdBussFxSection *sec;
	SndxArena arena;
	unsigned int *outWords = (unsigned int *)outParam;
	unsigned int *bussIds;
	unsigned int *fxDescs;
	unsigned int i;
	int ret;

	if (outSize != NULL)
		*outSize = 0;
	ret = sndxResourceLock(res);
	if (ret < 0)
		return ret;

	sec = (const SxdBussFxSection *)res->m_bussFxSection;
	if (sec == NULL) {
		ret = -11;
	} else {
		const SxdBussEntry *bussBase = NULL;
		const SxdFxEntry *fxBase = NULL;

		sndxArenaInit(&arena, outParam);
		sndxArenaAlloc(&arena, 16, 1);

		if (sec->m_bussOff != 0)
			bussBase = (const SxdBussEntry *)((const uint8_t *)&sec->m_bussOff +
							  sec->m_bussOff);
		bussIds = (unsigned int *)sndxArenaAlloc(&arena, sec->m_bussCount * 4u, 1);
		for (i = 0; i < sec->m_bussCount; i++) {
			if (bussIds != NULL)
				bussIds[i] = bussBase[i].m_bussId;
		}

		if (sec->m_fxOff != 0)
			fxBase = (const SxdFxEntry *)((const uint8_t *)&sec->m_fxOff + sec->m_fxOff);
		fxDescs = (unsigned int *)sndxArenaAlloc(&arena, sec->m_fxCount * 12u, 1);
		for (i = 0; i < sec->m_fxCount; i++) {
			if (fxDescs != NULL) {
				const SxdFxEntry *src = &fxBase[i];
				fxDescs[i * 3u + 0u] = src->m_stage;
				fxDescs[i * 3u + 1u] =
					src->m_typeNameOff != 0
						? (unsigned int)(uintptr_t)((const uint8_t *)&src->m_typeNameOff +
									    src->m_typeNameOff)
						: 0;
				fxDescs[i * 3u + 2u] =
					src->m_paramsOff != 0
						? (unsigned int)(uintptr_t)((const uint8_t *)&src->m_paramsOff +
									    src->m_paramsOff)
						: 0;
			}
		}

		if (outWords != NULL) {
			outWords[0] = sec->m_bussCount;
			outWords[1] = (unsigned int)(uintptr_t)bussIds;
			outWords[2] = sec->m_fxCount;
			outWords[3] = (unsigned int)(uintptr_t)fxDescs;
		}
		if (outSize != NULL)
			*outSize = sndxArenaTotalSize(&arena);
		ret = 0;
	}

	sndxResourceUnlock(res);
	return ret;
}

int sndxResourceFindBussFxPatch(SndxResource *res, const char *name)
{
	const SxdBussFxSection *sec;
	int ret;

	ret = sndxResourceLock(res);
	if (ret < 0)
		return ret;

	sec = (const SxdBussFxSection *)res->m_bussFxSection;
	ret = -11;
	if (sec != NULL && sec->m_patchOff != 0) {
		const SxdPatchEntry *patchBase =
			(const SxdPatchEntry *)((const uint8_t *)&sec->m_patchOff +
						sec->m_patchOff);
		unsigned int i;
		for (i = 0; i < sec->m_patchCount; i++) {
			const SxdPatchEntry *entry = &patchBase[i];
			if (entry->m_nameOff != 0 &&
			    sndxStrCmp((const char *)((const uint8_t *)&entry->m_nameOff +
						      entry->m_nameOff),
				       name) == 0) {
				ret = (int)i;
				break;
			}
		}
	}

	sndxResourceUnlock(res);
	return ret;
}

int sndxResourceGetBussFxPatch(SndxResource *res, unsigned int index, void *outPatch,
			       unsigned int *outSize)
{
	const SxdBussFxSection *sec;
	int ret;

	if (outSize != NULL)
		*outSize = 0;
	ret = sndxResourceLock(res);
	if (ret < 0)
		return ret;

	sec = (const SxdBussFxSection *)res->m_bussFxSection;
	if (sec == NULL || index >= sec->m_patchCount || sec->m_patchOff == 0) {
		ret = -11;
	} else {
		const SxdPatchEntry *patchBase =
			&((const SxdPatchEntry *)((const uint8_t *)&sec->m_patchOff +
						  sec->m_patchOff))[index];
		SndxArena arena;
		unsigned int *outWords = (unsigned int *)outPatch;
		unsigned int bussCount = patchBase->m_bussCount;
		unsigned int fxCount = patchBase->m_fxCount;
		unsigned int *bussItems;
		unsigned int *fxItems;
		unsigned int i;

		sndxArenaInit(&arena, outPatch);
		sndxArenaAlloc(&arena, 36, 1);

		bussItems = (unsigned int *)sndxArenaAlloc(&arena, bussCount * 8u, 1);
		if (patchBase->m_bussOff != 0) {
			const SxdPatchBussItem *bussSrc =
				(const SxdPatchBussItem *)((const uint8_t *)&patchBase->m_bussOff +
							   patchBase->m_bussOff);
			for (i = 0; i < bussCount; i++) {
				if (bussItems != NULL) {
					const SxdPatchBussItem *item = &bussSrc[i];
					bussItems[i * 2u + 0u] =
						item->m_nameOff != 0
							? (unsigned int)(uintptr_t)((const uint8_t *)&item->m_nameOff +
										    item->m_nameOff)
							: 0;
					bussItems[i * 2u + 1u] = item->m_bussId;
				}
			}
		}

		fxItems = (unsigned int *)sndxArenaAlloc(&arena, fxCount * 24u, 1);
		if (patchBase->m_fxOff != 0) {
			const SxdPatchFxItem *fxSrcBase =
				(const SxdPatchFxItem *)((const uint8_t *)&patchBase->m_fxOff +
							 patchBase->m_fxOff);
			for (i = 0; i < fxCount; i++) {
				const SxdPatchFxItem *fxSrc = &fxSrcBase[i];
				unsigned int sendCount = fxSrc->m_sendCount;
				unsigned int *sendItems =
					(unsigned int *)sndxArenaAlloc(&arena, sendCount * 8u, 1);
				if (fxSrc->m_sendsOff != 0) {
					const SxdPatchSendItem *sendSrc =
						(const SxdPatchSendItem *)((const uint8_t *)&fxSrc->m_sendsOff +
									   fxSrc->m_sendsOff);
					unsigned int j;
					for (j = 0; j < sendCount; j++) {
						if (sendItems != NULL) {
							float gain =
								(float)sendSrc[j].m_gainQ7 *
								0.0078125f;
							sendItems[j * 2u + 0u] = sendSrc[j].m_destId;
							*(float *)&sendItems[j * 2u + 1u] = gain;
						}
					}
				}
				if (fxItems != NULL) {
					fxItems[i * 6u + 0u] =
						fxSrc->m_nameOff != 0
							? (unsigned int)(uintptr_t)((const uint8_t *)&fxSrc->m_nameOff +
										    fxSrc->m_nameOff)
							: 0;
					fxItems[i * 6u + 1u] = fxSrc->m_fxIndex;
					fxItems[i * 6u + 2u] = fxSrc->m_mode;
					fxItems[i * 6u + 3u] =
						fxSrc->m_paramsOff != 0
							? (unsigned int)(uintptr_t)((const uint8_t *)&fxSrc->m_paramsOff +
										    fxSrc->m_paramsOff)
							: 0;
					fxItems[i * 6u + 4u] = sendCount;
					fxItems[i * 6u + 5u] = (unsigned int)(uintptr_t)sendItems;
				}
			}
		}

		if (outWords != NULL) {
			outWords[0] = patchBase->m_stage;
			outWords[1] =
				patchBase->m_nameOff != 0
					? (unsigned int)(uintptr_t)((const uint8_t *)&patchBase->m_nameOff +
								    patchBase->m_nameOff)
					: 0;
			outWords[2] =
				patchBase->m_descOff != 0
					? (unsigned int)(uintptr_t)((const uint8_t *)&patchBase->m_descOff +
								    patchBase->m_descOff)
					: 0;
			outWords[3] = bussCount;
			outWords[4] = (unsigned int)(uintptr_t)bussItems;
			outWords[5] = fxCount;
			outWords[6] = (unsigned int)(uintptr_t)fxItems;
			outWords[7] = patchBase->m_masterMode;
			outWords[8] =
				patchBase->m_masterParamsOff != 0
					? (unsigned int)(uintptr_t)((const uint8_t *)&patchBase->m_masterParamsOff +
								    patchBase->m_masterParamsOff)
					: 0;
		}
		if (outSize != NULL)
			*outSize = sndxArenaTotalSize(&arena);
		ret = 0;
	}

	sndxResourceUnlock(res);
	return ret;
}

typedef struct SxdFileHeader {
	uint32_t m_magic;
	uint32_t m_version;
	uint32_t m_fileSize;
	uint32_t m_flags;
	uint8_t m_digest[16];
	uint8_t m_info[64];
} SxdFileHeader;

typedef struct SndxResourceSourceInfo {
	uint8_t m_prefix[0x48];
	uint32_t m_sourceType;
	uint32_t m_sourceAlign;
	char m_sourceName[256];
	unsigned long long m_sourceSize;
} SndxResourceSourceInfo;

static void sndxResourceListSpinLock(void)
{
	unsigned int *lockPtr = &g_sndxResourceMgr->m_listLock;
	unsigned int tries = 0;
	unsigned int got;

	for (;;) {
		do {
			got = __ldrex(lockPtr);
		} while (got == 0 && __strex(1u, lockPtr) != 0);
		if (got == 0)
			break;
		if (tries > 0x80u)
			sceKernelDelayThread(1000);
		else if (tries > 0x40u)
			sceKernelDelayThread(500);
		else if (tries > 0x20u)
			sceKernelDelayThread(199);
		else if (tries > 0x10u)
			sceKernelDelayThread(100);
		++tries;
	}
}

static void sndxResourceListSpinUnlock(void)
{
	unsigned int *lockPtr = &g_sndxResourceMgr->m_listLock;
	unsigned int got;

	do {
		do {
			got = __ldrex(lockPtr);
		} while (got == 1u && __strex(0u, lockPtr) != 0);
	} while (got != 1u);
}

typedef struct SxdNameEntry {
	int32_t m_nameOff;
	uint32_t m_hash;
	int32_t m_index;
} SxdNameEntry;

typedef struct SxdResourceSectionTable {
	uint8_t m_aliasHeader[0x10];  /* 0xB0 */
	const uint8_t *m_base;        /* 0xC0 */
	uint32_t m_size;              /* 0xC4 */
	const void *m_toneA;          /* 0xC8 */
	const void *m_toneB;          /* 0xCC */
	const SxdNameEntry *m_names;  /* 0xD0 */
	uint32_t m_nameCount;         /* 0xD4 */
	const int32_t *m_reqs;        /* 0xD8 */
	uint32_t m_reqCount;          /* 0xDC */
	const void *m_waves;          /* 0xE0 */
	uint32_t m_waveCount;         /* 0xE4 */
	const void *m_seqs;           /* 0xE8 */
	uint32_t m_seqCount;          /* 0xEC */
	const void *m_bsfx;           /* 0xF0 */
} SxdResourceSectionTable;

typedef struct SxdChunkHeader {
	uint32_t m_magic;
	uint32_t m_size;
} SxdChunkHeader;

typedef struct SxdSectionHeader {
	uint32_t m_version;
	uint32_t m_count;
} SxdSectionHeader;

static const SxdSectionHeader *sndxFindSxdChunk(const uint8_t *data, uint32_t magic)
{
	const SxdFileHeader *hdr = (const SxdFileHeader *)data;
	uint32_t off = 0x60u;

	while (off < hdr->m_fileSize) {
		const SxdChunkHeader *chunk = (const SxdChunkHeader *)(data + off);
		if (chunk->m_magic == magic)
			return (const SxdSectionHeader *)(chunk + 1);
		off += sizeof(SxdChunkHeader) + chunk->m_size;
	}
	return NULL;
}

__attribute__((noinline))
int sndxResourceValidateHeader(const void *data)
{
	int err;

	if (data == NULL) {
		err = -7;
	} else if (((uintptr_t)data & 0xFu) != 0) {
		err = -10;
	} else if (*(const uint32_t *)data == 0x46445853u) {
		return 0;
	} else {
		err = -8;
	}

	if (err <= -10)
		return sndxResourceLogLocal(-10,
					    "c:/projects/sndx_systems/source/sndx/sndx_resource.c",
					    237, "System need %d[byte] alinged (%p)\n", 16, data);
	if (err == -8)
		return sndxResourceLogLocal(-8,
					    "c:/projects/sndx_systems/source/sndx/sndx_resource.c",
					    235, "Unknown format (%p)\n", data);
	return sndxResourceLogLocal(err, "c:/projects/sndx_systems/source/sndx/sndx_resource.c",
				    239, "Invalid resource paramter (%p)\n", data);
}

int sndxResourceParseSections(SndxResource *res, const void *data)
{
	const uint8_t *base = (const uint8_t *)data;
	const SxdFileHeader *hdr = (const SxdFileHeader *)base;
	SxdResourceSectionTable *tbl = (SxdResourceSectionTable *)&res->m_aliasNode;
	const SxdSectionHeader *sec;

	tbl->m_base = base;
	tbl->m_size = hdr->m_fileSize;

	sec = sndxFindSxdChunk(base, 0x454E4F54u);
	if (sec != NULL) {
		const uint8_t *payload = (const uint8_t *)(sec + 1);
		tbl->m_toneA = (sec->m_count >= 1u) ? payload : NULL;
		tbl->m_toneB = (sec->m_count >= 2u) ? (payload + 16) : NULL;
	} else {
		tbl->m_toneA = NULL;
		tbl->m_toneB = NULL;
	}

	sec = sndxFindSxdChunk(base, 0x454D414Eu);
	if (sec != NULL) {
		tbl->m_names = (const SxdNameEntry *)(sec + 1);
		tbl->m_nameCount = sec->m_count;
	} else {
		tbl->m_names = NULL;
		tbl->m_nameCount = 0;
	}

	sec = sndxFindSxdChunk(base, 0x44514552u);
	if (sec != NULL) {
		tbl->m_reqs = (const int32_t *)(sec + 1);
		tbl->m_reqCount = sec->m_count;
	} else {
		tbl->m_reqs = NULL;
		tbl->m_reqCount = 0;
	}

	sec = sndxFindSxdChunk(base, 0x44514553u);
	if (sec != NULL) {
		tbl->m_seqs = sec + 1;
		tbl->m_seqCount = sec->m_count;
	} else {
		tbl->m_seqs = NULL;
		tbl->m_seqCount = 0;
	}

	sec = sndxFindSxdChunk(base, 0x45564157u);
	if (sec != NULL) {
		tbl->m_waves = sec + 1;
		tbl->m_waveCount = sec->m_count;
	} else {
		tbl->m_waves = NULL;
		tbl->m_waveCount = 0;
	}

	tbl->m_bsfx = sndxFindSxdChunk(base, 0x58465342u);
	return 0;
}

int sndxResourceRegisterActive(SndxResource *res)
{
	SndxResource *rebind = NULL;
	SndxResourceManager *mgr;
	SndxResourceNode *node = &res->m_listNode;

	sndxResourceListSpinLock();
	mgr = g_sndxResourceMgr;
	if ((res->m_flags & 6u) != 0) {
		unsigned int *cntPtr = (unsigned int *)&mgr->m_namedCount;
		int cur;
		unsigned int got;
		do {
			cur = mgr->m_namedCount;
			do {
				got = __ldrex(cntPtr);
			} while (got == (unsigned int)cur && __strex(cur + 1, cntPtr) != 0);
		} while (got != (unsigned int)cur);
	}

	if ((res->m_flags & 6u) != 0) {
		SndxResource *it = mgr->m_usedList.m_owner;
		while (it != NULL) {
			if ((it->m_flags & 6u) == 0 && sndxStrCmp(it->m_name, res->m_name) == 0) {
				if (it->m_aliasTarget != (SndxResource *)&it->m_aliasNode) {
					SndxResourceAliasNode *oldNode =
						(SndxResourceAliasNode *)it->m_aliasTarget;
					oldNode->m_tail = (SndxResource *)oldNode->m_head;
				}
				it->m_aliasTarget = (SndxResource *)&res->m_aliasNode;
				res->m_aliasNode.m_tail = it;
				rebind = it;
				break;
			}
			it = it->m_listNode.m_prev->m_owner;
		}
	} else if (mgr->m_namedCount > 0) {
		SndxResource *it = mgr->m_usedList.m_owner;
		SndxResource *best = NULL;
		while (it != NULL) {
			int match = 0;
			if ((it->m_flags & 2u) != 0 && sndxStrCmp(it->m_name, res->m_name) == 0)
				match = 1;
			else if ((it->m_flags & 4u) != 0 &&
				 sndxMemCmp(it->m_digest, res->m_digest, 16u) == 0)
				match = 1;
			if (match != 0 && (best == NULL || best->m_handle < it->m_handle))
				best = it;
			it = it->m_listNode.m_prev->m_owner;
		}
		if (best != NULL) {
			res->m_aliasTarget = (SndxResource *)&best->m_aliasNode;
			best->m_aliasNode.m_tail = res;
		}
	}

	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
	}
	node->m_next = mgr->m_usedList.m_next;
	node->m_prev = &mgr->m_usedList;
	mgr->m_usedList.m_next->m_prev = node;
	mgr->m_usedList.m_next = node;
	sndxResourceListSpinUnlock();

	if (rebind != NULL)
		sndxSystemRebindAlias(rebind->m_handle);
	return 0;
}

unsigned int sndxResourceCollectHandles(int *outHandles, unsigned int maxCount)
{
	int ret = sndxEnterApi();
	if (ret != 0)
		return (unsigned int)ret;

	{
		unsigned int cap = g_sndxResourceMgr->m_poolCount;
		SndxResource *poolList[cap];
		unsigned int count = sndxResourceEnumActive(poolList, cap, 1);
		unsigned int i;
		for (i = 0; i < count; i++) {
			if (outHandles != NULL && i < maxCount)
				outHandles[i] = poolList[i]->m_handle;
		}
		if (sndxLeaveApi() != 0)
			return (unsigned int)-3;
		return count;
	}
}

void *sndxResourceGetRequest(const void *target, unsigned int index)
{
	const SxdResourceSectionTable *tbl = (const SxdResourceSectionTable *)target;
	const int32_t *entry;
	const void *res;

	if (tbl == NULL || tbl->m_reqCount <= index)
		return NULL;
	entry = (const int32_t *)tbl->m_reqs + index;
	if (*entry == 0)
		return NULL;
	res = (const uint8_t *)entry + *entry;
	if (res == NULL)
		return NULL;
	return (void *)res;
}

void *sndxResourceLookupTone(const void *target, const char *name, int *outIndex)
{
	const SxdResourceSectionTable *tbl = (const SxdResourceSectionTable *)target;
	const char *p;
	unsigned int hash = 0;
	int lo;
	int hi;

	if (outIndex != NULL)
		*outIndex = -1;
	if (tbl == NULL)
		return NULL;
	p = name;
	while (*p != '\0') {
		hash = (unsigned int)(int)*p + hash * 131u;
		p++;
	}

	lo = 0;
	hi = (int)tbl->m_nameCount - 1;
	while (lo <= hi) {
		int mid = (lo + hi) >> 1;
		const SxdNameEntry *entry = &tbl->m_names[mid];
		if (hash < entry->m_hash) {
			hi = mid - 1;
		} else if (hash > entry->m_hash) {
			lo = mid + 1;
		} else {
			while (entry != tbl->m_names && (entry - 1)->m_hash == hash)
				entry--;
			while (entry->m_hash == hash) {
				const char *entryName =
					(entry->m_nameOff != 0)
						? ((const char *)entry + entry->m_nameOff)
						: NULL;
				if (sndxStrCmp(entryName, name) == 0) {
					int idx = entry->m_index;
					int32_t relOff;
					if (outIndex != NULL)
						*outIndex = idx;
					relOff = tbl->m_reqs[idx];
					return (relOff != 0)
						       ? (void *)((const uint8_t *)&tbl->m_reqs[idx] +
								  relOff)
						       : NULL;
				}
				entry++;
			}
			sndxResourceLogLocal(-12,
					     "c:/projects/sndx_systems/source/sndx/sndx_resource.c",
					     1189, "Resource name info. has broken (%s,%X)\n", name,
					     hash);
			return NULL;
		}
	}
	return NULL;
}

int sndxResourceRegisterInternal(void *data, const char *name, unsigned long long size,
				 unsigned int flags)
{
	const uint8_t *src = (const uint8_t *)data;
	uint8_t *copyBuf = NULL;
	SndxResource *res = NULL;
	int ret;

	if ((flags & 1u) != 0) {
		SxdFileHeader hdr;
		if (src == NULL)
			return sndxResourceLogLocal(
				-7, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 738,
				"Invalid data address (%s)\n", NULL);
		sndxMemMove(&hdr, src, sizeof(hdr));
		if (hdr.m_magic != 0x46445853u)
			return sndxResourceLogLocal(
				-8, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 744,
				"Unknown format (%p,%02X%02X%02X%02X)\n", src, src[0], src[1],
				src[2], src[3]);
		copyBuf = (uint8_t *)sndxSystemAlloc(hdr.m_fileSize, 0);
		if (copyBuf == NULL) {
			ret = sndxResourceLogLocal(
				-4, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 757,
				"Couldn't allocate resource copy buffer (%d)\n", hdr.m_fileSize);
			return ret;
		}
		sndxMemMove(copyBuf, src, hdr.m_fileSize);
		src = copyBuf;
	}

	ret = sndxResourceValidateHeader(src);
	if (ret >= 0) {
		sndxResourceListSpinLock();
		res = g_sndxResourceMgr->m_freeList.m_owner;
		if (res != NULL) {
			SndxResourceNode *node = &res->m_listNode;
			if (node->m_next != node) {
				node->m_next->m_prev = node->m_prev;
				node->m_prev->m_next = node->m_next;
				node->m_prev = node;
				node->m_next = node;
			}
		}
		sndxResourceListSpinUnlock();

		if (res == NULL) {
			ret = sndxResourceLogLocal(
				-4, "c:/projects/sndx_systems/source/sndx/sndx_resource.c", 786,
				"Empty resource\n");
		} else {
			uint32_t *extraSlots = (uint32_t *)res->m_extraData;
			res->m_flags = flags;
			res->m_state = 1u;
			sndxMemMove(res->m_name, src + 0x20, 64u);
			sndxMemMove(res->m_digest, src + 0x10, 16u);
			sndxMemZero(res->m_sectionData, 32u);
			res->m_activeVoiceCount = 0;
			extraSlots[0] = (uint32_t)-1;
			extraSlots[1] = (uint32_t)-1;
			extraSlots[2] = (uint32_t)-1;
			extraSlots[3] = (uint32_t)-1;
			res->m_copyBuffer = copyBuf;
			res->m_aliasTarget = (SndxResource *)&res->m_aliasNode;
			res->m_aliasNode.m_head = (SndxResourceAliasNode *)res;
			res->m_aliasNode.m_tail = res;
			ret = sndxResourceParseSections(res, src);
			if (ret >= 0) {
				SndxResourceSourceInfo *info =
					(SndxResourceSourceInfo *)res->m_aliasTarget;
				SndxResourceManager *mgr = g_sndxResourceMgr;
				int handle;

				if (name != NULL) {
					info->m_sourceType = 2u;
					sndxStrCopyN(info->m_sourceName, 256u, name);
					info->m_sourceSize = size;
				} else {
					info->m_sourceType = 0u;
				}
				res->m_generation += 1u;
				handle = (int)((res->m_refCount + mgr->m_handleBase) |
					       ((res->m_generation << mgr->m_genShift) >> 1));
				res->m_handle = handle;
				res->m_lockWord = 0;
				ret = sndxResourceRegisterActive(res);
				if (ret >= 0)
					return handle;
			}
		}

		if (res != NULL) {
			SndxResourceNode *node = &res->m_listNode;
			sndxResourceListSpinLock();
			if (node->m_next != node) {
				node->m_next->m_prev = node->m_prev;
				node->m_prev->m_next = node->m_next;
				node->m_prev = node;
				node->m_next = node;
			}
			node->m_next = g_sndxResourceMgr->m_freeList.m_next;
			node->m_prev = &g_sndxResourceMgr->m_freeList;
			g_sndxResourceMgr->m_freeList.m_next->m_prev = node;
			g_sndxResourceMgr->m_freeList.m_next = node;
			sndxResourceListSpinUnlock();
		}
	}

	if (copyBuf != NULL)
		sndxSystemFree(copyBuf);
	return ret;
}

int wpSndxRegisterResource(void *data, const char *name, unsigned long long size, unsigned int flags)
{
	struct {
		void *data;
		const char *name;
		unsigned long long size;
		unsigned int flags;
	} args;
	int ret;

	args.data = data;
	args.name = name;
	args.size = size;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		ret = sndxResourceRegisterInternal(data, name, size, flags);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxResourceRegister", "P T U64 X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxResourceUnregister(int handle, void **outData, unsigned int *outSize)
{
	int args[1];
	int ret;

	args[0] = handle;
	if (outData != NULL)
		*outData = NULL;
	if (outSize != NULL)
		*outSize = 0;
	ret = sndxEnterApi();
	if (ret == 0) {
		ret = sndxResourceUnregisterInternal(handle, outData, outSize);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxResourceUnregister", "H &P &S",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sndxResourceFindToneByName(int resourceHandle, const char *name, int *outHandle)
{
	int ret;

	if (outHandle != NULL)
		*outHandle = -1;
	ret = sndxEnterApi();
	if (ret != 0)
		return ret;
	if (name == NULL) {
		ret = sndxResourceLogLocal(-7, "c:/projects/sndx_systems/source/sndx/sndx_resource.c",
					   1908, "Invalid request name (%p)\n", NULL);
	} else if (resourceHandle == 15) {
		unsigned int maxCount = g_sndxResourceMgr->m_poolCount;
		int handles[16];
		unsigned int count = sndxResourceCollectHandles(handles, maxCount);
		unsigned int i;

		ret = -11;
		for (i = 0; i < count; i++) {
			int curHandle = handles[count - 1 - i];
			ret = sndxResourceFindToneByName(curHandle, name, NULL);
			if (ret >= 0) {
				if (outHandle != NULL)
					*outHandle = curHandle;
				break;
			}
		}
		if (i >= count)
			ret = -11;
	} else {
		SndxResource *res = NULL;
		ret = sndxResourceAcquire(resourceHandle, &res);
		if (ret >= 0) {
			int toneIndex = 0;
			sndxResourceLock(res);
			if (sndxResourceLookupTone(res->m_aliasTarget, name, &toneIndex) != NULL) {
				ret = toneIndex;
				if (outHandle != NULL)
					*outHandle = resourceHandle;
			} else {
				ret = -11;
			}
			sndxResourceUnlock(res);
			sndxResourceRelease(res);
		}
	}
	if (sndxLeaveApi() != 0)
		return -3;
	return ret;
}

int sndxResourceUpdate(void)
{
	return 0;
}

typedef struct SxdToneBank {
	uint32_t m_flags;
	uint16_t m_minNote;
	uint16_t m_maxNote;
	uint16_t m_entryCount;
	uint16_t m_align;
	int32_t m_entriesOff;
} SxdToneBank;

typedef struct SxdNoteGroup {
	uint32_t m_flags;
	uint16_t m_note;
	uint16_t m_minVel;
	uint16_t m_maxVel;
	uint16_t m_regionCount;
	int32_t m_regionsOff;
} SxdNoteGroup;

typedef struct SxdRegionRange {
	uint16_t m_head[4];
	uint16_t m_minVel;
	uint16_t m_maxVel;
} SxdRegionRange;

/* 0x81097b78 */
unsigned int sndxResourceCollectRegions(const SxdResourceSectionTable *resource,
					const uint16_t *query,
					const void **outRegions, unsigned int maxCount)
{
	const SxdToneBank *bank;
	const SxdNoteGroup *group = NULL;
	unsigned int count = 0;
	uint16_t bankIdx;
	uint16_t note;
	uint16_t vel;
	const uint8_t *entriesBase;
	const uint8_t *regionBase;
	unsigned int stride;

	if (resource == NULL)
		return 0;
	bankIdx = query[0];
	if (bankIdx >= 2u)
		return 0;
	bank = (const SxdToneBank *)((bankIdx == 0) ? resource->m_toneA : resource->m_toneB);
	if (bank == NULL || bank->m_entryCount == 0)
		return 0;
	note = query[1];
	if (bank->m_minNote > note || bank->m_maxNote < note)
		return 0;

	entriesBase = (bank->m_entriesOff != 0)
		? ((const uint8_t *)&bank->m_entriesOff + bank->m_entriesOff)
		: NULL;

	if ((bank->m_flags & 1u) != 0) {
		group = (const SxdNoteGroup *)(entriesBase + (unsigned int)(note - bank->m_minNote) * 16u);
	} else {
		int lo = 0;
		int hi = (int)bank->m_entryCount - 1;
		while (lo <= hi) {
			int mid = (lo + hi) >> 1;
			const SxdNoteGroup *cand =
				(const SxdNoteGroup *)(entriesBase + (unsigned int)mid * 16u);
			if ((int)note >= (int)cand->m_note) {
				if ((int)cand->m_note >= (int)note) {
					group = cand;
					break;
				}
				lo = mid + 1;
			} else {
				hi = mid - 1;
			}
		}
		if (group == NULL)
			return 0;
	}

	vel = query[2];
	if (group->m_minVel > vel || group->m_maxVel < vel)
		return 0;

	regionBase = (group->m_regionsOff != 0)
		? ((const uint8_t *)&group->m_regionsOff + group->m_regionsOff)
		: NULL;
	stride = ((group->m_flags & 4u) != 0) ? 20u : 12u;

	if ((group->m_flags & 1u) != 0) {
		if (outRegions != NULL)
			outRegions[0] = regionBase + (unsigned int)(vel - group->m_minVel) * stride;
		return 1u;
	}

	if ((group->m_flags & 2u) != 0) {
		unsigned int i;
		const uint8_t *cur = regionBase;
		for (i = 0; i < (unsigned int)group->m_regionCount; ++i) {
			const SxdRegionRange *range = (const SxdRegionRange *)cur;
			if (range->m_minVel <= vel && range->m_maxVel >= vel) {
				if (outRegions != NULL && count < maxCount)
					outRegions[count] = cur;
				++count;
			}
			cur += stride;
		}
		return count;
	}

	{
		int lo = 0;
		int hi = (int)group->m_regionCount - 1;
		while (lo <= hi) {
			int mid = (lo + hi) >> 1;
			const SxdRegionRange *cand =
				(const SxdRegionRange *)(regionBase + (unsigned int)mid * stride);
			if ((int)vel >= (int)cand->m_minVel) {
				if ((int)cand->m_maxVel >= (int)vel) {
					if (outRegions != NULL && maxCount != 0)
						outRegions[0] = cand;
					return 1u;
				}
				lo = mid + 1;
			} else {
				hi = mid - 1;
			}
		}
	}
	return 0;
}

/* 0x810979e2 */
int sndxResourceFindSubData(const SxdResourceSectionTable *resource, const void *ptr)
{
	if (ptr != NULL)
		return (int)((uintptr_t)ptr - (uintptr_t)resource->m_base);
	return 0;
}

typedef struct SndxResourceHandleNode {
	void *m_self;
	const int *m_handlePtr;
} SndxResourceHandleNode;

/* 0x810979fc */
int sndxResourceGetHandle(const SndxResourceHandleNode *node)
{
	if (node != NULL)
		return *node->m_handlePtr;
	return -1;
}

/* 0x810979f0 */
const char *sndxResourceFindSubDataWithDefault(const SxdResourceSectionTable *resource,
					       unsigned int offset, const char *fallback)
{
	if (offset != 0)
		return (const char *)resource->m_base + offset;
	return fallback;
}

/* 0x81097a0e */
const void *sndxResourceGetWave(const SxdResourceSectionTable *resource, unsigned int index)
{
	const int32_t *entry;
	const void *res;

	if (resource == NULL || resource->m_waveCount <= index)
		return NULL;
	entry = (const int32_t *)resource->m_waves + index;
	if (*entry == 0)
		return NULL;
	res = (const uint8_t *)entry + *entry;
	if (res == NULL)
		return NULL;
	return res;
}

/* 0x81097a2e */
const void *sndxResourceGetSeq(const SxdResourceSectionTable *resource, unsigned int index)
{
	const int32_t *entry;
	const void *res;

	if (resource == NULL || resource->m_seqCount <= index)
		return NULL;
	entry = (const int32_t *)resource->m_seqs + index;
	if (*entry == 0)
		return NULL;
	res = (const uint8_t *)entry + *entry;
	if (res == NULL)
		return NULL;
	return res;
}

/* 0x81097dca */
const void *sndxResourceGetBussFxSection(const SxdResourceSectionTable *resource)
{
	if (resource != NULL)
		return (const uint8_t *)&resource->m_bsfx + 8;
	return NULL;
}

/* 0x81099382 */
int sndxResourceGetRefCount(int handle)
{
	SndxResource *res = NULL;
	int ret;
	int lockWord;
	unsigned int cur;
	int ref;

	do {
		ref = g_sndxApiCounter;
		if (ref < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)ref &&
			 __strex((unsigned int)(ref + 1),
				 (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)ref);

	ret = sndxResourceLookupAndLock(handle, 0, NULL, &res);
	if (ret >= 0) {
		ret = (int)res->m_refCount;
		do {
			lockWord = res->m_lockWord;
			do {
				cur = __ldrex((unsigned int *)&res->m_lockWord);
			} while (cur == (unsigned int)lockWord &&
				 __strex(((unsigned int)lockWord & 0x80000000u) |
						 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
					 (unsigned int *)&res->m_lockWord) != 0);
		} while (cur != (unsigned int)lockWord);
	}

	do {
		ref = g_sndxApiCounter;
		if (ref < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)ref &&
			 __strex((unsigned int)(ref - 1),
				 (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)ref);

	return ret;
}

typedef struct SxdChunkHdr {
	uint32_t m_tag;
	uint32_t m_size;
} SxdChunkHdr;

typedef struct SxdReqdChunk {
	uint32_t m_flags;
	uint32_t m_count;
} SxdReqdChunk;

typedef struct SxdBsfxChunk {
	uint32_t m_flags;
	uint32_t m_dataSize;
	uint32_t m_meta[3];
	uint32_t m_bankCount;
} SxdBsfxChunk;

/* 0x81098c66 */
int sndxResourceParseHeaderInfo(const void *base, void *outInfo)
{
	const uint8_t *bytes = (const uint8_t *)base;
	const uint32_t *hdr = (const uint32_t *)base;
	uint32_t *out = (uint32_t *)outInfo;
	uint32_t fileSize;
	uint32_t off;
	int ret;

	ret = sndxResourceValidateHeader(base);
	if (ret < 0)
		return ret;

	if (out != NULL) {
		out[0] = (uint32_t)(uintptr_t)(bytes + 0x20);
		out[1] = hdr[2];
		out[2] = hdr[3];
	}

	fileSize = hdr[2];
	off = 0x60u;
	while (off < fileSize) {
		const SxdChunkHdr *chunk = (const SxdChunkHdr *)(bytes + off);
		uint32_t dataOff = off + sizeof(SxdChunkHdr);
		if (chunk->m_tag == 0x44514552u) {
			const SxdReqdChunk *reqd = (const SxdReqdChunk *)(bytes + dataOff);
			if (out != NULL)
				out[3] = reqd->m_count;
			break;
		}
		off = dataOff + chunk->m_size;
	}
	if (off >= fileSize && out != NULL)
		out[3] = 0u;

	fileSize = hdr[2];
	off = 0x60u;
	while (off < fileSize) {
		const SxdChunkHdr *chunk = (const SxdChunkHdr *)(bytes + off);
		uint32_t dataOff = off + sizeof(SxdChunkHdr);
		if (chunk->m_tag == 0x58465342u) {
			const SxdBsfxChunk *bsfx = (const SxdBsfxChunk *)(bytes + dataOff);
			if (out != NULL) {
				out[4] = bsfx->m_bankCount;
				out[5] = bsfx->m_dataSize;
			}
			break;
		}
		off = dataOff + chunk->m_size;
	}
	if (off >= fileSize && out != NULL) {
		out[4] = 0u;
		out[5] = 0u;
	}

	return 0;
}

typedef struct SndxResourceHandleSlot {
	uint32_t m_slotHeader[2];
	uint32_t m_refCount;
	uint32_t m_lockWord;
	const void *m_base;
	uint8_t m_mid[0x28 - 0x14];
	const uint32_t *m_toneOffsets;
	unsigned int m_toneCount;
	uint8_t m_nameHead[0x50 - 0x30];
	char m_name[0x100];
	uint32_t m_attrA;
	uint32_t m_attrB;
} SndxResourceHandleSlot;

typedef struct SxdToneOption {
	uint8_t m_tag;
	uint8_t m_optFlags;
	int16_t m_skip;
	uint32_t m_value;
} SxdToneOption;

typedef struct SxdToneEntry {
	uint32_t m_flags;
	uint8_t m_kind;
	uint8_t m_entryAlign[3];
	uint32_t m_metaOffset;
	uint32_t m_nameOffset;
	SxdToneOption m_firstOpt;
} SxdToneEntry;

typedef struct SndxResourceInfoOut {
	const void *m_base;
	const char *m_name;
	uint32_t m_attrA;
	uint32_t m_attrB;
	uint32_t m_headerInfo[6];
} SndxResourceInfoOut;

typedef struct SndxResourceToneOut {
	int m_handle;
	const char *m_name;
	const char *m_extraName;
	uint8_t m_isLoop;
	uint8_t m_isStream;
	uint16_t m_toneFlags;
	uint32_t m_kind;
	unsigned int m_index;
	uint32_t m_extraValue;
} SndxResourceToneOut;

/* 0x81098d1a */
int sndxResourceGetInfo(int handle, void *outPtr)
{
	SndxResourceInfoOut *out = (SndxResourceInfoOut *)outPtr;
	SndxResourceHandleSlot *res = NULL;
	int ref, ret;
	unsigned int cur, lockWord;

	if (out != NULL)
		sndxMemZero(out, 0x28u);

	do {
		ref = g_sndxApiCounter;
		if (ref < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)ref &&
			 __strex((unsigned int)(ref + 1),
				 (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)ref);

	ret = sndxResourceLookupAndLock(handle, 0, NULL, (SndxResource **)&res);
	if (ret >= 0) {
		if (out != NULL) {
			sndxResourceLock((SndxResource *)res);
			out->m_base = res->m_base;
			out->m_name = res->m_name;
			out->m_attrA = res->m_attrA;
			out->m_attrB = res->m_attrB;
			sndxResourceParseHeaderInfo(res->m_base, out->m_headerInfo);
			do {
				lockWord = res->m_lockWord;
				uint32_t next = lockWord - 1u;
				if ((uint16_t)next == 0u)
					next = 0u;
				do {
					cur = __ldrex((unsigned int *)&res->m_lockWord);
				} while (cur == lockWord &&
					 __strex(next, (unsigned int *)&res->m_lockWord) != 0);
			} while (cur != lockWord);
		}
		if (res != NULL) {
			do {
				lockWord = res->m_refCount;
				do {
					cur = __ldrex((unsigned int *)&res->m_refCount);
				} while (cur == lockWord &&
					 __strex(lockWord - 1u, (unsigned int *)&res->m_refCount) != 0);
			} while (cur != lockWord);
		}
		ret = 0;
	}

	do {
		ref = g_sndxApiCounter;
		if (ref < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)ref &&
			 __strex((unsigned int)(ref - 1),
				 (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)ref);

	return ret;
}

/* 0x81099182 */
int sndxResourceGetToneInfo(int handle, unsigned int index, void *outPtr)
{
	SndxResourceToneOut *out = (SndxResourceToneOut *)outPtr;
	SndxResourceHandleSlot *res = NULL;
	int ref, ret;
	unsigned int cur, lockWord;

	if (out != NULL)
		sndxMemZero(out, 0x1Cu);

	do {
		ref = g_sndxApiCounter;
		if (ref < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)ref &&
			 __strex((unsigned int)(ref + 1),
				 (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)ref);

	ret = sndxResourceLookupAndLock(handle, 0, NULL, (SndxResource **)&res);
	if (ret >= 0) {
		sndxResourceLock((SndxResource *)res);
		if (res != NULL && res->m_toneCount > index &&
		    res->m_toneOffsets[index] != 0) {
			const uint8_t *slotBase = (const uint8_t *)&res->m_toneOffsets[index];
			uint32_t rel = res->m_toneOffsets[index];
			const SxdToneEntry *entry = (const SxdToneEntry *)(slotBase + rel);
			const char *name = entry->m_nameOffset != 0
				? ((const char *)&entry->m_nameOffset) + entry->m_nameOffset
				: "";
			out->m_handle = handle;
			out->m_name = name;
			out->m_isStream = (entry->m_flags & 4u) != 0 ? 1 : 0;
			out->m_isLoop = (entry->m_flags & 2u) != 0 ? 1 : 0;
			out->m_extraValue = 0;
			out->m_extraName = "";
			out->m_kind = entry->m_kind;
			out->m_index = index;
			if ((entry->m_flags & 1u) != 0) {
				const SxdToneOption *opt = &entry->m_firstOpt;
				while (opt != NULL) {
					if (opt->m_tag == 9u) {
						out->m_extraName = opt->m_value != 0
							? ((const char *)&opt->m_value) + opt->m_value
							: NULL;
					} else if (opt->m_tag == 8u) {
						out->m_extraValue = opt->m_value;
					}
					opt = opt->m_skip != 0
						? (const SxdToneOption *)(((const char *)&opt->m_skip) + opt->m_skip)
						: NULL;
				}
			}
			ret = 0;
		} else {
			ret = -11;
		}
		if (res != NULL) {
			do {
				lockWord = res->m_lockWord;
				uint32_t next = lockWord - 1u;
				if ((uint16_t)next == 0u)
					next = 0u;
				do {
					cur = __ldrex((unsigned int *)&res->m_lockWord);
				} while (cur == lockWord &&
					 __strex(next, (unsigned int *)&res->m_lockWord) != 0);
			} while (cur != lockWord);
		}
		if (res != NULL) {
			do {
				lockWord = res->m_refCount;
				do {
					cur = __ldrex((unsigned int *)&res->m_refCount);
				} while (cur == lockWord &&
					 __strex(lockWord - 1u, (unsigned int *)&res->m_refCount) != 0);
			} while (cur != lockWord);
		}
	}

	do {
		ref = g_sndxApiCounter;
		if (ref < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)ref &&
			 __strex((unsigned int)(ref - 1),
				 (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)ref);

	return ret;
}

typedef struct SxdRegionSfxEntry {
	uint32_t m_meta;
	uint16_t m_sfxIndex;
} SxdRegionSfxEntry;

/* 0x81097cf8 */
int sndxResourceFindToneMapSfx(int resourceHandle, uint16_t bank, uint16_t note, uint16_t vel)
{
	SndxResource *res = NULL;
	int ret;

	ret = sndxResourceAcquire(resourceHandle, &res);
	if (ret >= 0) {
		uint16_t query[4];
		const void *region = NULL;
		uint32_t lockWord;
		unsigned int cur;

		sndxResourceLock(res);
		query[0] = 1u;
		query[1] = bank;
		query[2] = note;
		query[3] = vel;
		ret = -11;
		if (sndxResourceCollectRegions((const SxdResourceSectionTable *)res,
					       query, &region, 1u) != 0u)
			ret = ((const SxdRegionSfxEntry *)region)->m_sfxIndex;
		if (res != NULL) {
			do {
				lockWord = res->m_lockWord;
				uint32_t next = lockWord - 1u;
				if ((uint16_t)next == 0u)
					next = 0u;
				do {
					cur = __ldrex((unsigned int *)&res->m_lockWord);
				} while (cur == lockWord &&
					 __strex(next, (unsigned int *)&res->m_lockWord) != 0);
			} while (cur != lockWord);
			do {
				lockWord = res->m_refCount;
				do {
					cur = __ldrex((unsigned int *)&res->m_refCount);
				} while (cur == lockWord &&
					 __strex(lockWord - 1u, (unsigned int *)&res->m_refCount) != 0);
			} while (cur != lockWord);
		}
	}
	return ret;
}
