/*
 * musiccore_engine.cpp: playback engine slot lookup, priority resolution, and
 * slot info query (3.650.011-CEX: 0x811D5D66..0x811D6226, 0x811D305A).
 */
#include <stddef.h>
#include <std/new>
#include <std/string.h>
#include <kernel/appmgr.h>
#include <kernel/processmgr.h>
#include <kernel/threadmgr.h>
#include <allocator/heap_allocator.h>
#include "../../../shell.h"
#include "musiccore_engine.h"
#include "musiccore_playlists.h"
#include "musiccore_player_base.h"
#include "musiccore_player_types.h"
#include "musiccore_playlists.h"
#include "musiccore_heap.h"
#include "musiccore_util.h"

extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);
extern "C" uint32_t musicCoreEngineCalcMsgQueueSize(void);

struct ShellSoundOutExclusiveStatus {
	SceUInt32 isExclusive;
	SceUInt32 activeOwner;
};

int shellSoundOutExclusiveGetStatus(ShellSoundOutExclusiveStatus *outStatus);

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002)
#define MUSICCORE_ERR_NO_MEM	((int)0x8FFF0004)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005)

MusicCoreEnginePool *g_musicEnginePool = NULL;		/* 0x81544EC4 */
MusicCoreEngine *g_musicEngine = NULL;			/* 0x81544EC8 */
static paf::thread::Mutex g_musicEngineMutex("SceShellMusicCoreCtrlObj", 0); /* 0x8156EC98 */

/* 0x811DD094 */
int MusicCorePlayerBase::FillQueryInfo(MusicCoreSlotQueryHeader *outInfo,
				       int *outVolume, uint8_t *outHasVolume)
{
	if (m_session != NULL)
		musicCoreCopyQueryState(this, outInfo, &m_nextState);
	else
		musicCoreCopyQueryState(this, outInfo, &m_curState);

	outInfo->playerType = m_type;
	outInfo->slotId = m_slotId;
	outInfo->slotCookie = m_slotCookie;

	*outHasVolume = 1;
	int volume = (m_session != NULL) ? m_session->m_sm.GetVolume() : m_curState.paramA;
	if (volume == -1 || volume == -2 || volume == -3 || volume == -4) {
		*outHasVolume = 0;
	} else if (*outHasVolume == 1) {
		*outVolume = volume;
	}
	return 0;
}

/* 0x811DD1B8 */
__attribute__((noinline)) int MusicCorePlayerBase::PopError(uint32_t *ioSize, int rejMode,
				  void *outBuf, uint8_t *outHasError)
{
	if (rejMode == 1 && m_hasPendingRej == 0) {
		*ioSize = 4;
		*outHasError = 0;
		return 0;
	}
	if (m_rejList == NULL) {
		*ioSize = 4;
		return 0;
	}

	*outHasError = m_hasPendingRej;
	m_hasPendingRej = 0;
	MusicCoreRejNode *node = m_rejList->GetAt(0);
	if (node == NULL)
		return MUSICCORE_ERR_INTERNAL;

	*ioSize = node->m_nodeId;
	(void)outBuf;
	return 0;
}

/* 0x811D5D66 */
MusicCorePlayerBase *MusicCoreEngine::GetPlayerSlot(uint8_t slotId, uint8_t requireActive)
{
	uint8_t resolvedId = slotId;
	if (slotId == 0xEFu) {
		resolvedId = (m_curSlot != NULL) ? m_curSlot->m_slotId : 0xFFu;
	}

	int slotType = musicCoreSlotCategory(resolvedId);
	uint8_t slotIndex = musicCoreSlotIndex(resolvedId);
	MusicCorePlayerBase *slot = NULL;

	if (slotType == 0) {
		if (m_type0Pool == NULL)
			return NULL;
		slot = static_cast<MusicCorePlayerBase *>(
			m_type0Pool->GetActiveSlot(slotIndex));
	} else if (slotType == 1) {
		if (m_type1Pool == NULL)
			return NULL;
		slot = static_cast<MusicCorePlayerBase *>(
			m_type1Pool->GetActiveSlot(slotIndex));
	} else if (slotType == 2) {
		if (m_type2Pool == NULL)
			return NULL;
		slot = static_cast<MusicCorePlayerBase *>(
			m_type2Pool->GetActiveSlot(slotIndex));
	} else {
		return NULL;
	}

	if (slot != NULL && requireActive == 1 && slot->IsActive() == 0)
		return NULL;
	return slot;
}

/* 0x811D5E02 */
__attribute__((noinline)) int MusicCoreEngine::GetMeta(uint8_t slotId, MusicCoreMetaBufDesc *desc)
{
	MusicCorePlayerBase *slot = GetPlayerSlot(slotId, 1);
	if (slot == NULL)
		return MUSICCORE_ERR_PARAM;
	return slot->GetMeta(desc);
}

/* 0x811D5E24 */
int MusicCoreEngine::GetSlotPriorityInfo(uint8_t slotId, uint8_t *outPreemptedBy, int *outBgmPriority)
{
	MusicCorePlayerBase *bgmSlot = GetPlayerSlot(m_bgmSlotId, 1);
	MusicCorePlayerBase *appSlot = GetPlayerSlot(m_appSlotId, 1);
	MusicCorePlayerBase *exSlot = GetPlayerSlot(m_exSlotId, 1);

	int slotType = musicCoreSlotCategory(slotId);
	*outPreemptedBy = 0;

	AppmgrCurrentBgmState bgmState;
	sce_paf_memset(&bgmState, 0, sizeof(bgmState));
	int bgmRet = sceAppMgrGetCurrentBgmState2(&bgmState);
	*outBgmPriority = (bgmRet == 0) ? bgmState.priority : 0;

	MusicCorePlayerBase *target = NULL;
	MusicCorePlayerBase *others[2] = { NULL, NULL };

	if (slotType == 2) {
		if (slotId != m_exSlotId)
			return 0;
		target = exSlot;
		others[0] = appSlot;
		others[1] = bgmSlot;
	} else if (slotType == 1) {
		if (slotId != m_appSlotId)
			return 0;
		target = appSlot;
		others[0] = exSlot;
		others[1] = bgmSlot;
	} else if (slotType == 0) {
		if (slotId != m_bgmSlotId)
			return 0;
		target = bgmSlot;
		others[0] = exSlot;
		others[1] = appSlot;
	} else {
		return -1;
	}

	if (target == NULL)
		return -1;
	if (m_exclusiveActive != 0 && slotType != 2)
		return 0;

	MusicCoreSlotPriorityInfo targetInfo = target->GetPriorityInfo();
	for (int i = 0; i < 2; ++i) {
		MusicCorePlayerBase *other = others[i];
		if (other == NULL)
			continue;
		MusicCoreSlotPriorityInfo otherInfo = other->GetPriorityInfo();
		if (otherInfo.active == 1 && otherInfo.hasMedia == 1 &&
		    otherInfo.hasCustomLimit == 1 && targetInfo.priority <= otherInfo.priority) {
			if (targetInfo.priority < otherInfo.priority) {
				if (other->m_type == 2)
					*outPreemptedBy = 1;
				return 0;
			}
			if (targetInfo.maxCap == -1 || otherInfo.maxCap == -1 ||
			    targetInfo.maxCap == otherInfo.maxCap) {
				if (target->m_type < 0 || target->m_type > 2)
					return -1;
				if (target->m_type == 0)
					return 0;
				if (target->m_type == 1 && other->m_type == 2) {
					*outPreemptedBy = 1;
					return 0;
				}
			} else if (targetInfo.maxCap < otherInfo.maxCap) {
				return 0;
			}
		}
	}

	if (bgmRet != 0)
		return -1;

	int bgmPrio = (bgmState.priority > bgmState.subPriority)
		? bgmState.priority : bgmState.subPriority;
	if (bgmPrio == -1)
		bgmPrio = 0xFFFF;
	if (targetInfo.priority < bgmPrio) {
		*outPreemptedBy = 2;
		return 0;
	}

	ShellSoundOutExclusiveStatus exStatus;
	if (shellSoundOutExclusiveGetStatus(&exStatus) != 0)
		return -1;
	if (exStatus.activeOwner == 2 && target->m_type != 2)
		return 0;

	if (targetInfo.active != 1)
		return 0;
	if (targetInfo.hasMedia != 1)
		return 1;
	if (targetInfo.hasCustomLimit != 1)
		return 2;
	return 3;
}

/* 0x811D60FE */
int MusicCoreEngine::QuerySlotInfo(uint8_t slotId, MusicCoreSlotQueryHeader *outInfo,
				   int *outVolume, uint8_t *outHasVolume,
				   uint32_t *ioErrSize, void *outErrBuf,
				   uint8_t *outHasError, int rejMode)
{
	m_mutex.Lock();
	MusicCorePlayerBase *slot = GetPlayerSlot(slotId, 1);
	if (slot == NULL) {
		m_mutex.Unlock();
		return MUSICCORE_ERR_PARAM;
	}

	int ret = slot->FillQueryInfo(outInfo, outVolume, outHasVolume);
	if (ret != 0) {
		m_mutex.Unlock();
		return ret;
	}

	uint8_t preemptedBy = 0;
	int bgmPriority = 0;
	int prioState = GetSlotPriorityInfo(outInfo->slotId, &preemptedBy, &bgmPriority);
	outInfo->priorityState = static_cast<uint8_t>(prioState);
	outInfo->preemptedBy = preemptedBy;
	outInfo->bgmPriority = bgmPriority;
	outInfo->extraFlag = slot->GetExtraFlag();

	int useRej = 0;
	if (rejMode == 0) {
		useRej = 0;
	} else if (rejMode == 1) {
		useRej = 1;
	} else {
		*outHasError = 0;
		*ioErrSize = 4;
		m_mutex.Unlock();
		return 0;
	}

	ret = slot->PopError(ioErrSize, useRej, outErrBuf, outHasError);
	if (ret != 0) {
		*ioErrSize = 4;
		m_mutex.Unlock();
		return ret;
	}
	m_mutex.Unlock();
	return 0;
}

/* 0x811D305A */
int musicCoreEngineQuerySlotInfo(uint8_t slotId, MusicCorePublicSlotInfo *outInfo,
				 int *outVolume, uint8_t *outHasVolume)
{
	paf::memory::HeapAllocator *heapCtx = musicCoreGetAllocator();
	void *errBuf = operator new(0x828u, heapCtx);
	if (errBuf == NULL)
		return MUSICCORE_ERR_NO_MEM;

	MusicCoreSlotQueryHeader rawInfo;
	uint32_t errSize = 4;
	uint8_t hasError = 0;
	int ret = g_musicEngine->QuerySlotInfo(
		slotId, &rawInfo, outVolume, outHasVolume, &errSize, errBuf, &hasError, 2);
	operator delete(errBuf);
	if (ret != 0)
		return ret;

	outInfo->slotId = rawInfo.slotId;
	outInfo->playerType = rawInfo.playerType;
	outInfo->priorityState = rawInfo.priorityState;
	outInfo->slotIndex = -1;
	outInfo->statusA = 0;
	outInfo->statusB = 0;
	sce_paf_memcpy(outInfo->words, &reinterpret_cast<const uint32_t *>(&rawInfo)[7],
		       sizeof(outInfo->words));
	return 0;
}

extern "C" int sceKernelLockMutex(SceUID mutexId, int lockCount, unsigned int *timeout);
extern "C" int sceKernelUnlockMutex(SceUID mutexId, int unlockCount);
extern "C" int sceKernelDelayThread(unsigned int usec);
extern "C" int sceAudioOutSetVolume(int port, int flags, int *vol);

/* 0x811D6226 */
__attribute__((noinline)) int MusicCoreEngine::SetAudioMute(uint8_t muted, uint32_t *outDelayMs)
{
	return m_audioOutput.SetMute(muted, outDelayMs);
}

extern "C" int sceKernelGetSystemTime(uint64_t *outTime);

