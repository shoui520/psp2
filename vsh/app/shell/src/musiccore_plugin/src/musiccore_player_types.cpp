/*
 * musiccore_player_types.cpp: MusicCoreBgmPlayer/1/2 classes, size calculators,
 * constructors, and virtual overrides
 * (3.650.011-CEX: 0x811DC4A0, 0x811DFD10..0x811DFDF0, 0x811F51FC..0x811F5DA8).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string.h>
#include <plugin.h>
#include <system/system.h>
#include <thread/thread.h>
#include <kernel/processmgr.h>
#include "musiccore_player_types.h"
#include "musiccore_db_mgr.h"
#include "musiccore_order_list.h"

extern "C" int sceKernelPowerTick(int type);

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002u)
#define MUSICCORE_ERR_NO_MEM	((int)0x8FFF0004u)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005u)
#define MUSICCORE_ERR_BUSY	((int)0x8FFF0007u)

struct MusicCoreIntArgPayload {
	void *vtable;
	int value;
};

struct MusicCoreEffectArgPayload {
	void *vtable;
	int a;
	int b;
	int c;
	int d;
};

struct MusicCoreSessionEvHeader {
	uint32_t headerWord;		/* +0x00 */
	uint16_t headerFlags;		/* +0x04 */
	uint16_t eventCode;		/* +0x06 */
	int resultCode;			/* +0x08 */
	uint32_t stateAlign;		/* +0x0C */
	int stateTag;			/* +0x10 */
	uint8_t stateBody[0x78];	/* +0x14..+0x8B */
	int stateFlag;			/* +0x8C */
};

struct MusicCoreNotify6Payload {
	uint8_t payloadBody[0xA8];	/* +0x00..+0xA7 */
	int saveValue;			/* +0xA8 */
};

struct PowerManagePluginIface {
	void *slots[11];
	void (*onPlayStart)();		/* +0x2C */
	void (*onPlayStop)();		/* +0x30 */
};

static inline uint32_t alignUp8(uint32_t size)
{
	return ((size - 1u) & ~7u) + 8u;
}

static inline MusicCoreDbTag makeDbTag(uint32_t lo, uint32_t hi)
{
	MusicCoreDbTag t;
	t.handleId = lo;
	t.tagWord = hi;
	return t;
}

/* 0x811DC4A0 */
extern "C" __attribute__((noinline)) uint32_t musicCorePlayerBaseCalcOrderListSize(int maxCap)
{
	return alignUp8(MusicCoreOrderListFactory::CalcBufferSize(
		static_cast<uint32_t>(maxCap), 2u, 2u, 56u));
}

/* 0x811DFD10 */
extern "C" uint32_t musicCorePlayerType0CalcSize(int maxCap)
{
	return musicCorePlayerBaseCalcOrderListSize(maxCap) + 472u;
}

/* 0x811F5338 */
extern "C" uint32_t musicCorePlayerType1CalcSize(int maxCap)
{
	return musicCorePlayerBaseCalcOrderListSize(maxCap) + 6648u;
}

/* 0x811F51FC */
extern "C" uint32_t musicCorePlayerType2CalcSize(int maxCap)
{
	return musicCorePlayerBaseCalcOrderListSize(maxCap) + 496u;
}

/* 0x811F5528 (shared CheckCanStart for Type0/1/2) */
static bool musicCoreCheckCanStartCommon(MusicCoreSlotPriorityInfo info)
{
	if (info.enabledA == 1 && info.enabledB == 1 && info.active == 1)
		return info.audioPaused == 1;
	return false;
}

/* 0x811DFD1C */
MusicCoreBgmPlayer::MusicCoreBgmPlayer(MusicCoreEnginePool *owner, int maxCap, int *outErr,
					   uint32_t bufSize, uint32_t headerSize)
	: MusicCorePlayerBase(0, owner, maxCap, outErr, bufSize, headerSize)
{
	if (bufSize >= musicCorePlayerBaseCalcOrderListSize(maxCap) + 472u)
		m_maxCap = -1;
	else
		*outErr = MUSICCORE_ERR_NO_MEM;
}

/* 0x811DFD72 / 0x811DFD8E */
MusicCoreBgmPlayer::~MusicCoreBgmPlayer()
{
}

/* 0x8142639C */
uint32_t MusicCoreBgmPlayer::GetTotalSize() const
{
	return musicCorePlayerBaseCalcOrderListSize(m_orderListMaxCap) + 472u;
}

