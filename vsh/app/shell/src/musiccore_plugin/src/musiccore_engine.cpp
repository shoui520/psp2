/*
 * musiccore_engine.cpp: playback engine slot lookup, priority resolution, and
 * slot info query (3.650.011-CEX: 0x811D5D66..0x811D6226, 0x811D305A).
 */
#include <stddef.h>
#include <std/string.h>
#include <kernel/appmgr.h>
#include <allocator/heap_allocator.h>
#include "musiccore_engine.h"
#include "musiccore_player_base.h"
#include "musiccore_heap.h"
#include "musiccore_util.h"

struct ShellSoundOutExclusiveStatus {
	SceUInt32 isExclusive;
	SceUInt32 activeOwner;
};

int shellSoundOutExclusiveGetStatus(ShellSoundOutExclusiveStatus *outStatus);

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002)
#define MUSICCORE_ERR_NO_MEM	((int)0x8FFF0004)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005)

MusicCoreEngine *g_musicEngine = NULL;

/* 0x811D5144 */
void *MusicCoreSlotPool::GetActiveSlot(uint8_t index) const
{
	MusicCorePoolEntry *entry = GetEntryAt(index);
	if (entry != NULL && entry->m_active == 1)
		return entry->m_payload;
	return NULL;
}

/* 0x811E4D66 */
__attribute__((noinline)) int MusicCoreSessionStateMachine::GetVolume()
{
	typedef int (*GetStateVolumeFn)(void *);
	if (m_curState != NULL) {
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_curState);
		GetStateVolumeFn fn = reinterpret_cast<GetStateVolumeFn>(vtbl[27]); /* +0x6C */
		int volume = fn(m_curState);
		m_cachedVolume = volume;
		return volume;
	}
	if (m_cachedVolume != -1)
		return m_cachedVolume;
	return 0;
}

/* 0x811E4D8C */
__attribute__((noinline)) int64_t MusicCoreSessionStateMachine::GetPositionUs() const
{
	return m_positionUs;
}

int MusicCorePlayerBase::IsActive() const
{
	if (m_active == 1 || m_session != NULL)
		return 1;
	return 0;
}

MusicCoreSlotPriorityInfo MusicCorePlayerBase::GetPriorityInfo() const
{
	MusicCoreSlotPriorityInfo info;
	info.slotType = -1;
	info.slotId = -1;
	info.hasActiveSession = (m_session != NULL && m_sessionMode == 1) ? 1 : 0;
	info.valid = 1;
	info.active = m_active;
	info.enabledA = m_enabledA;
	info.enabledB = m_enabledB;
	info.sessionMode = m_sessionMode;
	info.priority = m_priority;
	info.maxCap = m_maxCap;
	info.audioPaused = m_audioPaused;
	info.hasMedia = ((m_session != NULL && m_nextState.mediaSource != NULL) ||
			 (m_session == NULL && m_curState.mediaSource != NULL)) ? 1 : 0;
	info.hasCustomLimit = (m_customLimit != -1) ? 1 : 0;
	return info;
}