/* 0x811D5A80 */
int MusicCoreEngine::SendCommand(MusicCoreCmdTag cmdTag,
				 const void *reqData, uint32_t reqSize,
				 SceUInt *timeout, MusicCoreCmdReply *outReply)
{
	if (m_threadId == -1)
		return MUSICCORE_ERR_INTERNAL;
	if (m_cmdQueue == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (reqSize != 0 && reqData == NULL)
		return MUSICCORE_ERR_PARAM;

	MusicCoreMsgItem *item = NULL;
	int ret = m_cmdQueue->AllocItem(&item, timeout);
	if (ret == 0) {
		if (item == NULL) {
			ret = MUSICCORE_ERR_INTERNAL;
		} else if (reqSize > item->reqCapacity) {
			ret = MUSICCORE_ERR_NO_MEM;
		} else {
			uint32_t *dstTag = reinterpret_cast<uint32_t *>(&item->cmdHandleId);
			const uint32_t *srcTag = reinterpret_cast<const uint32_t *>(&cmdTag);
			dstTag[0] = srcTag[0];
			dstTag[1] = srcTag[1];
			item->reqSize = reqSize;
			sce_paf_memset(item->reqBuf, 0, item->reqCapacity);
			sce_paf_memcpy(item->reqBuf, reqData, item->reqSize);
			item->resSize = 8;
			sce_paf_memset(item->resBuf, 0, item->resCapacity);

			if (timeout == NULL)
				ret = m_cmdQueue->EnqueueAndWait(item, &m_ackNotifier, NULL);
			else
				ret = m_cmdQueue->EnqueueAndWait(item, NULL, timeout);

			if (ret == 0) {
				const uint8_t *resBytes = static_cast<const uint8_t *>(item->resBuf);
				ret = *reinterpret_cast<const int *>(resBytes);
				if (outReply != NULL) {
					outReply->result = ret;
					outReply->flags = resBytes[4];
				}
			}
		}
	}

	if (item != NULL && timeout == NULL)
		m_cmdQueue->FreeItem(item, NULL);
	return ret;
}

struct MusicCoreRepeatModeCmd {
	int value;
	MusicCoreRepeatModeCmd(int v) : value(v) {}
	virtual ~MusicCoreRepeatModeCmd() {}
};

struct MusicCoreShuffleModeCmd {
	int value;
	MusicCoreShuffleModeCmd(int v) : value(v) {}
	virtual ~MusicCoreShuffleModeCmd() {}
};

struct MusicCoreEqModeCmd {
	int value;
	MusicCoreEqModeCmd(int v) : value(v) {}
	virtual ~MusicCoreEqModeCmd() {}
};

/* 0x811D27B2 */
int musicCoreEngineSetRepeatMode(int handleId, uint8_t slotId, int mode)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x310Eu;
	MusicCoreRepeatModeCmd payload(mode);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2834 */
int musicCoreEngineSetShuffleMode(int handleId, uint8_t slotId, int enable)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x310Fu;
	int val = 0;
	if (enable != 0) {
		uint64_t now;
		sceKernelGetSystemTime(&now);
		val = (now == 0) ? 0x00EFDD50 : static_cast<int>(now);
	}
	MusicCoreShuffleModeCmd payload(val);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2A3E */
int musicCoreEngineSetEqMode(int handleId, uint8_t slotId, int mode)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3116u;
	MusicCoreEqModeCmd payload(mode);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D317A */
int musicCoreEngineQuerySlotError(uint8_t slotId, int unusedArg, int *outErrorKind,
				  void *outErrBuf, uint8_t *outHasError)
{
	(void)unusedArg;
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;

	MusicCoreSlotQueryHeader rawInfo;
	int volume = 0;
	uint8_t hasVolume = 0;
	uint32_t errSize = 4u;
	int ret = g_musicEngine->QuerySlotInfo(
		slotId, &rawInfo, &volume, &hasVolume, &errSize, outErrBuf, outHasError, 0);
	if (ret == 0) {
		if (errSize == 1u) {
			*outErrorKind = 1;
		} else if (errSize == 2u) {
			*outErrorKind = 2;
		} else if (errSize == 3u) {
			*outErrorKind = 3;
		} else {
			*outErrorKind = 4;
			*outHasError = 0;
		}
	}
	return ret;
}

/* 0x811D321A */
int musicCoreEngineSetAudioMute(uint8_t muted, uint32_t *outDelayMs)
{
	g_musicEngineMutex.Lock();
	int ret = (int)0x8FFF0002;
	if (g_musicEngine != NULL)
		ret = g_musicEngine->SetAudioMute(muted, outDelayMs);
	g_musicEngineMutex.Unlock();
	return ret;
}

struct MusicCoreOpenSlotCmd {
	uint8_t slotFlag;
	uint8_t pad[3];
	int priority;
	int owner0;
	int owner1;
	int owner2;
	int reserved;
	int owner3;
	int owner4;
	MusicCoreOpenSlotCmd(int prio, int ownerId0, int ownerId1,
			     int ownerId2, int ownerId3, int ownerId4)
		: slotFlag(0xFFu), priority(prio), owner0(ownerId0), owner1(ownerId1),
		  owner2(ownerId2), reserved(0), owner3(ownerId3), owner4(ownerId4) {}
	virtual ~MusicCoreOpenSlotCmd() {}
};

struct MusicCoreCloseSlotCmd {
	virtual ~MusicCoreCloseSlotCmd() {}
};

/* vtable 0x81532D68 */
struct MusicCoreImposeCbCmd {
	void *cb;
	MusicCoreImposeCbCmd(void *fn) : cb(fn) {}
	virtual ~MusicCoreImposeCbCmd() {}
};

/* vtable 0x81532D78 */
struct MusicCoreStatusCbCmd {
	void *cb;
	MusicCoreStatusCbCmd(void *fn) : cb(fn) {}
	virtual ~MusicCoreStatusCbCmd() {}
};

/* vtable 0x81532D88 */
struct MusicCoreVolumeCbCmd {
	void *cb;
	MusicCoreVolumeCbCmd(void *fn) : cb(fn) {}
	virtual ~MusicCoreVolumeCbCmd() {}
};

/* vtable 0x81532DA8 */
struct MusicCoreMetaCbCmd {
	void *cb;
	MusicCoreMetaCbCmd(void *fn) : cb(fn) {}
	virtual ~MusicCoreMetaCbCmd() {}
};

/* vtable 0x81532DF8 */
struct MusicCorePauseCbCmd {
	void *cb;
	MusicCorePauseCbCmd(void *fn) : cb(fn) {}
	virtual ~MusicCorePauseCbCmd() {}
};

struct MusicCorePosCbCmd {
	void *cb;
	uint32_t intervalUs;
	MusicCorePosCbCmd(void *fn, uint32_t interval) : cb(fn), intervalUs(interval) {}
	virtual ~MusicCorePosCbCmd() {}
};

struct MusicCoreMuteFlagCmd {
	uint8_t flag;
	uint8_t pad[3];
	MusicCoreMuteFlagCmd(uint8_t f) : flag(f) {}
	virtual ~MusicCoreMuteFlagCmd() {}
};

struct MusicCoreConfigCmd {
	int paramA;
	int paramB;
	int paramC;
	MusicCoreConfigCmd(int a, int b, int c) : paramA(a), paramB(b), paramC(c) {}
	virtual ~MusicCoreConfigCmd() {}
};

/* 0x811D2174 */
int musicCoreEngineOpenSlot(int handleId, uint8_t slotType, int priority, uint8_t *outSlotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotType;
	tag.internal = 0;
	tag.cmdCode = 0x810Bu;
	MusicCoreOpenSlotCmd payload(priority, 5, 0, 0, 0, 0);
	MusicCoreCmdReply reply;
	int ret = g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, &reply);
	if (ret == 0)
		*outSlotId = reply.flags;
	return ret;
}

/* 0x811D2226 */
int musicCoreEngineOpenSlotWithOwner(int handleId, uint8_t slotType, int priority,
				     uint8_t *outSlotId, const int *ownerIds)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotType;
	tag.internal = 0;
	tag.cmdCode = 0x810Bu;
	MusicCoreOpenSlotCmd payload(priority, ownerIds[0], ownerIds[1],
				     ownerIds[2], ownerIds[3], ownerIds[4]);
	MusicCoreCmdReply reply;
	int ret = g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, &reply);
	if (ret == 0)
		*outSlotId = reply.flags;
	return ret;
}