/* 0x811F5528 */
bool MusicCoreBgmPlayer::CheckCanStart(MusicCoreSlotPriorityInfo info) const
{
	return musicCoreCheckCanStartCommon(info);
}

/* 0x811DFDB0 */
bool MusicCoreBgmPlayer::CheckPlayable(MusicCoreSlotPriorityInfo info) const
{
	if (CheckCanStart(info))
		return info.sessionMode == 1;
	return false;
}

/* 0x811F5208 */
MusicCoreExclusivePlayer::MusicCoreExclusivePlayer(MusicCoreEnginePool *owner, int maxCap, int *outErr,
					   uint32_t bufSize, uint32_t headerSize)
	: MusicCorePlayerBase(2, owner, maxCap, outErr, bufSize, headerSize)
{
	m_ownerInfo[0] = 5;
	for (int i = 1; i < 6; ++i)
		m_ownerInfo[i] = 0;

	if (bufSize >= musicCorePlayerBaseCalcOrderListSize(maxCap) + 496u) {
		m_maxCap = 0x7FFFFFFF;
		m_ownerInfo[0] = 5;
		for (int i = 1; i < 6; ++i)
			m_ownerInfo[i] = 0;
	} else {
		*outErr = MUSICCORE_ERR_NO_MEM;
	}
}

/* 0x811F5296 / 0x811F52B2 */
MusicCoreExclusivePlayer::~MusicCoreExclusivePlayer()
{
}

/* 0x814265E4 */
uint32_t MusicCoreExclusivePlayer::GetTotalSize() const
{
	return musicCorePlayerBaseCalcOrderListSize(m_orderListMaxCap) + 496u;
}

/* 0x811F52D2 */
int MusicCoreExclusivePlayer::OpenSlot(const MusicCoreOpenSlotReq *req, uint8_t *ioFlags)
{
	if (req == NULL)
		return MUSICCORE_ERR_PARAM;
	m_priority = m_maxCap;
	for (int i = 0; i < 6; ++i)
		m_ownerInfo[i] = req->ownerIds[i];
	bool wasPlayable = IsPlayable();
	m_active = 1;
	bool nowPlayable = IsPlayable();
	uint8_t flags = *ioFlags;
	if (wasPlayable != nowPlayable)
		flags |= 4u;
	*ioFlags = static_cast<uint8_t>(flags | 0x10u);
	return 0;
}

bool MusicCoreExclusivePlayer::CheckCanStart(MusicCoreSlotPriorityInfo info) const
{
	return musicCoreCheckCanStartCommon(info);
}

bool MusicCoreExclusivePlayer::CheckPlayable(MusicCoreSlotPriorityInfo info) const
{
	if (CheckCanStart(info))
		return info.sessionMode == 1;
	return false;
}