uint8_t MusicCorePlayerBase::GetExtraFlag() const
{
	return (m_extraState <= 0) ? 1 : 0;
}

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
int MusicCorePlayerBase::PopError(uint32_t *ioSize, int rejMode,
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
int MusicCoreEngine::GetMeta(uint8_t slotId, MusicCoreMetaBufDesc *desc)
{
	MusicCorePlayerBase *slot = GetPlayerSlot(slotId, 1);
	if (slot == NULL)
		return MUSICCORE_ERR_PARAM;
	typedef int (*GetMetaFn)(MusicCorePlayerBase *, MusicCoreMetaBufDesc *);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(slot);
	GetMetaFn fn = reinterpret_cast<GetMetaFn>(vtbl[21]);
	return fn(slot, desc);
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

static paf::thread::Mutex g_musicEngineApiMutex("SceShellMusicCoreEngineApi", 0);

/* 0x811E7DA6 */
int MusicCoreAudioOutput::SetMute(uint8_t muted, uint32_t *outDelayMs)
{
	int ret = 0;
	int lockRet = sceKernelLockMutex(m_mutexId, 1, NULL);
	if (lockRet < 0) {
		if (lockRet == (int)0x80028007)
			return (int)0x8FFF0012;
		if (lockRet == (int)0x8002710B)
			return MUSICCORE_ERR_NO_MEM;
		return (int)0x8FFF0002;
	}

	if (m_port < 0) {
		m_muted = muted;
	} else {
		int vol[2];
		int level = (muted == 1) ? 0 : m_volume;
		vol[0] = level;
		vol[1] = level;
		int audioRet = sceAudioOutSetVolume(m_port, 3, vol);
		if (audioRet != 0) {
			ret = (audioRet == (int)0x8026000D) ? MUSICCORE_ERR_NO_MEM : (int)0x8FFF0002;
		} else {
			m_muted = muted;
		}
	}

	uint64_t delayUs = 0;
	if (ret == 0) {
		int samples = m_samples;
		if (samples > 1024)
			samples = 1024;
		delayUs = (1000000ULL * static_cast<uint64_t>(static_cast<int64_t>(samples))) /
			  static_cast<uint64_t>(static_cast<int64_t>(m_sampleRate));
	}
	sceKernelUnlockMutex(m_mutexId, 1);

	if (ret == 0) {
		if (outDelayMs == NULL)
			sceKernelDelayThread(static_cast<unsigned int>(delayUs));
		else
			*outDelayMs = static_cast<uint32_t>(delayUs / 1000ULL);
	}
	return ret;
}

/* 0x811D6226 */
int MusicCoreEngine::SetAudioMute(uint8_t muted, uint32_t *outDelayMs)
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x310Eu;
	MusicCoreRepeatModeCmd payload(mode);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2834 */
int musicCoreEngineSetShuffleMode(int handleId, uint8_t slotId, int enable)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	g_musicEngineApiMutex.Lock();
	int ret = (int)0x8FFF0002;
	if (g_musicEngine != NULL)
		ret = g_musicEngine->SetAudioMute(muted, outDelayMs);
	g_musicEngineApiMutex.Unlock();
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

struct MusicCoreCbCmd {
	void *cb;
	MusicCoreCbCmd(void *fn) : cb(fn) {}
	virtual ~MusicCoreCbCmd() {}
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotType;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotType;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x810Cu;
	MusicCoreCloseSlotCmd payload;
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2372 */
int musicCoreEngineStopSlot(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x810Au;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D2AC0 */
int musicCoreEngineSetPauseCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0x0Fu;
	tag.flags = 0;
	tag.cmdCode = 0x810Du;
	MusicCoreCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2B3A */
int musicCoreEngineSetImposeCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0x0Fu;
	tag.flags = 0;
	tag.cmdCode = 0x8101u;
	MusicCoreCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2BB4 */
int musicCoreEngineSetStatusCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8103u;
	MusicCoreCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2C30 */
int musicCoreEngineSetVolumeCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8104u;
	MusicCoreCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2CAA */
int musicCoreEngineSetPosCb(int handleId, void *cb, uint32_t intervalUs)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8105u;
	MusicCorePosCbCmd payload(cb, intervalUs);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2D2E */
int musicCoreEngineSetMetaCb(int handleId, void *cb)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8106u;
	MusicCoreCbCmd payload(cb);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2DA8 */
int musicCoreEngineSetDefaultMuteFlag(int handleId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8107u;
	MusicCoreMuteFlagCmd payload(0);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2E20 */
int musicCoreEngineSetMuteFlag(int handleId, uint8_t flag)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8107u;
	MusicCoreMuteFlagCmd payload(flag);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2E9C */
int musicCoreEngineClearMuteFlag(int handleId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
	tag.cmdCode = 0x8108u;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D2F04 */
int musicCoreEngineSetConfig(int handleId, const void *configBuf, int paramB, int paramC)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = 0xFFu;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x311Au;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D25D6 */
int musicCoreEnginePlay(int handleId, uint8_t slotId, int startParam)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x310Au;
	MusicCorePlayCmd payload(startParam);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D2658 */
int musicCoreEnginePause(int handleId, uint8_t slotId, uint8_t pauseFlag, int pauseParam)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x310Bu;
	MusicCorePauseCmd payload(pauseFlag, pauseParam);
	return g_musicEngine->SendCommand(tag, &payload, sizeof(payload), NULL, NULL);
}

/* 0x811D26E0 */
int musicCoreEngineSetPlayParam(int handleId, uint8_t slotId, const int *playParams)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x3118u;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D32CC */
int musicCoreEngineTrickPlay(int handleId, uint8_t slotId, const int *playParams, int trickArg)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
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
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x3119u;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}

/* 0x811D33DE */
int musicCoreEngineResume(int handleId, uint8_t slotId)
{
	if (g_musicEngine == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreCmdTag tag;
	tag.handleId = static_cast<uint32_t>(handleId);
	tag.slotId = slotId;
	tag.flags = 0;
	tag.cmdCode = 0x311Bu;
	uint8_t emptyPayload = 0;
	return g_musicEngine->SendCommand(tag, &emptyPayload, 1u, NULL, NULL);
}