/* 0x811D22F4 */
int musicCoreEngineCloseSlot(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x810Cu;
	MusicCoreCloseSlotCmd payload;
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2372 */
int musicCoreEngineStopSlot(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x810Au;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D2AC0 */
int musicCoreEngineSetPauseCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0x0Fu;
	tag.internal = 0;
	tag.cmdCode = 0x810Du;
	MusicCorePauseCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2B3A */
int musicCoreEngineSetImposeCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0x0Fu;
	tag.internal = 0;
	tag.cmdCode = 0x8101u;
	MusicCoreImposeCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2BB4 */
int musicCoreEngineSetStatusCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8103u;
	MusicCoreStatusCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2C30 */
int musicCoreEngineSetVolumeCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8104u;
	MusicCoreVolumeCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2CAA */
int musicCoreEngineSetPosCb(int handleId, void *cb, uint32_t intervalUs)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8105u;
	MusicCorePosCbCmd payload(cb, intervalUs);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2D2E */
int musicCoreEngineSetMetaCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8106u;
	MusicCoreMetaCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2DA8 */
int musicCoreEngineSetDefaultMuteFlag(int handleId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8107u;
	MusicCoreMuteFlagCmd payload(0);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2E20 */
int musicCoreEngineSetMuteFlag(int handleId, uint8_t flag)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8107u;
	MusicCoreMuteFlagCmd payload(flag);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2E9C */
int musicCoreEngineClearMuteFlag(int handleId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8108u;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D2F04 */
int musicCoreEngineSetConfig(int handleId, const void *configBuf, int paramB, int paramC)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.internal = 0;
	tag.cmdCode = 0x8109u;
	MusicCoreConfigCmd payload(reinterpret_cast<int>(configBuf), paramB, paramC);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2F86 */
int musicCoreEngineGetMeta(uint8_t slotId, MusicCoreMetaBuf *outBufs)
{
	if (outBufs == NULL)
		return MUSICCORE_ERR_PARAM;

	int ret = (g_musicEngine == NULL) ? MUSICCORE_ERR_INTERNAL : 0;
	MusicCoreMetaBufDesc desc;
	sce_paf_memset(&desc, 0, sizeof(desc));

	if (ret == 0) {
		desc.entries[0] = outBufs[0];
		desc.entries[1] = outBufs[1];
		desc.entries[2] = outBufs[2];
		ret = g_musicEngine->GetMeta(slotId, &desc);
	}

	if (outBufs[0].ptr != NULL && outBufs[0].size != 0) {
		if (ret != 0)
			*static_cast<char *>(outBufs[0].ptr) = '\0';
		outBufs[0].size = sce_paf_strlen(static_cast<const char *>(desc.entries[0].ptr)) + 1u;
	} else {
		outBufs[0].size = 0;
	}

	if (outBufs[1].ptr != NULL && outBufs[1].size != 0) {
		if (ret != 0)
			*static_cast<char *>(outBufs[1].ptr) = '\0';
		outBufs[1].size = sce_paf_strlen(static_cast<const char *>(desc.entries[1].ptr)) + 1u;
	} else {
		outBufs[0].size = 0;
	}

	if (outBufs[2].ptr != NULL && outBufs[2].size != 0) {
		if (ret != 0)
			*static_cast<char *>(outBufs[2].ptr) = '\0';
		outBufs[2].size = sce_paf_strlen(static_cast<const char *>(desc.entries[2].ptr)) + 1u;
	} else {
		outBufs[2].size = 0;
	}
	return ret;
}

struct MusicCoreLoadTrackCmd {
	int flags;
	const void *trackDesc;
	int mode;
	int paramA;
	int paramB;
	int paramC;
	int optA;
	int optB;
	int optC;
	int optD;
	int optE;
	MusicCoreLoadTrackCmd()
		: flags(0), trackDesc(NULL), mode(0), paramA(0), paramB(0),
		  paramC(0), optA(0), optB(0), optC(0), optD(0), optE(0) {}
	virtual ~MusicCoreLoadTrackCmd() {}
};

struct MusicCoreLoadUriCmd {
	int flags;
	uint32_t uriLen;
	const char *uri;
	int uriFlags;
	MusicCoreLoadUriCmd() : flags(0), uriLen(0), uri(NULL), uriFlags(0) {}
	virtual ~MusicCoreLoadUriCmd() {}
};

struct MusicCorePlayCmd {
	int startParam;
	MusicCorePlayCmd(int p) : startParam(p) {}
	virtual ~MusicCorePlayCmd() {}
};

struct MusicCorePauseCmd {
	uint8_t pauseFlag;
	uint8_t pad[3];
	int pauseParam;
	MusicCorePauseCmd(uint8_t flag, int param) : pauseFlag(flag), pauseParam(param) {}
	virtual ~MusicCorePauseCmd() {}
};

struct MusicCorePlayParamCmd {
	int params[5];
	MusicCorePlayParamCmd()
	{
		params[0] = -1;
		params[1] = (int)0x80000000u;
		params[2] = -2;
		params[3] = -2;
		params[4] = -2;
	}
	virtual ~MusicCorePlayParamCmd() {}
};

struct MusicCoreSeekCmd {
	int targetMs;
	int seekMode;
	MusicCoreSeekCmd(int target) : targetMs(target), seekMode(-1) {}
	virtual ~MusicCoreSeekCmd() {}
};

struct MusicCoreEffectCmd {
	int mode;
	int paramA;
	int paramB;
	int paramC;
	MusicCoreEffectCmd() : mode(0), paramA(0), paramB(0), paramC(0) {}
	virtual ~MusicCoreEffectCmd() {}
};

struct MusicCoreTrickPlayCmd {
	int params[5];
	int trickArg;
	MusicCoreTrickPlayCmd() : trickArg(0) {}
	virtual ~MusicCoreTrickPlayCmd() {}
};

/* 0x811D23E4 */
int musicCoreEngineLoadTrack(int handleId, uint8_t slotId, const void *trackDesc)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (trackDesc == NULL)
		return MUSICCORE_ERR_PARAM;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3111u;
	const int *words = static_cast<const int *>(trackDesc);
	MusicCoreLoadTrackCmd payload;
	payload.flags = 0;
	payload.trackDesc = trackDesc;
	payload.mode = words[0x804 / 4];
	payload.paramA = words[0x808 / 4];
	payload.optA = words[0x810 / 4];
	payload.optB = words[0x814 / 4];
	payload.optC = words[0x818 / 4];
	payload.optD = words[0x81C / 4];
	payload.optE = words[0x820 / 4];
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D24A2 */
int musicCoreEngineLoadUri(int handleId, uint8_t slotId, const char *uri, int uriFlags)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (uri == NULL)
		return MUSICCORE_ERR_PARAM;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3112u;
	MusicCoreLoadUriCmd payload;
	uint32_t len = sce_paf_strlen(uri);
	if (len > 0x400u)
		len = 0x400u;
	payload.uriLen = len;
	payload.uri = uri;
	payload.uriFlags = uriFlags;
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2564 */
int musicCoreEngineStopPlayback(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x311Au;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D25D6 */
int musicCoreEnginePlay(int handleId, uint8_t slotId, int startParam)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x310Au;
	MusicCorePlayCmd payload(startParam);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2658 */
int musicCoreEnginePause(int handleId, uint8_t slotId, uint8_t pauseFlag, int pauseParam)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x310Bu;
	MusicCorePauseCmd payload(pauseFlag, pauseParam);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D26E0 */
int musicCoreEngineSetPlayParam(int handleId, uint8_t slotId, const int *playParams)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x310Du;
	MusicCorePlayParamCmd payload;
	sce_paf_memset(payload.params, 0, sizeof(payload.params));
	payload.params[0] = playParams[0];
	payload.params[1] = playParams[1];
	payload.params[2] = playParams[2];
	payload.params[3] = playParams[3];
	payload.params[4] = playParams[4];
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2902 */
int musicCoreEngineSeek(int handleId, uint8_t slotId, int targetMs)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3114u;
	MusicCoreSeekCmd payload(targetMs);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D298C */
int musicCoreEngineSetEffect(int handleId, uint8_t slotId, int effectMode,
			     int effectParamA, int effectParamB, int effectParamC)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3115u;
	MusicCoreEffectCmd payload;
	sce_paf_memset(&payload.mode, 0, 16u);
	payload.mode = effectMode;
	payload.paramA = effectParamA;
	payload.paramB = effectParamB;
	payload.paramC = effectParamC;
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D325A */
int musicCoreEngineSuspend(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3118u;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D32CC */
int musicCoreEngineTrickPlay(int handleId, uint8_t slotId, const int *playParams, int trickArg)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3117u;
	MusicCoreTrickPlayCmd payload;
	payload.params[0] = playParams[0];
	payload.params[1] = playParams[1];
	payload.params[2] = playParams[2];
	payload.params[3] = playParams[3];
	payload.params[4] = playParams[4];
	payload.trickArg = trickArg;
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D336C */
int musicCoreEngineReleaseAudio(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x3119u;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D33DE */
int musicCoreEngineResume(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag = {};
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = 0x311Bu;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* ==================================================================
 * musicCoreEngineInit / musicCoreEngineTerm / musicCoreEngineCreate
 * (0x811D2030, 0x811D2114, 0x811D55EE..0x811DC49F)
 * ================================================================== */

/* 0x811D2030 */
int musicCoreEngineInit()
{
	if (g_musicEngine != NULL)
		return 0;

	uint32_t totalSize = MusicCoreEnginePool::CalcTotalSize(8, 1, 2);
	void *mem = musicCoreMalloc(totalSize);
	if (mem == NULL)
		return MUSICCORE_ERR_NO_MEM;

	MusicCoreEnginePool *pool = new (mem) MusicCoreEnginePool(8, 1, 2, totalSize, 24u);
	g_musicEnginePool = pool;
	if (pool == NULL) {
		musicCoreFree(mem);
		return MUSICCORE_ERR_INTERNAL;
	}

	MusicCoreEngine *eng = NULL;
	int ret = pool->CreateEngine(&eng);
	if (eng == NULL)
		return MUSICCORE_ERR_NO_MEM;
	if (ret != 0) {
		g_musicEnginePool->DestroyEngine(eng);
		return ret;
	}

	g_musicEngineMutex.Lock();
	g_musicEngine = eng;
	g_musicEngineMutex.Unlock();
	return 0;
}

/* 0x811D2114 */
int musicCoreEngineTerm()
{
	g_musicEngineMutex.Lock();
	MusicCoreEngine *eng = g_musicEngine;
	g_musicEngine = NULL;
	g_musicEngineMutex.Unlock();

	if (eng != NULL) {
		eng->Stop();
		if (g_musicEnginePool != NULL)
			g_musicEnginePool->DestroyEngine(eng);
	}
	if (g_musicEnginePool != NULL) {
		g_musicEnginePool->~MusicCoreEnginePool();
		musicCoreFree(g_musicEnginePool);
		g_musicEnginePool = NULL;
	}
	return 0;
}

/* 0x811D555C */
void MusicCoreEngine::ResetSnapshot(MusicCoreSlotSnapshot *snap)
{
	uint8_t *b = snap->raw;
	b[0] = 0xFFu;
	b[1] = 0x0Fu;
	b[2] = 0xFFu;
	b[3] = 0xFFu;
	*reinterpret_cast<uint32_t *>(b + 0x04) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x0C) = 0;
	*reinterpret_cast<uint16_t *>(b + 0x10) = 0xFFFFu;
	*reinterpret_cast<uint32_t *>(b + 0x14) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x18) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x1C) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x20) = 0;
	*reinterpret_cast<int64_t *>(b + 0x28) = -1;
	*reinterpret_cast<int64_t *>(b + 0x30) = -1;
	*reinterpret_cast<int64_t *>(b + 0x38) = -1;
	*reinterpret_cast<uint32_t *>(b + 0x40) = 0;
	*reinterpret_cast<int32_t *>(b + 0x44) = -1;
	*reinterpret_cast<int32_t *>(b + 0x48) = -1;
	*reinterpret_cast<uint32_t *>(b + 0x4C) = 0;
	*reinterpret_cast<int32_t *>(b + 0x50) = -1;
	*reinterpret_cast<int32_t *>(b + 0x54) = -1;
	*reinterpret_cast<int32_t *>(b + 0x58) = -1;
	*reinterpret_cast<int32_t *>(b + 0x5C) = -1;
	*reinterpret_cast<uint32_t *>(b + 0x60) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x64) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x68) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x6C) = 1;
	*reinterpret_cast<uint32_t *>(b + 0x70) = 0x8000u;
	*reinterpret_cast<uint32_t *>(b + 0x74) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x78) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x7C) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x80) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x84) = 0;
	*reinterpret_cast<uint32_t *>(b + 0x88) = 0;
}

/* 0x811D55EE */
MusicCoreEngine::MusicCoreEngine(MusicCoreEnginePool *pool, int *outErr, uint32_t bufSize)
	: m_pool(pool),
	  m_threadId(-1),
	  m_waitSema(-1),
	  m_initErr(MUSICCORE_ERR_INTERNAL),
	  m_alignPad(0),
	  m_mutex("SceShellMusicCoreCtrlThr", 0),
	  m_ackMutex("SceShellMusicCoreCtrlAckWait", 0),
	  m_ackCond(m_ackMutex, "SceShellMusicCoreCtrlAckWait", 0),
	  m_ackNotifier(&m_ackCond, &m_ackMutex),
	  m_cmdQueue(NULL),
	  m_statusCb(NULL),
	  m_statusIntervalUs(100000u),
	  m_posCb(NULL),
	  m_posIntervalUs(0),
	  m_metaCb(NULL),
	  m_volumeCb(NULL),
	  m_imposeCb(NULL),
	  m_stateMgr(),
	  m_dbMgr(36),
	  m_curSlot(NULL),
	  m_curSlotActive(0),
	  m_type1Pool(NULL),
	  m_appSlotId(0xFFu),
	  m_type0Pool(NULL),
	  m_bgmSlotId(0xFFu),
	  m_type2Pool(NULL),
	  m_exSlotId(0xFFu),
	  m_audioOutput(),
	  m_audioState(-1),
	  m_systemState(),
	  m_flagsA(0),
	  m_flagsB(0),
	  m_flagsC(0),
	  m_flagsD(4),
	  m_exclusiveActive(0),
	  m_muteFlag(0),
	  m_storedQueue(NULL),
	  m_activeType(0xFFu),
	  m_activeFlag(0),
	  m_idleTracker(),
	  m_shellSuspended(0),
	  m_stopRequested(0)
{
	m_idleTracker.status = -1;
	MusicCoreSlotPriorityInfo initialSlot = {};
	initialSlot.slotType = -1;
	initialSlot.slotId = -1;
	initialSlot.valid = 1;
	initialSlot.enabledA = 1;
	initialSlot.enabledB = 1;
	initialSlot.priority = -1;
	initialSlot.maxCap = -1;
	m_systemState.exclusive = initialSlot;
	m_systemState.app = initialSlot;
	m_systemState.bgm = initialSlot;

	*outErr = MUSICCORE_ERR_INTERNAL;
	if (m_pool == NULL) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}

	SceUID sema = sceKernelCreateSema("SceShellMusicCoreCtrlWait", 0, 0, 1, NULL);
	if (sema < 0)
		return;
	m_waitSema = sema;

	uint32_t offset = sizeof(MusicCoreEngine);
	if (offset > bufSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}

	uint8_t *base = reinterpret_cast<uint8_t *>(this);
	uint32_t q1Size = MusicCoreMsgQueue::CalcBufferSize(2272u, 8u, 1u);
	if (offset + q1Size > bufSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	MusicCoreMsgQueue *cmdQueue = new (base + offset) MusicCoreMsgQueue(
		"SceShellMusicCoreCtrl", 2272u, 8u, 1u, outErr, q1Size);
	if (cmdQueue == NULL) {
		*outErr = MUSICCORE_ERR_INTERNAL;
		return;
	}
	if (*outErr != 0)
		return;
	m_cmdQueue = cmdQueue;
	offset += q1Size;

	uint32_t q2Size = MusicCoreMsgQueue::CalcBufferSize(2272u, 8u, 16u);
	if (offset + q2Size > bufSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	MusicCoreMsgQueue *storedQueue = new (base + offset) MusicCoreMsgQueue(
		"SceShellMusicCoreCtrlStored", 2272u, 8u, 16u, outErr, q2Size);
	if (storedQueue == NULL) {
		*outErr = MUSICCORE_ERR_INTERNAL;
		return;
	}
	if (*outErr != 0)
		return;
	m_storedQueue = storedQueue;

	m_pool->GetSlotPool(0, &m_type0Pool);
	m_pool->GetSlotPool(1, &m_type1Pool);
	m_pool->GetSlotPool(2, &m_type2Pool);

	for (int i = 0; i < 11; ++i)
		ResetSnapshot(&m_snapshots[i]);

	*outErr = Start();
}

/* 0x811D5B9E */
MusicCoreEngine::~MusicCoreEngine()
{
	Stop();
	if (m_storedQueue != NULL) {
		m_storedQueue->~MusicCoreMsgQueue();
		m_storedQueue = NULL;
	}
	if (m_cmdQueue != NULL) {
		m_cmdQueue->~MusicCoreMsgQueue();
		m_cmdQueue = NULL;
	}
	if (m_waitSema >= 0) {
		sceKernelDeleteSema(m_waitSema);
		m_waitSema = -1;
	}
}

/* 0x81426284 */
uint32_t MusicCoreEngine::GetTotalSize() const
{
	return musicCoreEngineCalcMsgQueueSize() + sizeof(MusicCoreEngine);
}

/* 0x811D6236 */
int MusicCoreEngine::Start()
{
	if (m_threadId >= 0)
		return 0;

	SceUID thid = sceKernelCreateThread(
		"SceShellMusicCoreController",
		&MusicCoreEngine::ThreadEntry,
		0x100000E3,
		0x4000u,
		0u,
		0,
		NULL);
	if (thid < 0)
		return thid;

	MusicCoreEngine *argp = this;
	int ret = sceKernelStartThread(thid, sizeof(argp), &argp);
	if (ret != 0) {
		sceKernelDeleteThread(thid);
		return ret;
	}

	ret = sceKernelWaitSema(m_waitSema, 1, NULL);
	if (ret < 0)
		return ret;

	if (m_initErr != 0)
		return m_initErr;

	m_threadId = thid;
	return 0;
}

/* 0x811D62E0 */
int MusicCoreEngine::Stop()
{
	if (m_threadId < 0)
		return 0;

	MusicCoreCmdTag tag = {};
	tag.handleId = 0;
	tag.slotId = 0x0Fu;
	tag.internal = 0;
	tag.cmdCode = 0x8100u;
	uint8_t emptyPayload = 0;
	SendCommand(tag, &emptyPayload, 1u, NULL, NULL);

	int exitStatus = 0;
	sceKernelWaitThreadEnd(m_threadId, &exitStatus, NULL);
	sceKernelDeleteThread(m_threadId);
	m_threadId = -1;
	return 0;
}

/* 0x811D8F2C */
__attribute__((noinline)) int MusicCoreEngine::MapError(int errCode)
{
	if (errCode == 0)
		return 0;

	switch (static_cast<uint32_t>(errCode)) {
	case 0x8FFF0006u:
	case 0x8FFF000Du:
		return (int)0x80100D08u;
	case 0x8FFF0008u:
	case 0x8FFF000Au:
		return (int)0x80100D02u;
	case 0x8FFF0009u:
		return (int)0x80100D03u;
	case 0x8FFF000Bu:
		return (int)0x80100D04u;
	case 0x8FFF000Fu:
		return (int)0x80100D07u;
	case 0x8FFF0010u:
		return (int)0x80100D06u;
	default:
		return (int)0x80100D00u;
	}
}

/* 0x811D857E */
int MusicCoreEngine::EnqueueInternalEvent(uint32_t handleId, uint8_t slotId, uint16_t cmdCode,
					  const void *payload, uint32_t size)
{
	if (m_storedQueue == NULL)
		return MUSICCORE_ERR_INTERNAL;

	MusicCoreMsgItem *item = NULL;
	int ret = m_storedQueue->AllocItem(&item, NULL);
	if (ret != 0 || item == NULL)
		return (ret != 0) ? ret : MUSICCORE_ERR_INTERNAL;

	if (size > item->reqCapacity) {
		m_storedQueue->FreeItem(item, NULL);
		return MUSICCORE_ERR_NO_MEM;
	}

	MusicCoreCmdTag tag = {};
	tag.handleId = handleId;
	tag.slotId = slotId;
	tag.internal = 0;
	tag.cmdCode = cmdCode;
	*reinterpret_cast<uint64_t *>(&item->cmdHandleId) =
		*reinterpret_cast<const uint64_t *>(&tag);
	item->reqSize = size;
	if (size > 0 && payload != NULL)
		sce_paf_memcpy(item->reqBuf, payload, size);
	item->resSize = 0;
	ret = m_storedQueue->EnqueueDeferred(item, NULL);
	if (ret != 0)
		m_storedQueue->FreeItem(item, NULL);
	return ret;
}

/* 0x811D857E */
void MusicCoreEngine::OnStateMgrResponse(const void *resp, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL || resp == NULL)
		return;
	self->EnqueueInternalEvent(0u, 0xEFu, 0x3200u, resp, sizeof(MusicCoreStateResponse));
}