/* 0x811F5346 */
MusicCoreAppPlayer::MusicCoreAppPlayer(MusicCoreEnginePool *owner, int maxCap, int *outErr,
					   uint32_t bufSize, uint32_t headerSize)
	: MusicCorePlayerBase(1, owner, maxCap, outErr, bufSize, headerSize),
	  m_activeTickTime(0),
	  m_suspendInterval(0),
	  m_suspendPad(0),
	  m_idleStartTime(0),
	  m_idleTickTime(0)
{
	if (bufSize < musicCorePlayerBaseCalcOrderListSize(maxCap) + 6648u) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	m_maxCap = 128;
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Lock();
	sce_paf_memset(m_titleBuf, 0, sizeof(m_titleBuf));
	m_metaBuf[0].ptr = m_titleBuf;
	m_metaBuf[0].size = sizeof(m_titleBuf);
	sce_paf_memset(m_artistBuf, 0, sizeof(m_artistBuf));
	m_metaBuf[1].ptr = m_artistBuf;
	m_metaBuf[1].size = sizeof(m_artistBuf);
	sce_paf_memset(m_albumBuf, 0, sizeof(m_albumBuf));
	m_metaBuf[2].ptr = m_albumBuf;
	m_metaBuf[2].size = sizeof(m_albumBuf);
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Unlock();

	if (bufSize < musicCorePlayerBaseCalcOrderListSize(m_orderListMaxCap) + 6648u) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	uint32_t hdrAligned = alignUp8(headerSize);
	if (hdrAligned > bufSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	uint32_t olBufSize = MusicCoreOrderListFactory::CalcBufferSize(
		static_cast<uint32_t>(m_orderListMaxCap), 2u, 2u, 56u);
	if (hdrAligned + olBufSize > bufSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	uint8_t *olMem = reinterpret_cast<uint8_t *>(this) + hdrAligned;
	m_orderList = new (olMem) MusicCoreOrderListFactory(
		static_cast<uint32_t>(m_orderListMaxCap), 2u, 2u, olBufSize, 56u);
}

/* 0x811F549E / 0x811F54BA */
MusicCoreAppPlayer::~MusicCoreAppPlayer()
{
}

/* 0x814265FC */
uint32_t MusicCoreAppPlayer::GetTotalSize() const
{
	return musicCorePlayerBaseCalcOrderListSize(m_orderListMaxCap) + 6648u;
}

/* 0x811F54DA */
int MusicCoreAppPlayer::UnbindCallbacks()
{
	int ret = MusicCorePlayerBase::UnbindCallbacks();
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Lock();
	sce_paf_memset(m_titleBuf, 0, sizeof(m_titleBuf));
	sce_paf_memset(m_artistBuf, 0, sizeof(m_artistBuf));
	sce_paf_memset(m_albumBuf, 0, sizeof(m_albumBuf));
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Unlock();
	return ret;
}

/* 0x811F555C */
int MusicCoreAppPlayer::OpenSlot(const MusicCoreOpenSlotReq *req, uint8_t *ioFlags)
{
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (req == NULL)
		return MUSICCORE_ERR_PARAM;
	int prio = req->priority;
	if (prio == -1)
		prio = m_maxCap;
	m_priority = prio;

	MusicCoreDbTag tag;
	tag.handleId = 0;
	tag.tagWord = 0x21A08000u | static_cast<uint32_t>(m_slotId);
	int ret = m_dbMgr->PostCmdLoadConfig(tag, 1);
	if (ret != 0)
		return ret;

	bool wasPlayable = IsPlayable();
	m_active = 1;
	bool nowPlayable = IsPlayable();
	uint8_t flags = *ioFlags;
	if (wasPlayable != nowPlayable)
		flags |= 4u;
	*ioFlags = static_cast<uint8_t>(flags | 0x10u);
	return 0;
}

bool MusicCoreAppPlayer::CheckCanStart(MusicCoreSlotPriorityInfo info) const
{
	return musicCoreCheckCanStartCommon(info);
}

bool MusicCoreAppPlayer::CheckPlayable(MusicCoreSlotPriorityInfo info) const
{
	if (CheckCanStart(info))
		return info.sessionMode == 1;
	return false;
}

/* 0x811F5B78 */
int MusicCoreAppPlayer::GetMeta(MusicCoreMetaBufDesc *desc)
{
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Lock();
	int ret = 0;
	if (desc == NULL) {
		ret = MUSICCORE_ERR_PARAM;
	} else {
		for (int i = 0; i < 3; ++i) {
			if (desc->entries[i].size > 0x800u) {
				ret = MUSICCORE_ERR_PARAM;
				break;
			}
			if (desc->entries[i].ptr != NULL) {
				char *dst = static_cast<char *>(desc->entries[i].ptr);
				sce_paf_strncpy(dst,
						static_cast<const char *>(m_metaBuf[i].ptr),
						desc->entries[i].size);
				uint32_t endIdx = (desc->entries[i].size != 0)
					? (desc->entries[i].size - 1u) : 0u;
				dst[endIdx] = '\0';
			}
		}
	}
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Unlock();
	return ret;
}

/* 0x811F5C32 */
void MusicCoreAppPlayer::OnTickActive()
{
	if (m_activeTickTime == 0)
		return;
	uint64_t now = sceKernelGetProcessTimeWide();
	if (now == 0)
		return;
	if (now >= m_activeTickTime + 2000000ULL) {
		sceKernelPowerTick(1);
		m_activeTickTime = now;
	}
}

/* 0x811F5C90 */
void MusicCoreAppPlayer::OnTickIdle()
{
	if (GetPowerTickFlag() == 0) {
		if (GetAutoSuspendFlag() != 0) {
			m_idleStartTime = 0;
			m_idleTickTime = 0;
			m_altExtraFlag = 0;
		}
		return;
	}
	if (GetAutoSuspendFlag() == 0)
		return;
	uint64_t now = sceKernelGetProcessTimeWide();
	if (now == 0)
		return;

	uint64_t limitUs = static_cast<uint64_t>(static_cast<uint32_t>(1000000 * m_suspendInterval));
	bool expired = false;
	if (now <= m_idleStartTime) {
		if ((now + (~0ULL) - m_idleStartTime) >= limitUs)
			expired = true;
	} else {
		if (now >= m_idleStartTime + limitUs)
			expired = true;
	}
	if (expired) {
		m_idleStartTime = 0;
		m_idleTickTime = 0;
		m_altExtraFlag = 0;
		return;
	}
	if (now >= m_idleTickTime + 1000000ULL) {
		sceKernelPowerTick(1);
		m_idleTickTime = now;
	}
}

/* 0x811F579A */
int MusicCoreAppPlayer::HandleCmdSetRepeat(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = MusicCorePlayerBase::HandleCmdSetRepeat(cmd, ioFlags);
	if (ret != 0)
		return ret;
	if (cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreIntArgPayload *pl = static_cast<const MusicCoreIntArgPayload *>(cmd->payload);
	return m_dbMgr->PostCmdSeek(pl->value, makeDbTag(cmd->tagLo, cmd->tagHi), 1);
}

/* 0x811F57F8 */
int MusicCoreAppPlayer::HandleCmdSetShuffle(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = MusicCorePlayerBase::HandleCmdSetShuffle(cmd, ioFlags);
	if (ret != 0)
		return ret;
	if (cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreIntArgPayload *pl = static_cast<const MusicCoreIntArgPayload *>(cmd->payload);
	return m_dbMgr->PostCmdPrepare(pl->value, makeDbTag(cmd->tagLo, cmd->tagHi), 1);
}

/* 0x811F5684 */
int MusicCoreAppPlayer::HandleCmdResetTrack(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x311Au || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_session != NULL)
		return MUSICCORE_ERR_BUSY;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = 0;
	if (m_curState.mediaSource != NULL) {
		ClearMatchingRejList(m_curState.mediaSource);
		void *oldSrc = m_curState.mediaSource;
		m_curState.mediaSource = NULL;
		ret = m_dbMgr->PostCmdCloseTrack(
			reinterpret_cast<int>(oldSrc), makeDbTag(cmd->tagLo, cmd->tagHi), 1);
		m_curState.headerTag = 0;
		m_curState.stateCode = 0;
		m_curState.durationUs = -1;
		m_curState.positionUs = -1;
		m_curState.seekTargetUs = -1;
		m_curState.codecMode = -2;
		m_curState.codecFlags = 0;
		m_curState.paramA = -1;
		m_curState.paramB = -1;
		m_curState.paramC = -1;
		m_curState.mediaFlags = 0;
		m_curState.mediaSource = NULL;
		m_curState.loopCount = -1;
		m_curState.repeatMode = -1;
		m_curState.shuffleMode = 1;
		m_curState.eqMode = 0;
		m_curState.speedMode = 0;
		m_curState.errorDetail = 0;
		MusicCorePlayerBase::GetMeta(reinterpret_cast<MusicCoreMetaBufDesc *>(m_metaBuf));
	}
	return ret;
}

/* 0x811F5856 */
int MusicCoreAppPlayer::HandleCmdSetVolume(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = MusicCorePlayerBase::HandleCmdSetVolume(cmd, ioFlags);
	if (ret != 0)
		return ret;
	if (cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreIntArgPayload *pl = static_cast<const MusicCoreIntArgPayload *>(cmd->payload);
	return m_dbMgr->PostCmdSetMute(pl->value, 1, makeDbTag(cmd->tagLo, cmd->tagHi), 1);
}

/* 0x811F5896 */
int MusicCoreAppPlayer::HandleCmdSetEffect(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = MusicCorePlayerBase::HandleCmdSetEffect(cmd, ioFlags);
	if (ret != 0)
		return ret;
	if (cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreEffectArgPayload *pl =
		static_cast<const MusicCoreEffectArgPayload *>(cmd->payload);
	return m_dbMgr->PostCmdSetEq(pl->a, pl->b, pl->c, pl->d,
				     makeDbTag(cmd->tagLo, cmd->tagHi), 1);
}

/* 0x811F590A */
int MusicCoreAppPlayer::HandleCmdSetEq(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = MusicCorePlayerBase::HandleCmdSetEq(cmd, ioFlags);
	if (ret != 0)
		return ret;
	if (cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreIntArgPayload *pl = static_cast<const MusicCoreIntArgPayload *>(cmd->payload);
	return m_dbMgr->PostCmdSetSpeed(pl->value, makeDbTag(cmd->tagLo, cmd->tagHi), 1);
}

/* 0x811F5602 */
int MusicCoreAppPlayer::HandleCmdReleaseAudio(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3118u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	int ret = ResumePlayback(cmd->tagLo, cmd->tagHi, ioFlags);
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811F5968 */
int MusicCoreAppPlayer::HandleSessionEvent(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	const MusicCoreSessionEvHeader *pl =
		static_cast<const MusicCoreSessionEvHeader *>(cmd->payload);
	if (pl == NULL)
		return MUSICCORE_ERR_PARAM;
	if (pl->stateTag == 3 && pl->stateFlag == 1)
		++m_slotCookie;

	int ret = MusicCorePlayerBase::HandleSessionEvent(cmd, ioFlags);
	if (ret == 0 && pl->eventCode == 0x1201u && !IsPlayable() && m_activeTickTime != 0) {
		paf::Plugin *pm = paf::Plugin::Find("power_manage_plugin");
		if (pm != NULL) {
			PowerManagePluginIface *iface =
				static_cast<PowerManagePluginIface *>(pm->GetInterface(1));
			if (iface != NULL)
				iface->onPlayStop();
		}
		m_activeTickTime = 0;
		if (GetPowerTickFlag() != 0) {
			if (m_dbMgr == NULL)
				return MUSICCORE_ERR_INTERNAL;
			if (paf::system::Model::GetType() == 1) {
				m_suspendInterval = 600;
			} else {
				ret = m_dbMgr->m_registry.GetSuspendInterval(&m_suspendInterval);
				if (ret != 0)
					return ret;
			}
			uint64_t now = sceKernelGetProcessTimeWide();
			m_idleStartTime = now;
			if (now != 0) {
				m_idleTickTime = now;
				m_altExtraFlag = 1;
				sceKernelPowerTick(1);
			}
		}
	}
	return ret;
}

/* 0x811F5A8A */
int MusicCoreAppPlayer::HandleSessionNotify3(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = MusicCorePlayerBase::HandleSessionNotify3(cmd, ioFlags);
	if (ret == 0 && m_session != NULL && m_activeTickTime == 0) {
		if (GetAutoSuspendFlag() != 0) {
			m_idleStartTime = 0;
			m_idleTickTime = 0;
			m_altExtraFlag = 0;
		}
		uint64_t now = sceKernelGetProcessTimeWide();
		m_activeTickTime = now;
		if (now != 0)
			sceKernelPowerTick(1);
		paf::Plugin *pm = paf::Plugin::Find("power_manage_plugin");
		if (pm != NULL) {
			PowerManagePluginIface *iface =
				static_cast<PowerManagePluginIface *>(pm->GetInterface(1));
			if (iface != NULL)
				iface->onPlayStart();
		}
	}
	return ret;
}

/* 0x811F5B16 */
int MusicCoreAppPlayer::HandleSessionNotify4(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	return MusicCorePlayerBase::HandleSessionNotify4(cmd, ioFlags);
}

static inline void initDefaultSlotPriority(MusicCoreSlotPriorityInfo *info)
{
	info->slotId = -1;
	info->slotType = -1;
	info->hasCustomLimit = 0;
	info->hasMedia = 0;
	info->audioPaused = 0;
	info->active = 0;
	info->hasActiveSession = 0;
	info->sessionMode = 1;
	info->enabledB = 1;
	info->enabledA = 1;
	info->valid = 1;
	info->priority = -1;
	info->maxCap = -1;
}

/* 0x81425DA8 */
MusicCoreSystemStateReport::MusicCoreSystemStateReport()
{
	initDefaultSlotPriority(&bgm);
	initDefaultSlotPriority(&app);
	initDefaultSlotPriority(&exclusive);
}

/* 0x811D201E */
static MusicCoreSystemStateReport s_defaultSystemState;

/* 0x811F5B1E */
int MusicCoreAppPlayer::HandleSessionNotify6(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	const MusicCoreNotify6Payload *pl =
		static_cast<const MusicCoreNotify6Payload *>(cmd->payload);
	if (pl != NULL && pl->saveValue != 0)
		m_dbMgr->PostCmdSaveKey(pl->saveValue, makeDbTag(cmd->tagLo, cmd->tagHi), 1);
	return MusicCorePlayerBase::HandleSessionNotify6(cmd, ioFlags);
}