/* 0x811D865E */
int MusicCoreEngine::OnStateMgrEvent(const void *ev, void *userArg, int mode)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL || ev == NULL)
		return 0;
	uint16_t cmdCode = static_cast<uint16_t>(0x3201u + static_cast<uint16_t>(mode));
	return self->EnqueueInternalEvent(0u, 0xEFu, cmdCode, ev, sizeof(MusicCoreStateResponse));
}

/* 0x811D875C */
int MusicCoreEngine::OnAudioOutAdopt(void *userArg, int priority, int enableFlag)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL)
		return MUSICCORE_ERR_PARAM;
	MusicCoreCmdTag tag = {};
	tag.handleId = 0;
	tag.slotId = 0xFFu;
	tag.internal = 1;
	tag.cmdCode = 0x8800u;
	MusicCoreBgmPrioCmdReq payload(priority, static_cast<uint8_t>(enableFlag));
	return self->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D87DA */
int MusicCoreEngine::OnAudioOutFadeDone(void *userArg, int flagA, int flagB)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL)
		return MUSICCORE_ERR_PARAM;
	MusicCoreCmdTag tag = {};
	tag.handleId = 0;
	tag.slotId = 0xFFu;
	tag.internal = 1;
	tag.cmdCode = 0x8801u;
	MusicCoreNotify6CmdReq payload(flagA, flagB);
	return self->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D8856 */
void MusicCoreEngine::OnDbMgrResponse(const void *resp, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL || resp == NULL)
		return;
	self->EnqueueInternalEvent(0u, 0xEFu, 0x3300u, resp, 0x8E0u);
}

/* 0x811D8C10 */
void MusicCoreEngine::OnDbMgrEvent(const void *ev, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL || ev == NULL)
		return;
	self->EnqueueInternalEvent(0u, 0xEFu, 0x3301u, ev, 0x40u);
}

/* 0x811D8C98 */
void MusicCoreEngine::UpdateSnapshotSlot(int slotType, const MusicCoreSlotQueryHeader *hdr)
{
	if (slotType < 0 || slotType >= 11 || hdr == NULL)
		return;
	sce_paf_memcpy(&m_snapshots[slotType], hdr, sizeof(MusicCoreSlotSnapshot));
}

/* 0x811D6236 */
__attribute__((noinline)) MusicCorePlayerBase *
MusicCoreEngine::FindInactiveSlot(int8_t slotType)
{
	MusicCoreSlotPool *pool = NULL;
	int count = 0;
	if (slotType > 0) {
		if (slotType <= 1) {
			pool = m_type1Pool;
			count = 1;
		} else {
			if (slotType > 2)
				return NULL;
			pool = m_type2Pool;
			count = 2;
		}
	} else {
		if (slotType < 0)
			return NULL;
		pool = m_type0Pool;
		count = 8;
	}
	if (pool == NULL)
		return NULL;
	for (int i = 0; i < count; ++i) {
		MusicCorePlayerBase *slot = static_cast<MusicCorePlayerBase *>(
			pool->GetActiveSlot(static_cast<uint8_t>(i)));
		if (slot != NULL && slot->IsActive() == 0)
			return slot;
	}
	return NULL;
}

/* 0x811D629E */
__attribute__((noinline)) MusicCorePlayerBase *
MusicCoreEngine::FindBusySlot(int8_t slotType)
{
	MusicCoreSlotPool *pool = NULL;
	int count = 0;
	if (slotType > 0) {
		if (slotType <= 1) {
			pool = m_type1Pool;
			count = 1;
		} else {
			if (slotType > 2)
				return NULL;
			pool = m_type2Pool;
			count = 2;
		}
	} else {
		if (slotType < 0)
			return NULL;
		pool = m_type0Pool;
		count = 8;
	}
	if (pool == NULL)
		return NULL;
	for (int i = 0; i < count; ++i) {
		MusicCorePlayerBase *slot = static_cast<MusicCorePlayerBase *>(
			pool->GetActiveSlot(static_cast<uint8_t>(i)));
		if (slot != NULL && slot->GetActiveFlag() == 1)
			return slot;
	}
	return NULL;
}

/* 0x811D6AE4 */
__attribute__((noinline)) MusicCorePlayerBase *
MusicCoreEngine::GetSlotByCategory(int8_t slotType, uint8_t index, uint8_t requireActive)
{
	MusicCoreSlotPool *pool = NULL;
	if (slotType > 0) {
		if (slotType <= 1) {
			pool = m_type1Pool;
		} else {
			if (slotType > 2)
				return NULL;
			pool = m_type2Pool;
		}
	} else {
		if (slotType < 0)
			return NULL;
		pool = m_type0Pool;
	}
	if (pool == NULL)
		return NULL;
	MusicCorePlayerBase *slot = static_cast<MusicCorePlayerBase *>(
		pool->GetActiveSlot(index));
	if (slot != NULL && requireActive == 1 && slot->IsActive() == 0)
		return NULL;
	return slot;
}

/* 0x811D6306 */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdOpenSlot(const MusicCoreMsgItem *item,
				   MusicCoreCmdReply *outReply, uint8_t *ioFlags)
{
	if (item->cmdCode != 0x810Bu || item->reqBuf == NULL || item->resBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	int8_t slotType = static_cast<int8_t>(item->cmdChannel);
	MusicCorePlayerBase *slot = NULL;
	if (slotType == 2) {
		if (FindBusySlot(2) != NULL)
			return MUSICCORE_ERR_NO_MEM;
		slot = FindInactiveSlot(2);
	} else {
		slot = FindInactiveSlot(slotType);
	}
	if (slot == NULL)
		return MUSICCORE_ERR_NO_MEM;

	int ret = slot->OpenSlot(
		static_cast<const MusicCoreOpenSlotReq *>(item->reqBuf), ioFlags);
	if (ret == 0) {
		uint8_t sid = slot->m_slotId;
		outReply->flags = sid;
		if (slot->m_type > 0) {
			if (slot->m_type <= 1)
				m_appSlotId = sid;
			else if (slot->m_type <= 2)
				m_exSlotId = sid;
		}
	}
	return ret;
}

/* 0x811D63B0 */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdCloseSlot(const MusicCoreMsgItem *item, uint8_t *ioFlags)
{
	if (item->cmdCode != 0x810Cu || item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	uint8_t sid = item->cmdChannel;
	MusicCorePlayerBase *slot = GetPlayerSlot(sid, 1);
	int ret;
	if (slot != NULL) {
		ret = slot->CloseSlot(ioFlags);
	} else {
		ret = (GetPlayerSlot(sid, 0) != NULL) ? 0 : MUSICCORE_ERR_PARAM;
	}
	if (ret == 0) {
		if (sid == m_appSlotId)
			m_appSlotId = 0xFFu;
		if (sid == m_bgmSlotId)
			m_bgmSlotId = 0xFFu;
		if (sid == m_exSlotId)
			m_exSlotId = 0xFFu;
	}
	return ret;
}

/* 0x811D6B4C */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdSuspendAll(const MusicCoreMsgItem *item, uint8_t *ioFlags)
{
	if (item->cmdCode != 0x8107u || item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	const MusicCoreSuspendCmdReq *req =
		static_cast<const MusicCoreSuspendCmdReq *>(item->reqBuf);
	if (static_cast<int8_t>(m_flagsA) != 4) {
		if (req->suspendFlag == 1) {
			m_muteFlag = 1;
			m_exclusiveActive++;
		}
		return 0;
	}

	m_flagsA = 0;
	MusicCoreDbTag dbTag;
	dbTag.handleId = item->cmdHandleId;
	dbTag.tagWord = static_cast<uint32_t>(item->cmdChannel) |
			(static_cast<uint32_t>(item->cmdFlags) << 8) |
			(static_cast<uint32_t>(item->cmdCode) << 16);
	int ret = m_dbMgr.PostCmdPause(0, dbTag, 0);
	if (ret != 0) {
		m_flagsA = 4;
		return ret;
	}
	if (req->suspendFlag == 1) {
		m_muteFlag = 1;
		m_exclusiveActive++;
		for (int i = 0; i < 8; ++i) {
			MusicCorePlayerBase *s = GetSlotByCategory(0, static_cast<uint8_t>(i), 1);
			if (s != NULL)
				s->DisableB(ioFlags);
		}
		for (int j = 0; j < 1; ++j) {
			MusicCorePlayerBase *s = GetSlotByCategory(1, static_cast<uint8_t>(j), 1);
			if (s != NULL)
				s->DisableB(ioFlags);
		}
		if (m_curSlot == NULL)
			m_flagsA = 1;
	}
	return 0;
}

/* 0x811D6C7C */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdSetPlaylist(const MusicCoreMsgItem *item)
{
	if (item->cmdCode != 0x8109u || item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	const MusicCorePlaylistCmdReq *req =
		static_cast<const MusicCorePlaylistCmdReq *>(item->reqBuf);
	int8_t prevState = static_cast<int8_t>(m_flagsA);
	if (prevState == 4 || prevState == 2)
		return static_cast<int>(0x8FFF0007u);
	if (req->trackIds == NULL || req->trackCount == 0 || req->startIndex == -1)
		return MUSICCORE_ERR_PARAM;

	m_flagsA = 2;
	MusicCoreDbTag dbTag;
	dbTag.handleId = item->cmdHandleId;
	dbTag.tagWord = static_cast<uint32_t>(item->cmdChannel) |
			(static_cast<uint32_t>(item->cmdFlags) << 8) |
			(static_cast<uint32_t>(item->cmdCode) << 16);
	int ret = m_dbMgr.PostCmdSetPlaylist(req->trackIds, req->trackCount,
					     req->startIndex, dbTag, 0);
	if (ret != 0)
		m_flagsA = static_cast<uint8_t>(prevState);
	return ret;
}

/* 0x811D6D0E */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdSelectSlot(const MusicCoreMsgItem *item, uint8_t *ioFlags)
{
	if (item->cmdCode != 0x810Au || item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	MusicCorePlayerBase *prevSlot = GetPlayerSlot(m_bgmSlotId, 1);
	uint8_t newSid = item->cmdChannel;
	if (newSid == 0xFFu) {
		if (m_bgmSlotId != 0xFFu) {
			bool wasPlayable = false;
			if (prevSlot != NULL) {
				wasPlayable = prevSlot->IsPlayable();
				prevSlot->SetSessionMode(0);
			}
			m_bgmSlotId = 0xFFu;
			if (wasPlayable)
				*ioFlags |= 4u;
		}
		return 0;
	}

	MusicCorePlayerBase *newSlot = GetPlayerSlot(newSid, 1);
	if (newSlot == NULL)
		return MUSICCORE_ERR_PARAM;

	MusicCoreSlotPriorityInfo pinfo = newSlot->GetPriorityInfo();
	if (pinfo.active != 1)
		return static_cast<int>(0x8FFF0007u);

	if (newSid != m_bgmSlotId) {
		bool prevPlayable = false;
		if (prevSlot != NULL) {
			prevPlayable = prevSlot->IsPlayable();
			if (newSlot->GetPriority() == prevSlot->GetPriority())
				newSlot->SetSessionMode(prevSlot->GetSessionMode());
			prevSlot->SetSessionMode(0);
		}
		m_bgmSlotId = newSid;
		if (newSlot->IsPlayable() != prevPlayable)
			*ioFlags |= 4u;
	}
	return 0;
}

/* 0x811D6E6C */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdDbState(const MusicCoreMsgItem *item, uint8_t *ioFlags)
{
	if (item->cmdCode != 0x8400u || item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	const MusicCoreDbStateCmdReq *req =
		static_cast<const MusicCoreDbStateCmdReq *>(item->reqBuf);
	uint16_t sub = req->subCode;
	if (sub <= 0x2103u) {
		if (sub > 0x2102u)
			return 0;
		return MUSICCORE_ERR_PARAM;
	}
	if (sub <= 0x2104u) {
		*ioFlags |= 0xA0u;
		return 0;
	}
	if (sub > 0x2105u)
		return MUSICCORE_ERR_PARAM;

	uint8_t fl = *ioFlags;
	if (req->stateFlag == 1)
		fl |= 0x20u;
	*ioFlags = static_cast<uint8_t>(fl & 0x7Fu);
	return 0;
}

/* 0x811D6F1C */
__attribute__((noinline)) MusicCorePlayerBase *
MusicCoreEngine::SelectTopPrioritySlot(int minPriority)
{
	int appPrio = -1, appCap = -1;
	bool appCanStart = false;
	MusicCorePlayerBase *appSlot = GetPlayerSlot(m_appSlotId, 1);
	if (appSlot != NULL) {
		appCanStart = appSlot->CanStartSession();
		appPrio = appSlot->GetPriority();
		appCap = appSlot->GetMaxCap();
	}

	int bgmPrio = -1, bgmCap = -1;
	bool bgmCanStart = false;
	MusicCorePlayerBase *bgmSlot = GetPlayerSlot(m_bgmSlotId, 1);
	if (bgmSlot != NULL) {
		bgmCanStart = bgmSlot->CanStartSession();
		bgmPrio = bgmSlot->GetPriority();
		bgmCap = bgmSlot->GetMaxCap();
	}

	bool exCanStart = false;
	MusicCorePlayerBase *exSlot = GetPlayerSlot(m_exSlotId, 1);
	if (exSlot != NULL) {
		exCanStart = exSlot->CanStartSession();
		(void)exSlot->GetPriority();
	}

	MusicCorePlayerBase *ordered[3] = { NULL, NULL, NULL };
	int idx = 0;
	if (exCanStart)
		ordered[idx++] = exSlot;

	bool appFirst = (appPrio > bgmPrio) || (appPrio == bgmPrio && appCap >= bgmCap);
	if (appFirst) {
		if (appCanStart)
			ordered[idx++] = appSlot;
		if (bgmCanStart)
			ordered[idx++] = bgmSlot;
	} else {
		if (bgmCanStart)
			ordered[idx++] = bgmSlot;
		if (appCanStart)
			ordered[idx++] = appSlot;
	}

	if (minPriority == -1)
		return ordered[0];

	for (int i = 0; i < 3; ++i) {
		if (ordered[i] == NULL)
			break;
		if (ordered[i]->GetPriority() >= minPriority)
			return ordered[i];
	}
	return NULL;
}

/* 0x811D70D6 */
__attribute__((noinline)) int
MusicCoreEngine::HandleCmdBgmPriority(const MusicCoreMsgItem *item, uint8_t *ioFlags)
{
	if (item->cmdCode != 0x8800u || item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;

	const MusicCoreBgmPrioCmdReq *req =
		static_cast<const MusicCoreBgmPrioCmdReq *>(item->reqBuf);
	if (req->enableFlag != 1) {
		m_audioState = -1;
		if (m_curSlot != NULL) {
			bool prevPlayable = m_curSlot->IsPlayable();
			m_curSlot->SetSessionMode(0);
			if (m_curSlot->IsPlayable() != prevPlayable)
				*ioFlags |= 4u;
		}
		if (req->priority == -1)
			return 0;
		MusicCorePlayerBase *top = SelectTopPrioritySlot(req->priority);
		if (top == NULL)
			return 0;
		if (m_curSlot != top) {
			bool prevPlayable = top->IsPlayable();
			top->SetSessionMode(0);
			if (top->IsPlayable() != prevPlayable)
				*ioFlags |= 4u;
		}
		int prio = top->GetPriority();
		if (prio == 0x7FFFFFFF) {
			const MusicCoreExclusivePlayer *ex =
				static_cast<const MusicCoreExclusivePlayer *>(top);
			m_audioOutput.SetBgmPriorityExclusive(
				0x7FFFFFFF,
				reinterpret_cast<const MusicCoreExclusiveAudioParam *>(ex->m_ownerInfo),
				0);
		} else {
			m_audioOutput.SetBgmPriority(prio, 0);
		}
		return 0;
	}

	m_audioState = req->priority;
	MusicCorePlayerBase *top = SelectTopPrioritySlot(req->priority);
	if (top != NULL) {
		int prio = top->GetPriority();
		if (prio == req->priority) {
			if (m_curSlot != NULL && top != m_curSlot) {
				bool prevPlayable = m_curSlot->IsPlayable();
				m_curSlot->SetSessionMode(0);
				if (m_curSlot->IsPlayable() != prevPlayable)
					*ioFlags |= 4u;
			}
			bool prevPlayable = top->IsPlayable();
			top->SetSessionMode(1);
			if (top->IsPlayable() != prevPlayable)
				*ioFlags |= 4u;
			return 0;
		}
		if (prio == 0x7FFFFFFF) {
			const MusicCoreExclusivePlayer *ex =
				static_cast<const MusicCoreExclusivePlayer *>(top);
			m_audioOutput.SetBgmPriorityExclusive(
				0x7FFFFFFF,
				reinterpret_cast<const MusicCoreExclusiveAudioParam *>(ex->m_ownerInfo),
				0);
		} else {
			m_audioOutput.SetBgmPriority(prio, 0);
		}
		return 0;
	}

	if (m_shellSuspended == 1 && req->priority == 128) {
		MusicCorePlayerBase *appSlot = GetPlayerSlot(m_appSlotId, 1);
		if (appSlot != NULL) {
			bool prevPlayable = appSlot->IsPlayable();
			appSlot->SetSessionMode(1);
			if (appSlot->IsPlayable() != prevPlayable)
				*ioFlags |= 4u;
		}
		return 0;
	}

	MusicCorePlayerBase *anyTop = SelectTopPrioritySlot(-1);
	if (anyTop != NULL) {
		int prio = anyTop->GetPriority();
		if (prio == 0x7FFFFFFF) {
			const MusicCoreExclusivePlayer *ex =
				static_cast<const MusicCoreExclusivePlayer *>(anyTop);
			m_audioOutput.SetBgmPriorityExclusive(
				0x7FFFFFFF,
				reinterpret_cast<const MusicCoreExclusiveAudioParam *>(ex->m_ownerInfo),
				0);
		} else {
			m_audioOutput.SetBgmPriority(prio, 0);
		}
		return 0;
	}
	m_audioOutput.SetBgmPriority(-1, 0);
	return 0;
}

/* 0x811D732E */
__attribute__((noinline)) int MusicCoreEngine::HasActiveMetaReady()
{
	for (int i = 0; i < 1; ++i) {
		MusicCorePlayerBase *s = GetSlotByCategory(1, static_cast<uint8_t>(i), 1);
		if (s != NULL && s->IsMetaReady() == 1)
			return 1;
	}
	for (int j = 0; j < 8; ++j) {
		MusicCorePlayerBase *s = GetSlotByCategory(0, static_cast<uint8_t>(j), 1);
		if (s != NULL && s->IsMetaReady() == 1)
			return 1;
	}
	for (int k = 0; k < 2; ++k) {
		MusicCorePlayerBase *s = GetSlotByCategory(2, static_cast<uint8_t>(k), 1);
		if (s != NULL && s->IsMetaReady() == 1)
			return 1;
	}
	return 0;
}

/* 0x811D73B0 */
__attribute__((noinline)) int MusicCoreEngine::ApplyBgmPriority()
{
	MusicCorePlayerBase *top = SelectTopPrioritySlot(-1);
	if (top != NULL) {
		int prio = top->GetPriority();
		int effPrio = (m_shellSuspended == 1 && prio != 0x7FFFFFFF)
				      ? 128 : prio;
		if (m_audioState != -1 && m_audioState >= effPrio) {
			top->SetSessionMode(1);
			if (m_curSlot != NULL && m_curSlot != top)
				m_curSlot->SetSessionMode(0);
		}
		if (top->GetPriority() == 0x7FFFFFFF) {
			const MusicCoreExclusivePlayer *ex =
				static_cast<const MusicCoreExclusivePlayer *>(top);
			m_audioOutput.SetBgmPriorityExclusive(
				effPrio,
				reinterpret_cast<const MusicCoreExclusiveAudioParam *>(ex->m_ownerInfo),
				0);
		} else {
			m_audioOutput.SetBgmPriority(effPrio, 0);
		}
	} else if (m_shellSuspended == 1) {
		m_audioOutput.SetBgmPriority(128, 0);
	} else {
		m_audioOutput.SetBgmPriority(-1, 0);
	}
	return 0;
}

/* 0x811D7466 */
__attribute__((noinline)) int
MusicCoreEngine::SwitchActiveSlot(uint8_t *ioFlags, int argA, int argB, uint8_t argC)
{
	(void)argA;
	(void)argB;
	(void)argC;
	MusicCorePlayerBase *appSlot = GetPlayerSlot(m_appSlotId, 1);
	if (appSlot != NULL)
		(void)appSlot->IsPlayable();
	MusicCorePlayerBase *bgmSlot = GetPlayerSlot(m_bgmSlotId, 1);
	if (bgmSlot != NULL)
		(void)bgmSlot->IsPlayable();
	MusicCorePlayerBase *exSlot = GetPlayerSlot(m_exSlotId, 1);
	if (exSlot != NULL)
		(void)exSlot->IsPlayable();

	uint8_t curSid = (m_curSlot != NULL) ? m_curSlot->m_slotId : 0xFFu;
	if (m_curSlotActive == 1)
		return 0;

	MusicCorePlayerBase *target = GetPlayerSlot(m_exSlotId, 1);
	if (target == NULL || !target->IsPlayable()) {
		target = GetPlayerSlot(m_appSlotId, 1);
		if (target == NULL || !target->IsPlayable()) {
			target = GetPlayerSlot(m_bgmSlotId, 1);
			if (target == NULL || !target->IsPlayable())
				target = NULL;
		}
	}

	uint8_t targetSid = 0xFFu;
	if (target != NULL) {
		targetSid = target->m_slotId;
		if (curSid == targetSid || targetSid == 0xEFu)
			return 0;
	}

	int ret = 0;
	if (m_curSlot != NULL) {
		ret = musicCorePlayerStopSession(m_curSlot, ioFlags);
		if (ret == 0) {
			*ioFlags &= static_cast<uint8_t>(~0x10u);
			m_curSlotActive = 1;
			m_activeType = m_curSlot->m_slotId;
			m_activeFlag = 0;
		}
	} else {
		m_curSlot = GetPlayerSlot(targetSid, 1);
		if (m_curSlot != NULL) {
			ret = musicCorePlayerStartSession(m_curSlot, &m_audioOutput, ioFlags);
			if (ret == 0) {
				*ioFlags &= static_cast<uint8_t>(~0x10u);
				m_activeType = m_curSlot->m_slotId;
				m_activeFlag = 0;
			}
		}
	}
	return ret;
}

/* 0x811D762A */
__attribute__((noinline)) int
MusicCoreEngine::HandleEngineCmd(const MusicCoreMsgItem *item,
				 MusicCoreCmdReply *outReply, uint8_t *ioFlags)
{
	uint16_t cmd = item->cmdCode;
	if (cmd <= 0x87FFu) {
		if (cmd > 0x810Du) {
			if (cmd == 0x8400u)
				return HandleCmdDbState(item, ioFlags);
			return MUSICCORE_ERR_PARAM;
		}
		if (cmd <= 0x8100u)
			return MUSICCORE_ERR_PARAM;

		const MusicCoreCbArgCmdReq *cbReq =
			static_cast<const MusicCoreCbArgCmdReq *>(item->reqBuf);
		switch (cmd) {
		case 0x8101u:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			m_imposeCb = reinterpret_cast<void *>(static_cast<uintptr_t>(cbReq->primaryVal));
			return 0;
		case 0x8102u:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			NotifySystemState(1);
			return 0;
		case 0x8103u:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			m_statusCb = reinterpret_cast<void *>(static_cast<uintptr_t>(cbReq->primaryVal));
			return 0;
		case 0x8104u:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			m_volumeCb = reinterpret_cast<void *>(static_cast<uintptr_t>(cbReq->primaryVal));
			return 0;
		case 0x8105u:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			m_posCb = reinterpret_cast<void *>(static_cast<uintptr_t>(cbReq->primaryVal));
			m_posIntervalUs = cbReq->secondaryVal;
			return 0;
		case 0x8106u:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			m_metaCb = reinterpret_cast<void *>(static_cast<uintptr_t>(cbReq->primaryVal));
			return 0;
		case 0x8107u:
			return HandleCmdSuspendAll(item, ioFlags);
		case 0x8108u: {
			if (item->reqBuf == NULL)
				return MUSICCORE_ERR_PARAM;
			int8_t st = static_cast<int8_t>(m_flagsA);
			if (st == 2)
				return static_cast<int>(0x8FFF0007u);
			if (st == 4)
				return 0;
			MusicCoreDbTag dbTag;
			dbTag.handleId = item->cmdHandleId;
			dbTag.tagWord = static_cast<uint32_t>(item->cmdChannel) |
					(static_cast<uint32_t>(item->cmdFlags) << 8) |
					(static_cast<uint32_t>(item->cmdCode) << 16);
			return m_dbMgr.PostCmdResume(0, dbTag, 0);
		}
		case 0x8109u:
			return HandleCmdSetPlaylist(item);
		case 0x810Au:
			return HandleCmdSelectSlot(item, ioFlags);
		case 0x810Bu:
			return HandleCmdOpenSlot(item, outReply, ioFlags);
		case 0x810Cu:
			return HandleCmdCloseSlot(item, ioFlags);
		case 0x810Du:
			if (cbReq == NULL)
				return MUSICCORE_ERR_PARAM;
			m_idleTracker.callback = reinterpret_cast<MusicCoreIdleTracker::Callback>(
				static_cast<uintptr_t>(cbReq->primaryVal));
			m_idleTracker.status = -1;
			m_idleTracker.idleSince = 0;
			return 0;
		default:
			return MUSICCORE_ERR_PARAM;
		}
	}
	if (cmd <= 0x8800u)
		return HandleCmdBgmPriority(item, ioFlags);
	if (cmd > 0x8801u)
		return MUSICCORE_ERR_PARAM;
	if (item->reqBuf == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCoreNotify6CmdReq *notifyReq =
		static_cast<const MusicCoreNotify6CmdReq *>(item->reqBuf);
	uint32_t tagHi = static_cast<uint32_t>(item->cmdChannel) |
			 (static_cast<uint32_t>(item->cmdFlags) << 8) |
			 (static_cast<uint32_t>(item->cmdCode) << 16);
	m_stateMgr.PostCmdNotify6(notifyReq->flagA, notifyReq->flagB, 0, item->cmdHandleId, tagHi, 1);
	return 0;
}

/* 0x811D7922 */
__attribute__((noinline)) int
MusicCoreEngine::SendDeferredInternal(const MusicCoreMsgItem *item)
{
	if (m_threadId == -1)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreMsgQueue *queue = m_storedQueue;
	if (queue == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (item == NULL)
		return MUSICCORE_ERR_PARAM;

	MusicCoreMsgItem *dst = NULL;
	SceUInt timeout = 0;
	int ret = queue->AllocItem(&dst, &timeout);
	if (ret != 0)
		return ret;
	if (dst == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (item->reqCapacity > dst->reqCapacity)
		return MUSICCORE_ERR_NO_MEM;

	dst->cmdHandleId = item->cmdHandleId;
	dst->cmdChannel = item->cmdChannel;
	dst->cmdFlags = item->cmdFlags;
	dst->cmdCode = item->cmdCode;
	dst->reqSize = item->reqSize;
	sce_paf_memset(dst->reqBuf, 0, dst->reqCapacity);
	sce_paf_memcpy(dst->reqBuf, item->reqBuf, dst->reqSize);
	dst->resSize = 8;
	sce_paf_memset(dst->resBuf, 0, dst->resCapacity);
	return queue->EnqueueAndWait(dst, 0, &timeout);
}

/* 0x811D7B80 */
__attribute__((noinline)) bool
MusicCoreEngine::IsCmdBlockedByPending(const MusicCoreMsgItem *item)
{
	if (item == NULL || m_activeType == 0xFFu)
		return false;
	uint16_t cmd = item->cmdCode;
	if ((cmd & 0x0400u) != 0)
		return item->cmdChannel != m_activeType;
	if ((cmd & 0x0200u) == 0 && (cmd & 0x0800u) == 0 && (cmd & 0x8000u) == 0)
		return item->cmdChannel == m_activeType;
	return false;
}

/* 0x811D8C98 */
__attribute__((noinline)) int
MusicCoreEngine::SaveSlotSnapshot(const MusicCoreSlotSnapshot *snap)
{
	int idx = musicCoreSlotIndex(snap->slotId);
	int cat = musicCoreSlotCategory(snap->slotId);
	MusicCoreSlotSnapshot *dst = NULL;
	if (cat > 0) {
		if (cat <= 1) {
			if (idx <= 0)
				dst = &m_snapshots[idx];
		} else if (cat <= 2 && idx < 2) {
			dst = &m_snapshots[9 + idx];
		}
	} else if (cat >= 0 && idx < 8) {
		dst = &m_snapshots[1 + idx];
	}
	if (dst == NULL)
		return MUSICCORE_ERR_PARAM;
	*dst = *snap;
	dst->errorCode = 0;
	dst->secondaryError = 0;
	return 0;
}

/* 0x811D8D2E */
__attribute__((noinline)) int
MusicCoreEngine::DidSlotTrackChange(const MusicCoreSlotSnapshot *snap)
{
	int idx = musicCoreSlotIndex(snap->slotId);
	int cat = musicCoreSlotCategory(snap->slotId);
	const MusicCoreSlotSnapshot *prev = NULL;
	if (cat > 0) {
		if (cat <= 1) {
			if (idx > 0)
				return 0;
			prev = &m_snapshots[idx];
		} else {
			if (cat > 2 || idx >= 2)
				return 0;
			prev = &m_snapshots[9 + idx];
		}
	} else {
		if (cat < 0 || idx >= 8)
			return 0;
		prev = &m_snapshots[1 + idx];
	}
	if (prev != NULL && snap->trackId != prev->trackId)
		return 1;
	return 0;
}

/* 0x811D8D9E */
__attribute__((noinline)) int
MusicCoreEngine::DidSlotSnapshotChange(const MusicCoreSlotSnapshot *snap)
{
	int idx = musicCoreSlotIndex(snap->slotId);
	int cat = musicCoreSlotCategory(snap->slotId);
	const MusicCoreSlotSnapshot *prev = NULL;
	if (cat > 0) {
		if (cat <= 1) {
			if (idx > 0)
				return 0;
			prev = &m_snapshots[idx];
		} else {
			if (cat > 2 || idx >= 2)
				return 0;
			prev = &m_snapshots[9 + idx];
		}
	} else {
		if (cat < 0 || idx >= 8)
			return 0;
		prev = &m_snapshots[1 + idx];
	}
	if (prev == NULL)
		return 0;
	if (snap->preemptedState != prev->preemptedState ||
	    snap->preemptedBy != prev->preemptedBy ||
	    snap->bgmPriority != prev->bgmPriority ||
	    snap->extraFlag != prev->extraFlag ||
	    snap->playStatus != prev->playStatus ||
	    snap->errorCode != prev->errorCode ||
	    snap->mediaFlags != prev->mediaFlags ||
	    snap->playbackMode != prev->playbackMode ||
	    snap->trackId != prev->trackId ||
	    snap->durationUs != prev->durationUs ||
	    snap->positionUs != prev->positionUs ||
	    snap->secondaryError != prev->secondaryError) {
		return 1;
	}
	for (int i = 0; i < 18; ++i) {
		if (snap->fields[i] != prev->fields[i])
			return 1;
	}
	return 0;
}

/* 0x811D8FBA */
__attribute__((noinline)) int
MusicCoreEngine::OnSlotStatusUpdate(MusicCoreSlotSnapshot snap,
				    MusicCoreEngine *engine, uint8_t forceNotify)
{
	if (engine == NULL)
		return MUSICCORE_ERR_PARAM;

	int ret = 0;
	uint8_t preemptedBy = 0xFFu;
	int bgmPrio = 0;
	snap.preemptedState = static_cast<int8_t>(
		engine->GetSlotPriorityInfo(snap.slotId, &preemptedBy, &bgmPrio));
	snap.preemptedBy = static_cast<int8_t>(preemptedBy);
	snap.bgmPriority = bgmPrio;
	snap.errorCode = engine->MapError(snap.errorCode);
	snap.secondaryError = engine->MapError(snap.secondaryError);

	MusicCorePlayerBase *slot = engine->GetPlayerSlot(snap.slotId, 1);
	snap.extraFlag = (slot != NULL) ? slot->GetExtraFlag() : 1;

	typedef int (*StatusCbFn)(MusicCoreSlotSnapshot);
	StatusCbFn statusCb = reinterpret_cast<StatusCbFn>(engine->m_statusCb);
	if (statusCb == NULL) {
		if (slot != NULL && slot->m_customLimit == 0)
			slot->m_customLimit = -1;
		return 0;
	}

	int changed = (forceNotify == 1) ? 1 : engine->DidSlotSnapshotChange(&snap);
	int trackChanged = engine->DidSlotTrackChange(&snap);
	ret = engine->SaveSlotSnapshot(&snap);
	if (ret != 0)
		changed = 0;

	int secErr = snap.secondaryError;
	snap.secondaryError = 0;
	if (changed == 1) {
		bool needSecond = false;
		if (snap.pendingEvent != 0) {
			if (snap.errorCode == 0 && secErr != 0) {
				snap.errorCode = secErr;
				needSecond = true;
			} else if (snap.errorCode != 0) {
				needSecond = true;
			}
			ret = statusCb(snap);
			if (needSecond)
				snap.pendingEvent = 0;
		}
		if (snap.pendingEvent == 0) {
			if (secErr != 0)
				snap.errorCode = secErr;
			ret = statusCb(snap);
		}
		if (trackChanged == 1)
			ret = musicCoreNotifyVolumePos(slot);
		if (slot != NULL && slot->m_customLimit == 0)
			slot->m_customLimit = -1;
	}
	return ret;
}

/* 0x811D92D2 */
int MusicCoreEngine::OnPlayerState(const void *pkt, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL)
		return MUSICCORE_ERR_PARAM;

	typedef int (*PosCallback)(MusicCorePosCbPayload);
	PosCallback callback = reinterpret_cast<PosCallback>(self->m_posCb);
	if (callback == NULL)
		return 0;

	const MusicCoreVolumeEventPacket &event = *static_cast<const MusicCoreVolumeEventPacket *>(pkt);
	MusicCorePosCbPayload payload = {};
	payload.slotId = event.slotId;
	payload.channel = event.playerType;
	payload.position = event.volume;
	payload.trackId = event.positionUs;
	return callback(payload);
}

/* 0x811D9344 */
void MusicCoreEngine::OnPlayerError(int kind, const void *metaBuf,
				    const MusicCoreSlotQueryHeader *hdr,
				    int errCode, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL || metaBuf == NULL || hdr == NULL)
		return;

	MusicCoreMetaCbPayload metaPayload;
	sce_paf_memcpy(metaPayload.raw, metaBuf, sizeof(metaPayload.raw));

	MusicCoreRawStatusPayload statusPayload;
	sce_paf_memcpy(statusPayload.raw, hdr, sizeof(statusPayload.raw));

	uint8_t preemptedBy = 0xFFu;
	int bgmPrio = 0;
	self->GetSlotPriorityInfo(statusPayload.raw[0], &preemptedBy, &bgmPrio);
	statusPayload.raw[2] = preemptedBy;
	*reinterpret_cast<int *>(statusPayload.raw + 4) = bgmPrio;

	MusicCorePlayerBase *slot = self->GetPlayerSlot(statusPayload.raw[0], 0);
	if (slot != NULL)
		statusPayload.raw[8] = slot->GetExtraFlag();

	if (errCode != 0) {
		int mapped = self->MapError(errCode);
		*reinterpret_cast<int *>(statusPayload.raw + 0x18) = mapped;
	}

	int (*metaCb)(int, MusicCoreMetaCbPayload, MusicCoreRawStatusPayload) =
		reinterpret_cast<int (*)(int, MusicCoreMetaCbPayload, MusicCoreRawStatusPayload)>(
			self->m_metaCb);
	if (metaCb != NULL)
		metaCb(kind, metaPayload, statusPayload);
}

/* 0x811DC366 */
int MusicCoreEngine::OnPlayerVolume(const void *pkt, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (self == NULL)
		return MUSICCORE_ERR_PARAM;

	typedef int (*VolumeCallback)(MusicCoreVolCbPayload);
	VolumeCallback callback = reinterpret_cast<VolumeCallback>(self->m_volumeCb);
	if (callback == NULL)
		return 0;

	const MusicCorePauseNotifyPacket &event = *static_cast<const MusicCorePauseNotifyPacket *>(pkt);
	MusicCoreVolCbPayload payload = {};
	payload.slotId = event.slotId;
	payload.channel = event.playerType;
	payload.volume = event.arg;
	return callback(payload);
}

/* 0x811DC3C4 */
void MusicCoreEngine::OnShellSuspendEvent(int eventId, const void *, SceSize, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (eventId != 2 || self == NULL)
		return;

	MusicCorePlayerBase *app = self->GetSlotByCategory(1, 0, 1);
	if (app != NULL)
		app->SetPowerTickFlag(1);
	self->m_shellSuspended = 1;

	MusicCorePlayerBase *active = self->GetPlayerSlot(0xEFu, 1);
	if (active == NULL || active->m_type != 2)
		self->m_audioOutput.SetBgmPriority(128, 0);
}

/* 0x811DC420 */
void MusicCoreEngine::OnShellResumeEvent(int eventId, const void *, SceSize, void *userArg)
{
	MusicCoreEngine *self = static_cast<MusicCoreEngine *>(userArg);
	if (eventId != 3 || self == NULL)
		return;

	MusicCorePlayerBase *app = self->GetSlotByCategory(1, 0, 1);
	if (app != NULL)
		app->SetPowerTickFlag(0);
	self->m_shellSuspended = 0;

	MusicCorePlayerBase *active = self->GetPlayerSlot(0xEFu, 1);
	if (active == NULL || (active->m_type != 2 && active->m_type != 1)) {
		MusicCorePlayerBase *appSlot = self->GetPlayerSlot(self->m_appSlotId, 1);
		if (appSlot != NULL)
			appSlot->SetSessionMode(0);
		self->m_audioOutput.SetBgmPriority(-1, 0);
	}
}

/* 0x811D6636 */
__attribute__((noinline)) void MusicCoreIdleTracker::UpdateStatus(int8_t nextStatus, uint64_t now)
{
	if (nextStatus != -1 && status == nextStatus)
		return;
	if (status >= 0 && status <= 2 && nextStatus == 3) {
		if (callback != NULL)
			callback(0, musicCoreGetGlobalTrackTag(), 0);
		idleSince = 0;
	} else if (status == 3 && nextStatus == 0) {
		idleSince = now == 0 ? 1 : now;
	}
	status = nextStatus;
}

/* 0x811D7BF6 */
__attribute__((noinline)) void MusicCoreIdleTracker::CheckTimeout(uint64_t now)
{
	if (idleSince == 0 || status < 0 || status > 2 || now <= idleSince)
		return;
	if (now - idleSince >= 1000000u) {
		if (callback != NULL)
			callback(0, musicCoreGetGlobalTrackTag(), 1);
		idleSince = 0;
	}
}

/* 0x811D7C68 */
int MusicCoreEngine::NotifyAllSlots()
{
	MusicCorePlayerBase *active = GetPlayerSlot(0xEFu, 1);
	MusicCorePlayerBase *exclusive = GetPlayerSlot(m_exSlotId, 1);
	MusicCorePlayerBase *bgm = GetPlayerSlot(m_bgmSlotId, 1);
	MusicCorePlayerBase *app = GetPlayerSlot(m_appSlotId, 1);
	if (exclusive != NULL)
		musicCoreNotifyStatusNow(exclusive);
	if (bgm != NULL)
		musicCoreNotifyStatusNow(bgm);
	if (app != NULL) {
		musicCoreNotifyStatusNow(app);
		m_idleTracker.CheckTimeout(sceKernelGetProcessTimeWide());
	}
	if (active != NULL) {
		int ret = musicCoreNotifyVolumePos(active);
		if (ret != 0)
			return ret;
		active->OnTickActive();
	}
	if (app != NULL)
		app->OnTickIdle();
	NotifySystemState(0);
	return 0;
}

/* 0x811D6448 */
__attribute__((noinline)) int MusicCoreEngine::HasSystemStateChanged(const MusicCoreSystemStateReport *report)
{
	if (m_systemState.activePlayerType != report->activePlayerType ||
	    m_systemState.playbackState != report->playbackState ||
	    m_systemState.bgmPriority != report->bgmPriority ||
	    m_systemState.engineState != report->engineState)
		return 1;
	const MusicCoreSlotPriorityInfo *const savedSlots[] = {
		&m_systemState.exclusive, &m_systemState.app, &m_systemState.bgm
	};
	const MusicCoreSlotPriorityInfo *const reportSlots[] = {
		&report->exclusive, &report->app, &report->bgm
	};
	for (unsigned int index = 0; index < 3; ++index) {
		const MusicCoreSlotPriorityInfo &saved = *savedSlots[index];
		const MusicCoreSlotPriorityInfo &next = *reportSlots[index];
		if (saved.slotType != next.slotType || saved.slotId != next.slotId ||
		    saved.hasActiveSession != next.hasActiveSession || saved.valid != next.valid ||
		    saved.active != next.active || saved.enabledA != next.enabledA ||
		    saved.enabledB != next.enabledB || saved.sessionMode != next.sessionMode ||
		    saved.priority != next.priority || saved.maxCap != next.maxCap ||
		    saved.audioPaused != next.audioPaused || saved.hasMedia != next.hasMedia ||
		    saved.hasCustomLimit != next.hasCustomLimit)
			return 1;
	}
	return 0;
}

/* 0x811D66B0 */
__attribute__((noinline)) void MusicCoreEngine::NotifySystemState(uint8_t force)
{
	MusicCoreSystemStateReport report;
	sce_paf_memset(&report, 0, sizeof(report));
	report.activeSlotId = m_curSlot == NULL ? 0xFFu : m_curSlot->m_slotId;
	report.activePlayerType = m_curSlot == NULL ? 0x0F : m_curSlot->m_type;
	report.bgmSlotId = 0xFFu;

	const uint8_t ids[] = {m_exSlotId, m_appSlotId, m_bgmSlotId};
	MusicCoreSlotPriorityInfo *const slots[] = {&report.exclusive, &report.app, &report.bgm};
	for (unsigned int index = 0; index < sizeof(ids); ++index) {
		MusicCoreSlotPriorityInfo &info = *slots[index];
		MusicCorePlayerBase *player = GetPlayerSlot(ids[index], 1);
		if (player == NULL) {
			info.slotId = -1;
			info.priority = -1;
			info.maxCap = -1;
			continue;
		}
		info = player->GetPriorityInfo();
		info.reserved = 0;
		uint8_t preemptedBy = 0xFFu;
		info.slotType = GetSlotPriorityInfo(ids[index], &preemptedBy, &report.bgmPriority);
		info.slotId = static_cast<int8_t>(preemptedBy);
		info.valid = player->GetExtraFlag();
		if (index == 1) {
			ShellSoundOutExclusiveStatus soundStatus;
			if (shellSoundOutExclusiveGetStatus(&soundStatus) != 0 || soundStatus.activeOwner != 1)
				m_idleTracker.UpdateStatus(info.slotType, sceKernelGetProcessTimeWide());
		} else if (index == 2) {
			report.bgmSlotId = m_bgmSlotId;
		}
	}

	const int8_t exState = report.exclusive.slotType;
	const int8_t appState = report.app.slotType;
	const int8_t bgmState = report.bgm.slotType;
	const bool hasBgm = m_bgmSlotId != 0xFFu;
	report.playbackState = 1;
	if (exState == 3 || appState == 3 || (hasBgm && bgmState == 3))
		report.playbackState = 3;
	else if (exState == 0 && appState == 0 && (!hasBgm || bgmState == 0))
		report.playbackState = 0;
	else if (exState == -1 && appState == -1 && (!hasBgm || bgmState == -1))
		report.playbackState = -1;
	report.engineState = m_flagsA;
	report.exclusiveActive = m_exclusiveActive != 0;

	typedef int (*ImposeCallback)(MusicCoreSystemStateReport);
	ImposeCallback callback = reinterpret_cast<ImposeCallback>(m_imposeCb);
	if ((force == 1 || HasSystemStateChanged(&report) == 1) && callback != NULL) {
		m_systemState = report;
		callback(report);
	}
}

/* 0x811D79E4 */
struct MusicCoreLoadTrackReqBuf {
	uint32_t flags;			/* +0x00 */
	MusicCoreRejList *rejList;	/* +0x04 */
	const char *sql;		/* +0x08 */
	int idType;			/* +0x0C */
	int startIdx;			/* +0x10 */
	int shuffleMode;		/* +0x14 */
	uint32_t listIdLo;		/* +0x18 */
	uint32_t listIdHi;		/* +0x1C */
	int playFlag;			/* +0x20 */
	int paramA;			/* +0x24 */
	int repeatMode;			/* +0x28 */
};

struct MusicCoreLoadUriReqBuf {
	uint32_t flags;			/* +0x00 */
	MusicCoreRejList *rejList;	/* +0x04 */
	int playFlag;			/* +0x08 */
	const char *uri;		/* +0x0C */
	int uriFlag;			/* +0x10 */
};

int MusicCoreEngine::PrepareUriWorkBuf(MusicCorePlayerCmd *cmd)
{
	if (cmd == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_pool == NULL)
		return MUSICCORE_ERR_INTERNAL;

	int ret = 0;
	if (cmd->cmdCode == 0x3111u) {
		MusicCoreLoadTrackReqBuf *req =
			static_cast<MusicCoreLoadTrackReqBuf *>(cmd->payload);
		if (req == NULL)
			return MUSICCORE_ERR_PARAM;

		MusicCoreRejList *rejList = NULL;
		ret = m_pool->AllocRejList(&rejList);
		if (rejList == NULL)
			return MUSICCORE_ERR_INTERNAL;

		void *mem = rejList->AllocSlot(0x830u);
		if (mem == NULL)
			return static_cast<int>(0x8FFF0004u);

		MusicCoreRejTrackNode *node = new (mem) MusicCoreRejTrackNode(
			req->sql, req->idType, req->startIdx,
			req->listIdLo, req->listIdHi,
			0x830u, 0x830u, req->paramA, req->repeatMode);
		if (node == NULL)
			return MUSICCORE_ERR_INTERNAL;

		rejList->PushBack(node);
		req->rejList = rejList;
		MusicCorePlayerBase *slot =
			GetPlayerSlot(static_cast<uint8_t>(cmd->tagFlags & 0xFFu), 1);
		if (slot != NULL) {
			if (slot->m_customLimit == -1)
				slot->m_customLimit = 1;
			else
				slot->m_customLimit++;
		}
		return ret;
	}
	if (cmd->cmdCode == 0x3112u) {
		MusicCoreLoadUriReqBuf *req =
			static_cast<MusicCoreLoadUriReqBuf *>(cmd->payload);
		if (req == NULL)
			return MUSICCORE_ERR_PARAM;

		MusicCoreRejList *rejList = NULL;
		ret = m_pool->AllocRejList(&rejList);
		if (rejList == NULL)
			return MUSICCORE_ERR_INTERNAL;

		uint32_t allocSize =
			(static_cast<uint32_t>(sce_paf_strlen(req->uri)) & ~7u) + 0x58u;
		void *mem = rejList->AllocSlot(allocSize);
		if (mem == NULL)
			return static_cast<int>(0x8FFF0004u);

		MusicCoreRejUriNode *node = new (mem) MusicCoreRejUriNode(
			req->uri, req->uriFlag, allocSize, 0x50u);
		if (node == NULL)
			return MUSICCORE_ERR_INTERNAL;

		rejList->PushBack(node);
		req->rejList = rejList;
		MusicCorePlayerBase *slot =
			GetPlayerSlot(static_cast<uint8_t>(cmd->tagFlags & 0xFFu), 1);
		if (slot != NULL) {
			if (slot->m_customLimit == -1)
				slot->m_customLimit = 1;
			else
				slot->m_customLimit++;
		}
		return ret;
	}
	return 0;
}

/* 0x811D7D0E */
int MusicCoreEngine::RunLoop()
{
	MusicCoreAudioOutConfig audioCfg;
	int64_t granUs = (2048ll * 1000000ll) / 44100ll;
	int gran = 2048;
	if (granUs > 60000ll) {
		gran = static_cast<int>((44100ll * 60000ll) / 1000000ll);
		gran &= ~0x3F;
		if (gran > 1024)
			gran &= ~0x3FF;
	} else {
		gran &= ~0x3FF;
	}
	audioCfg.grain = gran;
	audioCfg.freq = 44100;
	audioCfg.mode = 1;

	int initRet = m_audioOutput.Init(&audioCfg, 0);
	if (initRet == 0)
		initRet = m_audioOutput.SetCallbacks(
			&MusicCoreEngine::OnAudioOutAdopt, &MusicCoreEngine::OnAudioOutFadeDone,
			this);
	if (initRet == 0) {
		MusicCoreStateMgrCallbacks smCbs;
		smCbs.cmdResponseCb = &MusicCoreEngine::OnStateMgrResponse;
		smCbs.eventNotifyCb = &MusicCoreEngine::OnStateMgrEvent;
		smCbs.userArg = this;
		initRet = m_stateMgr.Start(&smCbs, &m_audioOutput);
	}
	if (initRet == 0) {
		MusicCoreDbMgrCallbacks dbCbs;
		dbCbs.respCb = &MusicCoreEngine::OnDbMgrResponse;
		dbCbs.eventCb = &MusicCoreEngine::OnDbMgrEvent;
		dbCbs.userArg = this;
		initRet = m_dbMgr.Start(&dbCbs);
	}
	if (initRet == 0) {
		MusicCorePlayerCallbacks plCbs;
		plCbs.stateCb = reinterpret_cast<void *>(&MusicCoreEngine::OnSlotStatusUpdate);
		plCbs.volumeCb = reinterpret_cast<void *>(&MusicCoreEngine::OnPlayerState);
		plCbs.errorCb = reinterpret_cast<void *>(&MusicCoreEngine::OnPlayerError);
		plCbs.pauseCb = reinterpret_cast<void *>(&MusicCoreEngine::OnPlayerVolume);
		plCbs.userArg = this;

		for (int i = 0; i < 8 && initRet == 0; ++i) {
			uint8_t sid = musicCoreMakeSlotId(0, static_cast<uint8_t>(i));
			MusicCorePlayerBase *p = GetPlayerSlot(sid, 0);
			if (p != NULL)
				initRet = p->BindCallbacks(sid, &plCbs, &m_dbMgr, &m_audioOutput);
		}
		for (int i = 0; i < 1 && initRet == 0; ++i) {
			uint8_t sid = musicCoreMakeSlotId(1, static_cast<uint8_t>(i));
			MusicCorePlayerBase *p = GetPlayerSlot(sid, 0);
			if (p != NULL)
				initRet = p->BindCallbacks(sid, &plCbs, &m_dbMgr, &m_audioOutput);
		}
		for (int i = 0; i < 2 && initRet == 0; ++i) {
			uint8_t sid = musicCoreMakeSlotId(2, static_cast<uint8_t>(i));
			MusicCorePlayerBase *p = GetPlayerSlot(sid, 0);
			if (p != NULL)
				initRet = p->BindCallbacks(sid, &plCbs, &m_dbMgr, &m_audioOutput);
		}
	}

	if (initRet == 0) {
		SceShell_7FE4E732(2, &OnShellSuspendEvent, this);
		initRet = SceShell_7FE4E732(3, &OnShellResumeEvent, this);
	}

	if (initRet != 0) {
		SceShell_D4C7D2B7(2, &OnShellSuspendEvent, NULL);
		SceShell_D4C7D2B7(3, &OnShellResumeEvent, NULL);
		m_stateMgr.Stop();
		m_audioOutput.Term();
		m_dbMgr.Stop();
		for (int i = 0; i < 8; ++i) {
			MusicCorePlayerBase *p = GetPlayerSlot(musicCoreMakeSlotId(0, static_cast<uint8_t>(i)), 0);
			if (p != NULL) p->UnbindCallbacks();
		}
		for (int i = 0; i < 1; ++i) {
			MusicCorePlayerBase *p = GetPlayerSlot(musicCoreMakeSlotId(1, static_cast<uint8_t>(i)), 0);
			if (p != NULL) p->UnbindCallbacks();
		}
		for (int i = 0; i < 2; ++i) {
			MusicCorePlayerBase *p = GetPlayerSlot(musicCoreMakeSlotId(2, static_cast<uint8_t>(i)), 0);
			if (p != NULL) p->UnbindCallbacks();
		}
	}

	m_initErr = initRet;
	int sigRet = sceKernelSignalSema(m_waitSema, 1);
	if (sigRet < 0 || m_initErr != 0)
		return (sigRet < 0) ? sigRet : m_initErr;

	while (m_stopRequested == 0) {
		MusicCoreMsgItem *item = NULL;
		SceUInt timeout = m_posCb == NULL ? 0 : m_posIntervalUs;
		if (m_statusCb != NULL && m_statusIntervalUs != 0 &&
		    (timeout == 0 || m_statusIntervalUs < timeout))
			timeout = m_statusIntervalUs;
		SceUInt zeroTimeout = 0;
		int fromStored = 0;
		int deqRet = m_storedQueue->DequeueItem(&item, &zeroTimeout);
		if (deqRet == 0 && item != NULL) {
			fromStored = 1;
		} else {
			deqRet = m_cmdQueue->DequeueItem(&item, timeout == 0 ? NULL : &timeout);
			if (deqRet != 0) {
				if (deqRet == (int)0x8FFF000Eu) {
					NotifyAllSlots();
					continue;
				}
				if (deqRet == (int)0x8FFF0003u)
					continue;
				break;
			}
		}
		if (item == NULL)
			continue;

		MusicCoreCmdTag tag;
		*reinterpret_cast<uint64_t *>(&tag) =
			*reinterpret_cast<const uint64_t *>(&item->cmdHandleId);
		MusicCoreCmdReply reply;
		reply.result = 0;
		reply.flags = 0;
		uint8_t eventFlags = 0;

		if (IsCmdBlockedByPending(item)) {
			SendDeferredInternal(item);
			NotifySystemState(0);
			continue;
		}
		if (tag.cmdCode == 0x8100u)
			m_stopRequested = 1;
		else if ((tag.cmdCode & 0x8000u) != 0)
			reply.result = HandleEngineCmd(item, fromStored ? NULL : &reply, &eventFlags);
		else {
			MusicCorePlayerCmd pcmd;
			pcmd.reserved[0] = 0;
			pcmd.reserved[1] = 0;
			pcmd.tagLo = tag.handleId;
			pcmd.tagFlags = tag.slotId;
			pcmd.cmdCode = tag.cmdCode;
			pcmd.payload = item->reqBuf;
			reply.result = PrepareUriWorkBuf(&pcmd);
			if (reply.result == 0) {
				MusicCorePlayerBase *slot = GetPlayerSlot(tag.slotId, 1);
				if (slot != NULL)
					reply.result = slot->DispatchCmd(&pcmd, &eventFlags);
				else
					reply.result = MUSICCORE_ERR_PARAM;
			}
		}

		if ((eventFlags & 4u) != 0) {
			SwitchActiveSlot(&eventFlags, 0, 0, 0);
			ApplyBgmPriority();
		}
		NotifySystemState(0);
		if ((eventFlags & 0x10u) != 0) {
			MusicCorePlayerBase *activeSlot = GetPlayerSlot(tag.slotId, 0);
			if (activeSlot != NULL)
				activeSlot->SetMetaReady(1);
			if (HasActiveMetaReady())
				NotifyAllSlots();
		}

		if (fromStored == 0) {
			if (item->resBuf != NULL && item->resCapacity >= sizeof(reply))
				sce_paf_memcpy(item->resBuf, &reply, sizeof(reply));
			m_cmdQueue->CompleteItem(item);
		} else {
			m_storedQueue->CompleteItem(item);
			m_storedQueue->FreeItem(item, NULL);
		}
	}

	SceShell_D4C7D2B7(2, &OnShellSuspendEvent, NULL);
	SceShell_D4C7D2B7(3, &OnShellResumeEvent, NULL);
	m_stateMgr.Stop();
	m_audioOutput.Term();
	m_dbMgr.Stop();
	for (int i = 0; i < 8; ++i) {
		MusicCorePlayerBase *p = GetPlayerSlot(musicCoreMakeSlotId(0, static_cast<uint8_t>(i)), 0);
		if (p != NULL) p->UnbindCallbacks();
	}
	for (int i = 0; i < 1; ++i) {
		MusicCorePlayerBase *p = GetPlayerSlot(musicCoreMakeSlotId(1, static_cast<uint8_t>(i)), 0);
		if (p != NULL) p->UnbindCallbacks();
	}
	for (int i = 0; i < 2; ++i) {
		MusicCorePlayerBase *p = GetPlayerSlot(musicCoreMakeSlotId(2, static_cast<uint8_t>(i)), 0);
		if (p != NULL) p->UnbindCallbacks();
	}
	m_initErr = MUSICCORE_ERR_INTERNAL;
	return 0;
}

/* 0x811DC488 */
int MusicCoreEngine::ThreadEntry(SceSize args, void *argp)
{
	(void)args;
	MusicCoreEngine *self = *static_cast<MusicCoreEngine **>(argp);
	int ret = 0;
	if (self != NULL)
		ret = self->RunLoop();
	SceThreadmgrCoredumpTime_sceKernelExitThread(1);
	return ret;
}
