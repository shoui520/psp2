/*
 * musiccore_player_base.cpp: MusicCorePlayerBase lifecycle, 58-slot command/event
 * vtable (0x81532EBC), state copy, notification, and rejection-node helpers
 * (3.650.011-CEX: 0x811DC4B6..0x811DFD0F).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string.h>
#include "musiccore_player_base.h"
#include "musiccore_db_mgr.h"
#include "musiccore_heap.h"
#include "musiccore_order_list.h"
#include "musiccore_util.h"

extern "C" int sceKernelGetSystemTime(uint64_t *outTime);

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002u)
#define MUSICCORE_ERR_NO_MEM	((int)0x8FFF0004u)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005u)
#define MUSICCORE_ERR_NO_MEDIA	((int)0x8FFF0006u)
#define MUSICCORE_ERR_END	((int)0x8FFF000Du)

static int g_musicCoreLogPathSent = 0;		/* 0x8156F100 */
static char g_musicCoreLogPath[0x401];		/* 0x8156ECFC */

struct MusicCoreIntPayload {
	void *vtable;
	int value;
};

struct MusicCorePausePayload {
	void *vtable;
	uint8_t pauseFlag;
	uint8_t pad[3];
	int pauseParam;
};

struct MusicCorePlayParamPayload {
	void *vtable;
	int params[5];
	int trickArg;
};

struct MusicCoreVolumePayload {
	void *vtable;
	int volume;
	int fade;
};

struct MusicCoreEffectPayload {
	void *vtable;
	int paramA;
	int paramB;
	int paramC;
	int paramD;
};

struct MusicCoreLoadTrackPayload {
	void *vtable;			/* +0x00 */
	void *rejList;			/* +0x04 */
	uint32_t reserved[2];		/* +0x08..+0x0F */
	int uriFlags;			/* +0x10 */
	uint32_t pad[3];		/* +0x14..+0x1F */
	int shuffleMode;		/* +0x20 */
	int playFlag;			/* +0x24 */
};

struct MusicCoreSessionEventPayload {
	uint32_t headerWord;		/* +0x00 */
	uint16_t headerFlags;		/* +0x04 */
	uint16_t eventCode;		/* +0x06 */
	int resultCode;			/* +0x08 */
	uint32_t stateAlign;		/* +0x0C */
	MusicCorePlayerStateData state;	/* +0x10..+0x97 */
	uint32_t stateTail[4];		/* +0x98..+0xA7 */
	uint32_t tagLo;			/* +0xA8 */
	uint16_t tagHiLo;		/* +0xAC */
	uint16_t tagHiCmd;		/* +0xAE */
	uint8_t extraFlag;		/* +0xB0 */
};

struct MusicCoreSessionNotify4Payload {
	uint32_t headerWords[2];	/* +0x00..+0x07 */
	int arg;			/* +0x08 */
};

struct MusicCoreSessionRejectPayload {
	uint32_t tagLo;			/* +0x00 */
	uint32_t tagHi;			/* +0x04 */
	uint32_t rejectHeader;		/* +0x08 */
	uint8_t hasNewTrack;		/* +0x0C */
	uint8_t newTrackAlign[3];	/* +0x0D..+0x0F */
	void *newTrack;			/* +0x10 */
	uint8_t decCustomLimit;		/* +0x14 */
	uint8_t decLimitAlign[3];	/* +0x15..+0x17 */
	MusicCorePlayerStateData state;	/* +0x18..+0x9F */
	void *oldTrack;			/* +0xA0 */
	uint8_t oldDecLimit;		/* +0xA4 */
};

struct MusicCoreDbEventPayload {
	uint32_t headerWord;		/* +0x00 */
	uint16_t headerFlags;		/* +0x04 */
	uint16_t eventCode;		/* +0x06 */
	int resultCode;			/* +0x08 */
	uint32_t resultAlign;		/* +0x0C */
	uint32_t tagLo;			/* +0x10 */
	uint16_t tagHiLo;		/* +0x14 */
	uint16_t tagHiCmd;		/* +0x16 */
	void *trackObj;			/* +0x18 */
	void *rejList;			/* +0x1C */
	uint8_t notifyFlag;		/* +0x20 */
	uint8_t notifyAlign[0x17];	/* +0x21..+0x37 */
	int64_t durationUs;		/* +0x38 */
	int64_t positionUs;		/* +0x40 */
	int64_t seekTargetUs;		/* +0x48 */
	char trackInfoBuf[0x804];	/* +0x50..+0x853 */
	int sampleRateInfo;		/* +0x854 */
	int formatTagInfo;		/* +0x858 */
	int channelInfo;		/* +0x85C */
	int bitrateInfo;		/* +0x860 */
	int mediaFlags;			/* +0x864 */
	uint8_t mediaTail[0x10];	/* +0x868..+0x877 */
	int mediaFormat;		/* +0x878 */
	uint8_t formatTail[0x14];	/* +0x87C..+0x88F */
	int seekPos;			/* +0x890 */
	int codecFlags;			/* +0x894 */
	uint8_t seekAlign[0x08];	/* +0x898..+0x89F */
	uint32_t retryTagLo;		/* +0x8A0 */
	uint32_t retryTagHi;		/* +0x8A4 */
	uint32_t seekFlags;		/* +0x8A8 */
	int configRepeat;		/* +0x8AC */
	uint8_t isFinal;		/* +0x8B0 */
	uint8_t finalAlign[7];		/* +0x8B1..+0x8B7 */
	int configShuffle;		/* +0x8B8 */
	int openPlayMode;		/* +0x8BC */
	int configEq;			/* +0x8C0 */
	int configSpeed;		/* +0x8C4 */
	uint8_t configTail[0x0C];	/* +0x8C8..+0x8D3 */
	int configVol;			/* +0x8D4 */
	int dbStatus;			/* +0x8D8 */
};

static inline MusicCoreDbTag makeDbTagFromPair(uint32_t lo, uint32_t hi)
{
	MusicCoreDbTag t;
	t.handleId = lo;
	t.tagWord = hi;
	return t;
}

static inline void resetPlayerStateData(MusicCorePlayerStateData *st)
{
	st->headerTag = 0;
	st->stateCode = 0;
	st->durationUs = -1;
	st->positionUs = -1;
	st->seekTargetUs = -1;
	st->codecMode = -2;
	st->codecFlags = 0;
	st->paramA = -1;
	st->paramB = -1;
	st->paramC = -1;
	st->mediaFlags = 0;
	st->mediaSource = NULL;
	st->playParamA = 0;
	st->playParamB = 0;
	st->loopCount = -1;
	st->repeatMode = -1;
	st->shuffleMode = 1;
	st->volume = 0x8000;
	st->panLevel = 0;
	st->fadeLevel = 0;
	st->sampleRate = 0;
	st->channels = 0;
	st->bitrate = 0;
	st->mediaFormat = 0;
	st->eqMode = 0;
	st->speedMode = 0;
	st->errorDetail = 0;
}

static inline int queryMediaSourceMode(const void *mediaSource)
{
	if (mediaSource == NULL)
		return -1;
	typedef int (*GetModeFn)(const void *);
	const void *const *vtbl = *reinterpret_cast<const void *const *const *>(mediaSource);
	GetModeFn fn = reinterpret_cast<GetModeFn>(vtbl[14]); /* +0x38 */
	return fn(mediaSource);
}

static inline MusicCoreRejList *queryMediaSourceRejList(void *mediaSource)
{
	if (mediaSource == NULL)
		return NULL;
	typedef MusicCoreRejList *(*GetRejFn)(void *);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(mediaSource);
	GetRejFn fn = reinterpret_cast<GetRejFn>(vtbl[5]); /* +0x14 */
	return fn(mediaSource);
}

static inline int queryMediaSourceStateCode(void *mediaSource)
{
	typedef int (*GetIntFn)(void *);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(mediaSource);
	GetIntFn fn = reinterpret_cast<GetIntFn>(vtbl[15]); /* +0x3C */
	return fn(mediaSource);
}

static inline int queryMediaSourceCodecMode(void *mediaSource)
{
	typedef int (*GetIntFn)(void *);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(mediaSource);
	GetIntFn fn = reinterpret_cast<GetIntFn>(vtbl[16]); /* +0x40 */
	return fn(mediaSource);
}

static inline int64_t queryMediaSourceDurationUs(void *mediaSource)
{
	typedef int64_t (*GetI64Fn)(void *);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(mediaSource);
	GetI64Fn fn = reinterpret_cast<GetI64Fn>(vtbl[17]); /* +0x44 */
	return fn(mediaSource);
}

static inline void queryMediaSourceFillMeta(void *mediaSource, MusicCoreMetaBuf *bufs)
{
	typedef void (*FillMetaFn)(void *, MusicCoreMetaBuf *);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(mediaSource);
	FillMetaFn fn = reinterpret_cast<FillMetaFn>(vtbl[21]); /* +0x54 */
	fn(mediaSource, bufs);
}

/* 0x811DC4B6 / 0x811DC740 */
MusicCorePlayerBase::MusicCorePlayerBase(int8_t type, MusicCoreEnginePool *enginePool,
					 int maxCap, int *outErr,
					 uint32_t bufSize, uint32_t headerSize)
	: m_type(type),
	  m_slotId(0xFFu),
	  m_enginePool(enginePool),
	  m_dbMgr(NULL),
	  m_pendingOpens(0),
	  m_session(NULL),
	  m_ownerArg(NULL),
	  m_active(0),
	  m_enabledA(1),
	  m_enabledB(1),
	  m_audioPaused(0),
	  m_sessionMode(0),
	  m_priority(-1),
	  m_maxCap(-1),
	  m_customLimit(-1),
	  m_playState(7),
	  m_curTrackA(-1),
	  m_curTrackB(-1),
	  m_metaReady(0),
	  m_metaMutex("SceShellMusicCoreCtrlMetaInf", 0),
	  m_metaMutexPtr(&m_metaMutex),
	  m_orderListMaxCap(maxCap),
	  m_orderList(NULL),
	  m_startTime(0),
	  m_rejList(NULL),
	  m_hasPendingRej(0),
	  m_savedPlayState(7),
	  m_rejStateA(-1),
	  m_rejStateB(-1),
	  m_extraState(0),
	  m_extraFlags(0),
	  m_altExtraFlag(0),
	  m_slotCookie(0)
{
	for (int i = 0; i < 5; ++i)
		m_ownerIds[i] = 0;

	resetPlayerStateData(&m_curState);
	resetPlayerStateData(&m_nextState);

	*outErr = MUSICCORE_ERR_INTERNAL;
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Lock();
	for (int i = 0; i < 3; ++i) {
		m_metaBuf[i].ptr = NULL;
		m_metaBuf[i].size = 0;
	}
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Unlock();

	m_savedPlayState = -1;
	if (m_enginePool == NULL) {
		*outErr = MUSICCORE_ERR_PARAM;
		return;
	}
	uint32_t olSize = ((MusicCoreOrderListFactory::CalcBufferSize(
		static_cast<uint32_t>(m_orderListMaxCap), 2u, 2u, 56u) - 1u) & ~7u) + 480u;
	if (bufSize < olSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	if ((((headerSize - 1u) & ~7u) + 8u) > bufSize) {
		*outErr = MUSICCORE_ERR_NO_MEM;
		return;
	}
	*outErr = 0;
}

/* 0x811DC75A / 0x811DC782 */
MusicCorePlayerBase::~MusicCorePlayerBase()
{
	if (m_orderList != NULL)
		m_orderList->~MusicCoreOrderListFactory();
}

/* 0x81426294 */
uint32_t MusicCorePlayerBase::GetTotalSize() const
{
	return ((MusicCoreOrderListFactory::CalcBufferSize(
		static_cast<uint32_t>(m_orderListMaxCap), 2u, 2u, 56u) - 1u) & ~7u) + 480u;
}

/* 0x811DC7AE */
int MusicCorePlayerBase::BindCallbacks(uint8_t slotId, const MusicCorePlayerCallbacks *cbs,
				       MusicCoreDbMgr *dbMgr, void *ownerArg)
{
	if (cbs->stateCb == NULL || cbs->volumeCb == NULL || cbs->pauseCb == NULL)
		return MUSICCORE_ERR_PARAM;
	m_slotId = slotId;
	m_ownerIds[0] = reinterpret_cast<uint32_t>(cbs->stateCb);
	m_ownerIds[1] = reinterpret_cast<uint32_t>(cbs->volumeCb);
	m_ownerIds[2] = reinterpret_cast<uint32_t>(cbs->errorCb);
	m_ownerIds[3] = reinterpret_cast<uint32_t>(cbs->pauseCb);
	m_ownerIds[4] = reinterpret_cast<uint32_t>(cbs->userArg);
	m_dbMgr = dbMgr;
	m_ownerArg = ownerArg;
	m_pendingOpens = 0;
	return 0;
}

/* 0x811DC7EC */
int MusicCorePlayerBase::UnbindCallbacks()
{
	m_ownerIds[0] = 0;
	m_ownerIds[1] = 0;
	m_ownerIds[2] = 0;
	m_ownerIds[3] = 0;
	m_ownerIds[4] = 0;
	m_dbMgr = NULL;
	m_ownerArg = NULL;
	m_pendingOpens = 0;
	m_slotId = 0xFFu;
	return 0;
}

/* 0x811DC89C */
int musicCorePlayerSetAudioPaused(MusicCorePlayerBase *player, uint8_t paused, uint8_t *ioFlags)
{
	bool wasPlayable = player->IsPlayable();
	player->m_audioPaused = paused;
	if (wasPlayable != player->IsPlayable())
		*ioFlags |= 4u;
	return 0;
}

/* 0x811DCAC8 */
int musicCorePlayerCheckSuspended(MusicCorePlayerBase *player)
{
	if (player->m_session == NULL)
		return 0;
	return (player->m_nextState.stateCode == 6) ? 1 : 0;
}

/* 0x811DCE3E */
int musicCorePlayerStartSession(MusicCorePlayerBase *player, MusicCoreAudioOutput *audioOut,
				uint8_t *ioFlags)
{
	if (player->m_session != NULL)
		return 0;
	MusicCoreStateMgr *sm = static_cast<MusicCoreStateMgr *>(
		musicCoreMalloc(sizeof(MusicCoreStateMgr)));
	if (sm == NULL)
		return MUSICCORE_ERR_NO_MEM;
	new (sm) MusicCoreStateMgr();

	MusicCoreStateMgrCallbacks cbs;
	cbs.cmdResponseCb = reinterpret_cast<void (*)(const void *, void *)>(
		static_cast<uintptr_t>(player->m_ownerIds[1]));
	cbs.eventNotifyCb = reinterpret_cast<int (*)(const void *, void *, int)>(
		static_cast<uintptr_t>(player->m_ownerIds[2]));
	cbs.userArg = player->m_ownerArg;

	int ret = sm->Start(&cbs, audioOut);
	if (ret != 0) {
		sm->~MusicCoreStateMgr();
		musicCoreFree(sm);
		return ret;
	}
	player->m_session = sm;
	player->m_nextState = player->m_curState;
	if (ioFlags != NULL)
		*ioFlags |= 0x10u;
	return 0;
}

/* 0x811DCF7E */
int musicCorePlayerStopSession(MusicCorePlayerBase *player, uint8_t *ioFlags)
{
	if (player->m_session == NULL)
		return 0;
	player->m_session->Stop();
	player->m_session->~MusicCoreStateMgr();
	musicCoreFree(player->m_session);
	player->m_session = NULL;
	if (ioFlags != NULL)
		*ioFlags |= 0x10u;
	return 0;
}

/* 0x811DD210 */
const char *musicCoreGetGlobalTrackTag()
{
	return g_musicCoreLogPathSent == 2 ? g_musicCoreLogPath : NULL;
}

/* 0x811DD23E */
void musicCoreNotifyStatusNow(MusicCorePlayerBase *player)
{
	MusicCoreSlotEventPacket pkt;
	pkt.cmdCode = 0xFFFFu;
	pkt.tagLo = 0;
	pkt.tagHi = 0;
	if (player->m_session != NULL)
		musicCoreCopyQueryState(player, reinterpret_cast<MusicCoreSlotQueryHeader *>(&pkt), &player->m_nextState);
	else
		musicCoreCopyQueryState(player, reinterpret_cast<MusicCoreSlotQueryHeader *>(&pkt), &player->m_curState);

	void (*stateCb)(const void *, void *, int) =
		reinterpret_cast<void (*)(const void *, void *, int)>(
			static_cast<uintptr_t>(player->m_ownerIds[0]));
	if (stateCb != NULL) {
		pkt.slotId = player->m_slotId;
		pkt.playerType = player->m_type;
		pkt.slotCookie = player->m_slotCookie;
		stateCb(&pkt, player->m_ownerArg, 0);
	}
}

/* 0x814262B0 */
void MusicCorePlayerBase::SetSessionMode(uint8_t mode)
{
	m_sessionMode = mode;
}

/* 0x814262B8 */
uint8_t MusicCorePlayerBase::GetSessionMode() const
{
	return m_sessionMode;
}

/* 0x814262C0 */
int MusicCorePlayerBase::GetPriority() const
{
	return m_priority;
}

/* 0x8118F65C */
int MusicCorePlayerBase::GetMaxCap() const
{
	return m_maxCap;
}

/* 0x811DC806 */
int MusicCorePlayerBase::OpenSlot(const MusicCoreOpenSlotReq *req, uint8_t *ioFlags)
{
	if (req == NULL)
		return MUSICCORE_ERR_PARAM;
	int prio = req->priority;
	if (prio == -1)
		prio = m_maxCap;
	m_priority = prio;
	bool wasPlayable = IsPlayable();
	m_active = 1;
	bool nowPlayable = IsPlayable();
	uint8_t flags = *ioFlags;
	if (wasPlayable != nowPlayable)
		flags |= 4u;
	*ioFlags = static_cast<uint8_t>(flags | 0x10u);
	return 0;
}

/* 0x811DC854 */
int MusicCorePlayerBase::CloseSlot(uint8_t *ioFlags)
{
	bool wasPlayable = IsPlayable();
	m_sessionMode = 0;
	m_active = 0;
	m_audioPaused = 0;
	bool nowPlayable = IsPlayable();
	uint8_t flags = *ioFlags;
	if (wasPlayable != nowPlayable) {
		flags |= 4u;
		*ioFlags = flags;
	}
	if (!nowPlayable && m_session == NULL)
		flags |= 8u;
	*ioFlags = static_cast<uint8_t>(flags | 0x10u);
	return 0;
}

/* 0x814262C4 */
int MusicCorePlayerBase::IsActive() const
{
	if (m_active == 1 || m_session != NULL)
		return 1;
	return 0;
}

/* 0x814262D8 */
uint8_t MusicCorePlayerBase::GetActiveFlag() const
{
	return m_active;
}

/* 0x811DC9D0 */
int MusicCorePlayerBase::EnableB(uint8_t *ioFlags)
{
	bool wasPlayable = IsPlayable();
	m_enabledB = 1;
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return 0;
}

/* 0x811DCA00 */
int MusicCorePlayerBase::DisableB(uint8_t *ioFlags)
{
	bool wasPlayable = IsPlayable();
	m_enabledB = 0;
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return 0;
}

/* 0x811DCA30 */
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

/* 0x814262E0 */
bool MusicCorePlayerBase::CanStartSession() const
{
	return CheckCanStart(GetPriorityInfo());
}

/* 0x81426330 */
bool MusicCorePlayerBase::IsPlayable() const
{
	return CheckPlayable(GetPriorityInfo());
}

/* 0x81426380 */
uint8_t MusicCorePlayerBase::IsMetaReady() const
{
	return m_metaReady;
}

/* 0x811DECEC */
int MusicCorePlayerBase::GetMeta(MusicCoreMetaBufDesc *desc)
{
	if (desc == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Lock();
	for (int i = 0; i < 3; ++i) {
		if (desc->entries[i].ptr != NULL && desc->entries[i].size != 0)
			*static_cast<uint8_t *>(desc->entries[i].ptr) = 0;
	}
	if (m_metaMutexPtr != NULL)
		m_metaMutexPtr->Unlock();
	return 0;
}

/* 0x811DD22C */
uint8_t MusicCorePlayerBase::GetPowerTickFlag() const
{
	return m_extraFlags;
}

/* 0x811DD232 */
void MusicCorePlayerBase::SetPowerTickFlag(uint8_t val)
{
	m_extraFlags = val;
}

/* 0x811DD238 */
uint8_t MusicCorePlayerBase::GetAutoSuspendFlag() const
{
	return m_altExtraFlag;
}

/* 0x81426390 */
uint8_t MusicCorePlayerBase::GetExtraFlag() const
{
	return (m_extraState <= 0) ? 1 : 0;
}

/* 0x811DD2B0 */
int MusicCorePlayerBase::HandleCmdEnableA(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3102u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	m_enabledA = 1;
	bool nowPlayable = IsPlayable();
	uint8_t flags = *ioFlags;
	if (wasPlayable != nowPlayable)
		flags |= 4u;
	*ioFlags = static_cast<uint8_t>(flags | 0x10u);
	return 0;
}

/* 0x811DD2FA */
int MusicCorePlayerBase::HandleCmdDisableA(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3103u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	m_enabledA = 0;
	bool nowPlayable = IsPlayable();
	uint8_t flags = *ioFlags;
	if (wasPlayable != nowPlayable) {
		flags |= 4u;
		*ioFlags = flags;
	}
	if (!nowPlayable && m_session == NULL)
		flags |= 8u;
	*ioFlags = static_cast<uint8_t>(flags | 0x10u);
	return 0;
}

/* 0x811DD350 */
int MusicCorePlayerBase::HandleCmdStop(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3105u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_session == NULL) {
		*ioFlags |= 0x10u;
		return 0;
	}
	typedef int (*StopFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
	StopFn fn = reinterpret_cast<StopFn>(vtbl[19]); /* +0x4C */
	int ret = fn(m_session, cmd->tagLo, cmd->tagHi, 0);
	*ioFlags &= ~0x10u;
	return ret;
}

/* 0x811DD3C4 */
int MusicCorePlayerBase::HandleCmdPlay(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x310Au || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	const MusicCoreIntPayload *pl = static_cast<const MusicCoreIntPayload *>(cmd->payload);
	int ret = 0;
	if (m_session != NULL) {
		typedef int (*PlayFn)(MusicCoreActiveSession *, int, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		PlayFn fn = reinterpret_cast<PlayFn>(vtbl[14]); /* +0x38 */
		ret = fn(m_session, pl->value, cmd->tagLo, cmd->tagHi, 0);
		if (ret != 0)
			return ret;
		*ioFlags &= ~0x10u;
		m_playState = 4;
	} else {
		if (m_pendingOpens == 0) {
			if (m_curState.mediaSource != NULL) {
				m_audioPaused = 1;
				ret = 0;
			} else {
				ret = MUSICCORE_ERR_NO_MEDIA;
			}
		}
		*ioFlags |= 0x10u;
		if (ret == 0) {
			m_curTrackB = pl->value;
			m_playState = 4;
		}
	}
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DD4AC */
int MusicCorePlayerBase::HandleCmdPause(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x310Bu || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	const MusicCorePausePayload *pl = static_cast<const MusicCorePausePayload *>(cmd->payload);
	m_savedPlayState = -1;
	int ret = 0;
	if (m_session != NULL) {
		typedef int (*PauseFn)(MusicCoreActiveSession *, uint8_t, int, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		PauseFn fn = reinterpret_cast<PauseFn>(vtbl[15]); /* +0x3C */
		ret = fn(m_session, pl->pauseFlag, pl->pauseParam, cmd->tagLo, cmd->tagHi, 0);
		if (ret == 0) {
			*ioFlags &= ~0x10u;
			m_playState = 7;
		}
	} else {
		m_audioPaused = 0;
		if (pl->pauseFlag == 1)
			m_curState.paramA = 0;
		m_curTrackB = pl->pauseParam;
		*ioFlags |= 0x10u;
		m_playState = 7;
	}
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DD55E */
int MusicCorePlayerBase::HandleCmdSuspend(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x310Cu || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	int ret = 0;
	if (m_session != NULL) {
		typedef int (*SuspendFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		SuspendFn fn = reinterpret_cast<SuspendFn>(vtbl[16]); /* +0x40 */
		ret = fn(m_session, cmd->tagLo, cmd->tagHi, 0);
		if (ret != 0)
			return ret;
		*ioFlags &= ~0x10u;
	} else {
		m_audioPaused = 0;
		*ioFlags |= 0x10u;
	}
	m_playState = 5;
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DD60A */
int MusicCorePlayerBase::ApplyPlayParamOffline(uint32_t tagLo, uint32_t tagHi,
					       const int *params, uint8_t *ioFlags)
{
	if (params == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (params[1] != (int)0x80000000u)
		m_curState.shuffleMode = params[1];
	if (params[2] != -2)
		m_curState.loopCount = params[2];
	if (params[3] != -2)
		m_curState.repeatMode = params[3];

	int ret = 0;
	if (params[0] == -1) {
		if (params[4] != -2) {
			uint32_t startVal = static_cast<uint32_t>(m_curState.paramB);
			uint32_t endVal = static_cast<uint32_t>(m_curState.paramC);
			uint32_t posVal = static_cast<uint32_t>(m_curState.paramA);
			musicCoreClampPlayRange(
				static_cast<uint32_t>(m_curState.loopCount),
				static_cast<uint32_t>(m_curState.repeatMode),
				static_cast<uint32_t>(params[4]),
				static_cast<uint32_t>(m_curState.mediaFlags),
				m_curState.shuffleMode,
				&startVal, &endVal, &posVal);
			m_curState.paramB = static_cast<int>(startVal);
			m_curState.paramC = static_cast<int>(endVal);
			m_curState.paramA = static_cast<int>(posVal);
		}
		*ioFlags |= 0x10u;
	} else {
		ret = m_dbMgr->PostCmdSetTrackParams(
			reinterpret_cast<int>(m_curState.mediaSource),
			params[0],
			static_cast<int>(m_curState.durationUs),
			static_cast<int>(m_curState.durationUs >> 32),
			static_cast<int>(m_curState.positionUs),
			static_cast<int>(m_curState.positionUs >> 32),
			m_curState.playParamA,
			m_curState.shuffleMode,
			0,
			params[4],
			m_curState.playParamB,
			0,
			0,
			makeDbTagFromPair(tagLo, tagHi),
			0);
		if (ret == 0) {
			*ioFlags &= ~0x10u;
			++m_extraState;
		}
	}
	return ret;
}

/* 0x811DD728 */
int MusicCorePlayerBase::ApplyPlayParam(const int *params, int trickArg,
					uint32_t tagLo, uint32_t tagHi,
					uint8_t *ioFlags, uint8_t isTrick, uint8_t urgent)
{
	if (params == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (params[1] == (int)0x80000000u || params[1] == 1) {
		if (params[1] == 1)
			m_savedPlayState = -1;
	} else {
		m_savedPlayState = m_playState;
	}

	int ret;
	if (m_session != NULL) {
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		if (isTrick == 1) {
			typedef int (*TrickFn)(MusicCoreActiveSession *, const int *, int,
					       uint32_t, uint32_t, uint8_t);
			TrickFn fn = reinterpret_cast<TrickFn>(vtbl[24]); /* +0x60 */
			ret = fn(m_session, params, trickArg, tagLo, tagHi, urgent);
		} else {
			typedef int (*SetParamFn)(MusicCoreActiveSession *, const int *,
						  uint32_t, uint32_t, uint8_t);
			SetParamFn fn = reinterpret_cast<SetParamFn>(vtbl[13]); /* +0x34 */
			ret = fn(m_session, params, tagLo, tagHi, urgent);
		}
		if (ret == 0)
			*ioFlags &= ~0x10u;
		return ret;
	}

	if (m_curState.mediaSource == NULL && m_pendingOpens == 0)
		return MUSICCORE_ERR_NO_MEDIA;

	ret = ApplyPlayParamOffline(tagLo, tagHi, params, ioFlags);
	if (ret == 0 && isTrick == 1) {
		if (m_pendingOpens == 0 && m_curState.mediaSource != NULL)
			m_audioPaused = 1;
		m_curTrackB = trickArg;
		m_playState = 4;
	}
	return ret;
}

/* 0x811DD7F4 */
int MusicCorePlayerBase::HandleCmdSetPlayParam(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x310Du || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCorePlayParamPayload *pl = static_cast<const MusicCorePlayParamPayload *>(cmd->payload);
	return ApplyPlayParam(pl->params, -1, cmd->tagLo, cmd->tagHi, ioFlags, 0, 0);
}

/* 0x811DD82E */
int MusicCorePlayerBase::HandleCmdSetRepeat(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x310Eu || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCoreIntPayload *pl = static_cast<const MusicCoreIntPayload *>(cmd->payload);
	if (m_session != NULL) {
		typedef int (*SetRepeatFn)(MusicCoreActiveSession *, int, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		SetRepeatFn fn = reinterpret_cast<SetRepeatFn>(vtbl[17]); /* +0x44 */
		int ret = fn(m_session, pl->value, cmd->tagLo, cmd->tagHi, 0);
		*ioFlags &= ~0x10u;
		return ret;
	}
	m_curState.playParamA = pl->value;
	*ioFlags |= 0x10u;
	return 0;
}

/* 0x811DD8B8 */
int MusicCorePlayerBase::HandleCmdSetShuffle(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x310Fu || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreIntPayload *pl = static_cast<const MusicCoreIntPayload *>(cmd->payload);
	m_startTime = pl->value;
	if (m_session != NULL) {
		typedef int (*SetShuffleFn)(MusicCoreActiveSession *, int, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		SetShuffleFn fn = reinterpret_cast<SetShuffleFn>(vtbl[18]); /* +0x48 */
		int ret = fn(m_session, pl->value, cmd->tagLo, cmd->tagHi, 0);
		*ioFlags &= ~0x10u;
		return ret;
	}
	*ioFlags |= 0x10u;
	int ret = 0;
	if (m_curState.mediaSource != NULL) {
		ret = m_dbMgr->PostCmdSetTrackParams(
			reinterpret_cast<int>(m_curState.mediaSource),
			-1,
			static_cast<int>(m_curState.durationUs),
			static_cast<int>(m_curState.durationUs >> 32),
			static_cast<int>(m_curState.positionUs),
			static_cast<int>(m_curState.positionUs >> 32),
			m_curState.playParamA,
			m_curState.shuffleMode,
			0,
			-2,
			pl->value,
			0,
			0,
			makeDbTagFromPair(cmd->tagLo, cmd->tagHi),
			0);
		if (ret == 0) {
			*ioFlags &= ~0x10u;
			++m_extraState;
		}
	}
	return ret;
}

/* 0x811DD9DC */
int MusicCorePlayerBase::HandleCmdLoadTrack(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = 0;
	if (cmd->cmdCode != 0x3111u || cmd->payload == NULL) {
		ret = MUSICCORE_ERR_PARAM;
	} else if (m_enginePool == NULL || m_dbMgr == NULL) {
		ret = MUSICCORE_ERR_INTERNAL;
	} else {
		if (m_type == 1 && g_musicCoreLogPathSent == 0) {
			g_musicCoreLogPathSent = 1;
			m_dbMgr->PostCmdSetLogPath(g_musicCoreLogPath, 0x401u,
						   makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
		}
		const MusicCoreLoadTrackPayload *pl =
			static_cast<const MusicCoreLoadTrackPayload *>(cmd->payload);
		if (pl == NULL) {
			ret = MUSICCORE_ERR_PARAM;
		} else {
			if (pl->shuffleMode == 1 || m_startTime != 0) {
				uint64_t now = 0;
				sceKernelGetSystemTime(&now);
				m_startTime = (now == 0) ? 0x016BCB64 : static_cast<int>(now);
			} else if (pl->shuffleMode != 0) {
				m_startTime = (m_session != NULL)
					? m_nextState.playParamB : m_curState.playParamB;
			} else {
				m_startTime = 0;
			}

			ret = m_dbMgr->PostCmdPrepare(m_startTime,
						      makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
			if (ret == 0) {
				if (m_session != NULL && pl->playFlag != 1) {
					typedef int (*LoadFn)(MusicCoreActiveSession *, void *,
							      uint32_t, uint32_t, int, int, int, int);
					void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
					LoadFn fn = reinterpret_cast<LoadFn>(vtbl[20]); /* +0x50 */
					ret = fn(m_session, NULL, cmd->tagLo, cmd->tagHi,
						 m_startTime, 0, 1, 0);
				}
				if (ret == 0) {
					ret = m_dbMgr->PostCmdOpenTrack(
						2,
						reinterpret_cast<int>(pl->rejList),
						m_startTime,
						makeDbTagFromPair(cmd->tagLo, cmd->tagHi),
						0,
						pl->playFlag,
						m_orderList);
				}
				if (ret != 0) {
					m_enginePool->FreeRejList(
						static_cast<MusicCoreRejList *>(pl->rejList));
				} else {
					++m_pendingOpens;
					if (pl->playFlag == 1)
						m_playState = 4;
					else if (pl->playFlag == 2)
						m_playState = 7;
					*ioFlags &= ~0x10u;
				}
			}
		}
	}
	if (ret != 0 && m_customLimit > 0)
		--m_customLimit;
	return ret;
}

/* 0x811DDBE8 */
int MusicCorePlayerBase::HandleCmdLoadUri(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	int ret = 0;
	if (cmd->cmdCode != 0x3112u || cmd->payload == NULL) {
		ret = MUSICCORE_ERR_PARAM;
	} else if (m_enginePool == NULL || m_dbMgr == NULL) {
		ret = MUSICCORE_ERR_INTERNAL;
	} else {
		if (m_type == 1 && g_musicCoreLogPathSent == 0) {
			g_musicCoreLogPathSent = 1;
			m_dbMgr->PostCmdSetLogPath(g_musicCoreLogPath, 0x401u,
						   makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
		}
		const MusicCoreLoadTrackPayload *pl =
			static_cast<const MusicCoreLoadTrackPayload *>(cmd->payload);
		if (pl == NULL) {
			ret = MUSICCORE_ERR_PARAM;
		} else {
			if (m_session != NULL) {
				typedef int (*LoadFn)(MusicCoreActiveSession *, void *,
						      uint32_t, uint32_t, int, int, int, int);
				void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
				LoadFn fn = reinterpret_cast<LoadFn>(vtbl[20]); /* +0x50 */
				ret = fn(m_session, NULL, cmd->tagLo, cmd->tagHi,
					 m_curState.playParamB, 0, 1, 0);
				if (ret != 0) {
					m_enginePool->FreeRejList(
						static_cast<MusicCoreRejList *>(pl->rejList));
				}
			} else {
				m_curState.mediaFormat = pl->uriFlags;
				*ioFlags |= 0x10u;
			}
			if (ret == 0) {
				ret = m_dbMgr->PostCmdOpenTrack(
					1,
					reinterpret_cast<int>(pl->rejList),
					m_curState.playParamB,
					makeDbTagFromPair(cmd->tagLo, cmd->tagHi),
					0,
					-1,
					m_orderList);
				if (ret != 0) {
					m_enginePool->FreeRejList(
						static_cast<MusicCoreRejList *>(pl->rejList));
				} else {
					++m_pendingOpens;
					*ioFlags &= ~0x10u;
				}
			}
		}
	}
	if (ret != 0 && m_customLimit > 0)
		--m_customLimit;
	return ret;
}

/* 0x811DDD5E */
int MusicCorePlayerBase::HandleCmdSetLogPath(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3113u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_enginePool == NULL || m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (m_type == 1 && g_musicCoreLogPathSent == 0) {
		g_musicCoreLogPathSent = 1;
		m_dbMgr->PostCmdSetLogPath(g_musicCoreLogPath, 0x401u,
					   makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
	}
	if (cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	*ioFlags &= ~0x10u;
	return 0;
}

/* 0x811DDDF6 */
int MusicCorePlayerBase::HandleCmdResetTrack(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)cmd;
	(void)ioFlags;
	return MUSICCORE_ERR_PARAM;
}

/* 0x811DDDFE */
int MusicCorePlayerBase::HandleCmdSetVolume(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3114u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCoreVolumePayload *pl = static_cast<const MusicCoreVolumePayload *>(cmd->payload);
	if (m_session != NULL) {
		typedef int (*SetVolFn)(MusicCoreActiveSession *, int, int,
					uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		SetVolFn fn = reinterpret_cast<SetVolFn>(vtbl[21]); /* +0x54 */
		int ret = fn(m_session, pl->volume, pl->fade, cmd->tagLo, cmd->tagHi, 0);
		*ioFlags &= ~0x10u;
		return ret;
	}
	m_curState.volume = pl->volume;
	*ioFlags |= 0x10u;
	return 0;
}

/* 0x811DDE70 */
int MusicCorePlayerBase::HandleCmdSetEffect(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3115u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCoreEffectPayload *pl = static_cast<const MusicCoreEffectPayload *>(cmd->payload);
	if (m_session != NULL) {
		typedef int (*SetEffectFn)(MusicCoreActiveSession *, int, int, int, int,
					   uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		SetEffectFn fn = reinterpret_cast<SetEffectFn>(vtbl[22]); /* +0x58 */
		int ret = fn(m_session, pl->paramA, pl->paramB, pl->paramC, pl->paramD,
			     cmd->tagLo, cmd->tagHi, 0);
		if (ret == 0)
			*ioFlags &= ~0x10u;
		return ret;
	}
	m_curState.panLevel = pl->paramA;
	m_curState.fadeLevel = pl->paramB;
	m_curState.sampleRate = pl->paramC;
	m_curState.channels = pl->paramD;
	*ioFlags |= 0x10u;
	return 0;
}

/* 0x811DDF2E */
int MusicCorePlayerBase::HandleCmdSetEq(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3116u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCoreIntPayload *pl = static_cast<const MusicCoreIntPayload *>(cmd->payload);
	if (m_session != NULL) {
		typedef int (*SetEqFn)(MusicCoreActiveSession *, int, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		SetEqFn fn = reinterpret_cast<SetEqFn>(vtbl[23]); /* +0x5C */
		int ret = fn(m_session, pl->value, cmd->tagLo, cmd->tagHi, 0);
		if (ret == 0)
			*ioFlags &= ~0x10u;
		return ret;
	}
	m_curState.bitrate = pl->value;
	*ioFlags |= 0x10u;
	return 0;
}

/* 0x811DDFBC */
int MusicCorePlayerBase::HandleCmdTrickPlay(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3117u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	const MusicCorePlayParamPayload *pl = static_cast<const MusicCorePlayParamPayload *>(cmd->payload);
	int ret = ApplyPlayParam(pl->params, pl->trickArg, cmd->tagLo, cmd->tagHi, ioFlags, 1, 0);
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DE026 */
int MusicCorePlayerBase::HandleCmdReleaseAudio(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3118u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	*ioFlags |= 0x10u;
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return 0;
}

/* 0x811DE070 */
int MusicCorePlayerBase::HandleCmdResume(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3119u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	int ret = ResumePlayback(cmd->tagLo, cmd->tagHi, ioFlags);
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DE0F2 */
int MusicCorePlayerBase::HandleCmdFlushLog(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x311Bu || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_type == 1) {
		g_musicCoreLogPathSent = 1;
		m_dbMgr->PostCmdSetLogPath(g_musicCoreLogPath, 0x401u,
					   makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
	}
	return 0;
}

/* 0x811DE144 */
void MusicCorePlayerBase::ClearMatchingRejList(void *mediaSource)
{
	if (mediaSource == NULL)
		return;
	MusicCoreRejList *rej = queryMediaSourceRejList(mediaSource);
	if (rej != NULL && m_rejList != NULL && rej->m_id == m_rejList->m_id) {
		m_hasPendingRej = 0;
		m_rejList = NULL;
	}
}

/* 0x811DE170 */
int MusicCorePlayerBase::HandleSessionEvent(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3200u)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreSessionEventPayload *pl =
		static_cast<const MusicCoreSessionEventPayload *>(cmd->payload);
	if (pl == NULL)
		return MUSICCORE_ERR_PARAM;

	bool wasPlayable = IsPlayable();
	int ret = 0;
	if ((pl->tagHiLo & 0x8000u) == 0)
		*ioFlags |= 0x10u;

	uint16_t ev = pl->eventCode;
	switch (ev) {
	case 0x1102u:
		ioFlags[1] |= 1u;
		break;
	case 0x1105u:
		if (pl->resultCode != 0) {
			m_audioPaused = 0;
			m_playState = 7;
		}
		break;
	case 0x1106u:
		if (pl->resultCode == 0 && pl->state.headerTag == 7) {
			if (m_playState == 7 || m_playState == 5)
				m_audioPaused = 0;
		}
		break;
	case 0x110Fu: {
		uint8_t flags = static_cast<uint8_t>((*ioFlags & 0x7Fu) | ((pl->extraFlag & 1u) << 7));
		*ioFlags = flags;
		if (m_metaReady == 1) {
			if (pl->resultCode != 0 || pl->state.headerTag != 6) {
				*ioFlags = static_cast<uint8_t>(flags | 0x40u);
				m_metaReady = 0;
			} else {
				*ioFlags = static_cast<uint8_t>(flags & ~0x40u);
				m_metaReady = 1;
			}
		}
		break;
	}
	case 0x1111u:
	case 0x1112u:
		if (pl->resultCode != 0 && pl->state.errorDetail != 4) {
			m_savedPlayState = -1;
			m_audioPaused = 0;
			m_playState = 7;
		}
		break;
	case 0x1201u: {
		uint8_t restart = 0;
		OnSessionStateChange(pl->state.speedMode, ioFlags, &restart);
		if (restart == 1 && m_session != NULL) {
			typedef int (*PlayFn)(MusicCoreActiveSession *, int, uint32_t, uint32_t, uint8_t);
			void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
			PlayFn fn = reinterpret_cast<PlayFn>(vtbl[14]); /* +0x38 */
			uint32_t tagHi = static_cast<uint32_t>(pl->tagHiLo) |
					 (static_cast<uint32_t>(pl->tagHiCmd) << 16);
			ret = fn(m_session, -1, pl->tagLo, tagHi, 1);
		}
		if (m_metaReady == 1) {
			uint8_t flags = static_cast<uint8_t>(*ioFlags | 0x40u);
			if (pl->tagHiCmd == 0x8108u)
				*ioFlags = static_cast<uint8_t>(flags | 0x80u);
			else
				*ioFlags = static_cast<uint8_t>(flags & ~0x80u);
			m_metaReady = 0;
		}
		break;
	}
	case 0x1204u:
		if (pl->state.errorDetail != 0) {
			uint8_t restartReq = 0;
			OnSessionStateChange(pl->state.speedMode, ioFlags, &restartReq);
		}
		break;
	case 0x1205u: {
		if (m_curState.mediaSource != NULL) {
			ClearMatchingRejList(m_curState.mediaSource);
			void *oldSrc = m_curState.mediaSource;
			m_curState.mediaSource = NULL;
			ret = m_dbMgr->PostCmdCloseTrack(
				reinterpret_cast<int>(oldSrc),
				makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
		}
		m_curState = m_nextState;
		resetPlayerStateData(&m_nextState);
		if (m_active == 0) {
			if (m_curState.mediaSource != NULL) {
				ClearMatchingRejList(m_curState.mediaSource);
				void *oldSrc = m_curState.mediaSource;
				m_curState.mediaSource = NULL;
				ret = m_dbMgr->PostCmdCloseTrack(
					reinterpret_cast<int>(oldSrc),
					makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
			}
			resetPlayerStateData(&m_curState);
			m_playState = 7;
			m_curTrackA = -1;
			m_curTrackB = -1;
		}
		m_session = NULL;
		if (m_extraState > 0)
			--m_extraState;
		if (pl->resultCode == 0)
			*ioFlags |= 8u;
		break;
	}
	default:
		break;
	}

	if (m_session != NULL) {
		m_nextState = pl->state;
		if (m_nextState.errorDetail != 0)
			m_nextState.errorDetail = 0;
	}

	int dirty = 0;
	if ((*ioFlags & 0x10u) != 0) {
		*ioFlags &= ~0x10u;
		dirty = 1;
	}
	musicCoreNotifyVolumePos(this);

	MusicCoreSlotEventPacket pkt;
	pkt.slotId = m_slotId;
	pkt.playerType = m_type;
	pkt.slotCookie = m_slotCookie;
	pkt.cmdCode = pl->tagHiCmd;
	pkt.tagLo = pl->tagLo;
	pkt.tagHi = static_cast<uint32_t>(pl->resultCode);
	musicCoreCopyQueryState(this, reinterpret_cast<MusicCoreSlotQueryHeader *>(&pkt),
				(m_session != NULL) ? &pl->state : &m_curState);
	typedef void (*StateCb)(const void *, void *, int);
	StateCb cb = reinterpret_cast<StateCb>(m_ownerIds[0]);
	if (cb != NULL)
		cb(&pkt, reinterpret_cast<void *>(m_ownerIds[4]), dirty);

	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DE7CC */
int MusicCorePlayerBase::HandleSessionNotify1(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x3201u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_session == NULL)
		return 0;
	typedef int (*NotifyFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
	NotifyFn fn = reinterpret_cast<NotifyFn>(vtbl[26]); /* +0x68 */
	return fn(m_session, cmd->tagLo, cmd->tagHi, 1);
}

/* 0x811DE824 */
int MusicCorePlayerBase::HandleSessionNotify3(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x3203u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	const MusicCoreSessionEventPayload *pl =
		static_cast<const MusicCoreSessionEventPayload *>(cmd->payload);
	if (pl->state.positionUs != -1) {
		m_nextState.durationUs = pl->state.positionUs;
		m_nextState.positionUs = pl->state.seekTargetUs;
		m_nextState.codecFlags = pl->state.paramB;
		m_nextState.paramA = pl->state.paramC;
		m_nextState.paramB = pl->state.mediaFlags;
		m_nextState.paramC = pl->state.codecExtra[0];
		m_nextState.mediaFlags = pl->state.codecExtra[1];
		m_nextState.codecExtra[0] = pl->state.codecExtra[2];
		m_nextState.codecExtra[1] = pl->state.codecExtra[3];
		m_nextState.codecExtra[2] = reinterpret_cast<int>(pl->state.mediaSource);
		m_nextState.codecExtra[3] = pl->state.playParamA;
		m_nextState.eqMode = pl->state.speedMode;
		m_nextState.shuffleMode = pl->state.fadeLevel;
	}
	if (m_session == NULL)
		return 0;
	typedef int (*NotifyFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
	NotifyFn fn = reinterpret_cast<NotifyFn>(vtbl[28]); /* +0x70 */
	return fn(m_session, cmd->tagLo, cmd->tagHi, 1);
}

/* 0x811DE902 */
int MusicCorePlayerBase::HandleSessionNotify4(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3204u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	bool wasPlayable = IsPlayable();
	const MusicCoreSessionNotify4Payload *pl =
		static_cast<const MusicCoreSessionNotify4Payload *>(cmd->payload);
	int ret = 0;
	if (m_session != NULL) {
		typedef int (*Notify4Fn)(MusicCoreActiveSession *, int, uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		Notify4Fn fn = reinterpret_cast<Notify4Fn>(vtbl[27]); /* +0x6C */
		ret = fn(m_session, pl->arg, cmd->tagLo, cmd->tagHi, 1);
		if (ret != 0)
			return ret;
	} else {
		typedef int (*PauseCb)(const void *, void *);
		PauseCb cb = reinterpret_cast<PauseCb>(m_ownerIds[3]);
		if (cb != NULL) {
			MusicCorePauseNotifyPacket pkt;
			pkt.slotId = m_slotId;
			pkt.playerType = m_type;
			pkt.arg = pl->arg;
			cb(&pkt, reinterpret_cast<void *>(m_ownerIds[4]));
		}
		m_audioPaused = 0;
		m_playState = 7;
	}
	if (wasPlayable != IsPlayable())
		*ioFlags |= 4u;
	return ret;
}

/* 0x811DE9D2 */
int MusicCorePlayerBase::HandleSessionNotify5(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x3205u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_session == NULL)
		return 0;
	typedef int (*NotifyFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
	NotifyFn fn = reinterpret_cast<NotifyFn>(vtbl[29]); /* +0x74 */
	return fn(m_session, cmd->tagLo, cmd->tagHi, 1);
}

/* 0x811DEA2A */
int MusicCorePlayerBase::HandleSessionNotify6(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x3206u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_session == NULL)
		return 0;
	typedef int (*NotifyFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
	void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
	NotifyFn fn = reinterpret_cast<NotifyFn>(vtbl[30]); /* +0x78 */
	return fn(m_session, cmd->tagLo, cmd->tagHi, 1);
}

/* 0x811DEA82 */
int MusicCorePlayerBase::HandleSessionReject(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	(void)ioFlags;
	if (cmd->cmdCode != 0x3207u || cmd->payload == NULL)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	const MusicCoreSessionRejectPayload *pl =
		static_cast<const MusicCoreSessionRejectPayload *>(cmd->payload);
	int ret = 0;

	if (pl->oldTrack != NULL) {
		if (pl->oldDecLimit == 1) {
			if (m_customLimit > 0)
				--m_customLimit;
			if (m_customLimit == 0)
				m_customLimit = -1;
		}
		ClearMatchingRejList(pl->oldTrack);
		if (m_curState.mediaSource == pl->oldTrack)
			m_curState.mediaSource = NULL;
		ret = m_dbMgr->PostCmdCloseTrack(
			reinterpret_cast<int>(pl->oldTrack),
			makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
	}

	if (pl->hasNewTrack == 1) {
		if (pl->decCustomLimit == 1 && m_customLimit > 0)
			--m_customLimit;
		if (pl->newTrack != NULL) {
			m_rejList = queryMediaSourceRejList(pl->newTrack);
			if (m_rejList != NULL)
				m_hasPendingRej = 1;
		}
		typedef void (*ErrCb)(int, const char *, const void *, void *);
		ErrCb cb = reinterpret_cast<ErrCb>(m_ownerIds[2]);
		int errRet = MUSICCORE_ERR_INTERNAL;
		if (cb != NULL) {
			if (pl->newTrack == NULL) {
				errRet = MUSICCORE_ERR_PARAM;
			} else {
				MusicCoreRejList *rej = queryMediaSourceRejList(pl->newTrack);
				if (rej != NULL) {
					MusicCoreRejNode *node = rej->GetAt(0);
					char fmtBuf[0x828];
					int kind = 4;
					errRet = musicCoreFormatRejNode(
						this, fmtBuf, &kind,
						reinterpret_cast<const MusicCoreRejNodeData *>(node),
						&pl->state);
					if (errRet == 0) {
						MusicCoreSlotEventPacket pkt;
						pkt.slotId = m_slotId;
						pkt.playerType = m_type;
						pkt.slotCookie = m_slotCookie;
						pkt.cmdCode = static_cast<uint16_t>(pl->tagHi >> 16);
						pkt.tagLo = pl->tagLo;
						pkt.tagHi = 0;
						musicCoreCopyQueryState(
							this,
							reinterpret_cast<MusicCoreSlotQueryHeader *>(&pkt),
							&pl->state);
						cb(kind, fmtBuf, &pkt, reinterpret_cast<void *>(m_ownerIds[4]));
					}
				}
			}
		}
		ret = (errRet != 0) ? 0 : 0;
	}
	return ret;
}

/* 0x811DEC64 */
int MusicCorePlayerBase::OnSessionStateChange(int reason, uint8_t *ioFlags, uint8_t *outRestart)
{
	(void)ioFlags;
	if (reason == 3 || reason == 4 || reason == 5) {
		if (m_playState != 7 && m_playState != 5)
			return 0;
	} else if (reason == 7) {
		if (m_savedPlayState == 4) {
			*outRestart = 1;
			return 0;
		}
	} else if (reason != 1 && reason != 2 && reason != 6) {
		return 0;
	}

	typedef int (*PauseCb)(const void *, void *);
	PauseCb cb = reinterpret_cast<PauseCb>(m_ownerIds[3]);
	if (cb != NULL) {
		MusicCorePauseNotifyPacket pkt;
		pkt.slotId = m_slotId;
		pkt.playerType = m_type;
		pkt.arg = 0;
		cb(&pkt, reinterpret_cast<void *>(m_ownerIds[4]));
	}
	m_audioPaused = 0;
	m_playState = 7;
	return 0;
}

/* 0x811DED3E */
int MusicCorePlayerBase::HandleDbEvent(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	if (cmd->cmdCode != 0x3400u)
		return MUSICCORE_ERR_PARAM;
	if (m_dbMgr == NULL)
		return MUSICCORE_ERR_INTERNAL;
	MusicCoreDbEventPayload *pl = static_cast<MusicCoreDbEventPayload *>(cmd->payload);
	if (pl == NULL)
		return MUSICCORE_ERR_PARAM;

	if ((pl->tagHiLo & 0x8000u) == 0)
		*ioFlags |= 0x10u;

	int ret = 0;
	uint16_t ev = pl->eventCode;
	uint32_t plTagHi = static_cast<uint32_t>(pl->tagHiLo) |
			   (static_cast<uint32_t>(pl->tagHiCmd) << 16);

	if (ev == 0x2100u) {
		if (pl->resultCode != 0) {
			if (pl->rejList != NULL && m_enginePool != NULL) {
				m_enginePool->FreeRejList(
					static_cast<MusicCoreRejList *>(pl->rejList));
				pl->rejList = NULL;
			}
			if (m_customLimit > 0)
				--m_customLimit;
		}
		if (m_session != NULL) {
			if (m_pendingOpens != 0)
				--m_pendingOpens;
			int isUrgent = ((pl->tagHiLo & 0x8000u) != 0) ? 1 : 0;
			void *trackArg = (pl->resultCode == 0) ? pl->trackObj : NULL;
			void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
			if (pl->openPlayMode == 1 && m_playState == 4) {
				typedef int (*LoadPlayFn)(MusicCoreActiveSession *, void *,
							  uint32_t, uint32_t, int, int);
				LoadPlayFn fn = reinterpret_cast<LoadPlayFn>(vtbl[25]); /* +0x64 */
				ret = fn(m_session, trackArg, pl->tagLo, plTagHi,
					 m_startTime, isUrgent);
			} else {
				typedef int (*LoadFn)(MusicCoreActiveSession *, void *,
						      uint32_t, uint32_t, int, int, int, int);
				LoadFn fn = reinterpret_cast<LoadFn>(vtbl[20]); /* +0x50 */
				int flagB = (pl->openPlayMode == 2 && m_playState != 4) ? 1 : 0;
				ret = fn(m_session, trackArg, pl->tagLo, plTagHi,
					 m_startTime, isUrgent, 0, flagB);
			}
			if (ret != 0) {
				if (pl->trackObj != NULL) {
					ClearMatchingRejList(pl->trackObj);
					if (m_curState.mediaSource == pl->trackObj)
						m_curState.mediaSource = NULL;
					m_dbMgr->PostCmdCloseTrack(
						reinterpret_cast<int>(pl->trackObj),
						makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
				}
				if (m_customLimit > 0)
					--m_customLimit;
			} else {
				*ioFlags &= ~0x10u;
			}
		} else {
			ret = pl->resultCode;
			if (ret == 0 && pl->trackObj != NULL) {
				int64_t durUs = queryMediaSourceDurationUs(pl->trackObj);
				ret = m_dbMgr->PostCmdSetTrackParams(
					reinterpret_cast<int>(pl->trackObj),
					-2,
					static_cast<int>(durUs),
					static_cast<int>(durUs >> 32),
					-1,
					-1,
					m_curState.playParamA,
					m_curState.shuffleMode,
					1,
					-1,
					m_startTime,
					0,
					0,
					makeDbTagFromPair(pl->tagLo, plTagHi),
					0);
				if (ret != 0) {
					ClearMatchingRejList(pl->trackObj);
					if (m_curState.mediaSource == pl->trackObj)
						m_curState.mediaSource = NULL;
					m_dbMgr->PostCmdCloseTrack(
						reinterpret_cast<int>(pl->trackObj),
						makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
				} else {
					*ioFlags &= ~0x10u;
					++m_extraState;
				}
			}
			if (ret != 0) {
				if (m_pendingOpens != 0)
					--m_pendingOpens;
				if (m_pendingOpens == 0 && m_curState.mediaSource == NULL)
					m_playState = 7;
				if (m_customLimit > 0)
					--m_customLimit;
			}
		}
	} else if (ev == 0x2101u) {
		if (pl->resultCode == 0 && pl->rejList != NULL && m_enginePool != NULL) {
			void *rej = pl->rejList;
			pl->rejList = NULL;
			m_enginePool->FreeRejList(static_cast<MusicCoreRejList *>(rej));
		}
	} else if (ev == 0x2102u) {
		if (m_extraState > 0)
			--m_extraState;
		if (m_session != NULL) {
			if ((pl->seekFlags >> 16) == 0xFFFCu) {
				m_metaReady = 1;
				typedef int (*ResetFn)(MusicCoreActiveSession *, uint32_t, uint32_t, uint8_t);
				void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
				ResetFn fn = reinterpret_cast<ResetFn>(vtbl[32]); /* +0x80 */
				ret = fn(m_session, cmd->tagLo, cmd->tagHi, 1);
				if (ret != 0) {
					uint8_t flags = static_cast<uint8_t>(*ioFlags | 0x40u);
					if ((pl->seekFlags & 0xFFFFu) != 0)
						*ioFlags = static_cast<uint8_t>(flags | 0x80u);
					else
						*ioFlags = static_cast<uint8_t>(flags & ~0x80u);
					m_metaReady = 0;
					if (m_customLimit > 0)
						--m_customLimit;
				}
			}
		} else {
			ret = pl->resultCode;
			if (pl->trackObj != NULL) {
				if ((pl->seekFlags >> 16) == 0xFFFCu) {
					uint8_t flags = static_cast<uint8_t>(*ioFlags | 0x40u);
					if ((pl->seekFlags & 0xFFFFu) != 0)
						*ioFlags = static_cast<uint8_t>(flags | 0x80u);
					else
						*ioFlags = static_cast<uint8_t>(flags & ~0x80u);
					m_metaReady = 0;
				}
				if (pl->isFinal == 1) {
					if (m_pendingOpens != 0)
						--m_pendingOpens;
					void *oldTrack = pl->trackObj;
					if (ret != 0) {
						if (m_customLimit > 0)
							--m_customLimit;
					} else {
						oldTrack = m_curState.mediaSource;
						m_curState.mediaSource = pl->trackObj;
						m_curState.eqMode = 0;
						m_curState.stateCode = queryMediaSourceStateCode(pl->trackObj);
						m_curState.durationUs = pl->durationUs;
						m_curState.positionUs = pl->positionUs;
						m_curState.seekTargetUs = pl->seekTargetUs;
						m_curState.codecMode = queryMediaSourceCodecMode(pl->trackObj);
						m_curState.codecFlags = pl->codecFlags;
						m_curState.mediaFlags = pl->mediaFlags;
						m_curState.codecExtra[0] = pl->sampleRateInfo;
						m_curState.codecExtra[1] = pl->channelInfo;
						m_curState.codecExtra[2] = pl->bitrateInfo;
						m_curState.codecExtra[3] = pl->formatTagInfo;
						m_curState.mediaFormat = pl->mediaFormat;
						m_curState.playParamB = pl->configShuffle;

						uint32_t startVal = static_cast<uint32_t>(m_curState.paramB);
						uint32_t endVal = static_cast<uint32_t>(m_curState.paramC);
						uint32_t posVal = static_cast<uint32_t>(m_curState.paramA);
						musicCoreClampPlayRange(
							static_cast<uint32_t>(m_curState.loopCount),
							static_cast<uint32_t>(m_curState.repeatMode),
							0xFFFFFFFFu,
							static_cast<uint32_t>(m_curState.mediaFlags),
							m_curState.shuffleMode,
							&startVal, &endVal, &posVal);
						m_curState.paramB = static_cast<int>(startVal);
						m_curState.paramC = static_cast<int>(endVal);
						m_curState.paramA = static_cast<int>(posVal);

						if (m_curState.mediaSource != NULL) {
							m_rejList = queryMediaSourceRejList(m_curState.mediaSource);
							if (m_rejList != NULL)
								m_hasPendingRej = 1;
						}
						typedef void (*ErrCb)(int, const char *, const void *, void *);
						ErrCb cb = reinterpret_cast<ErrCb>(m_ownerIds[2]);
						if (cb != NULL && m_curState.mediaSource != NULL) {
							MusicCoreRejList *rej =
								queryMediaSourceRejList(m_curState.mediaSource);
							if (rej != NULL) {
								MusicCoreRejNode *node = rej->GetAt(0);
								char fmtBuf[0x828];
								int kind = 4;
								if (musicCoreFormatRejNode(
									    this, fmtBuf, &kind,
									    reinterpret_cast<const MusicCoreRejNodeData *>(node),
									    &m_curState) == 0) {
									MusicCoreSlotEventPacket epkt;
									epkt.slotId = m_slotId;
									epkt.playerType = m_type;
									epkt.slotCookie = m_slotCookie;
									epkt.cmdCode = pl->tagHiCmd;
									epkt.tagLo = pl->tagLo;
									epkt.tagHi = 0;
									musicCoreCopyQueryState(
										this,
										reinterpret_cast<MusicCoreSlotQueryHeader *>(&epkt),
										&m_curState);
									cb(kind, fmtBuf, &epkt,
									   reinterpret_cast<void *>(m_ownerIds[4]));
								}
							}
						}
						queryMediaSourceFillMeta(m_curState.mediaSource, m_metaBuf);
						if (m_customLimit > 0)
							--m_customLimit;
					}
					if (oldTrack != NULL) {
						ClearMatchingRejList(oldTrack);
						if (oldTrack == m_curState.mediaSource)
							m_curState.mediaSource = NULL;
						m_dbMgr->PostCmdCloseTrack(
							reinterpret_cast<int>(oldTrack),
							makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
					}
				} else if (ret == 0 && pl->trackObj == m_curState.mediaSource) {
					if (pl->dbStatus == 0) {
						m_curState.eqMode = 0;
						if (m_curState.durationUs != pl->durationUs)
							queryMediaSourceFillMeta(pl->trackObj, m_metaBuf);
						m_curState.durationUs = pl->durationUs;
						m_curState.positionUs = pl->positionUs;
						m_curState.seekTargetUs = pl->seekTargetUs;
						m_curState.codecMode = queryMediaSourceCodecMode(pl->trackObj);
						m_curState.codecFlags = pl->codecFlags;
						m_curState.mediaFlags = pl->mediaFlags;
						m_curState.codecExtra[0] = pl->sampleRateInfo;
						m_curState.codecExtra[1] = pl->channelInfo;
						m_curState.codecExtra[2] = pl->bitrateInfo;
						m_curState.codecExtra[3] = pl->formatTagInfo;
						m_curState.mediaFormat = pl->mediaFormat;
						m_curState.playParamB = pl->configShuffle;
						uint32_t startVal = static_cast<uint32_t>(m_curState.paramB);
						uint32_t endVal = static_cast<uint32_t>(m_curState.paramC);
						uint32_t posVal = static_cast<uint32_t>(m_curState.paramA);
						musicCoreClampPlayRange(
							static_cast<uint32_t>(m_curState.loopCount),
							static_cast<uint32_t>(m_curState.repeatMode),
							static_cast<uint32_t>(pl->seekPos),
							static_cast<uint32_t>(m_curState.mediaFlags),
							m_curState.shuffleMode,
							&startVal, &endVal, &posVal);
						m_curState.paramB = static_cast<int>(startVal);
						m_curState.paramC = static_cast<int>(endVal);
						m_curState.paramA = static_cast<int>(posVal);
					} else if (pl->dbStatus == MUSICCORE_ERR_END) {
						ClearMatchingRejList(pl->trackObj);
						m_curState.mediaSource = NULL;
						ret = m_dbMgr->PostCmdCloseTrack(
							reinterpret_cast<int>(pl->trackObj),
							makeDbTagFromPair(cmd->tagLo, cmd->tagHi), 1);
						resetPlayerStateData(&m_curState);
						MusicCorePlayerBase::GetMeta(
							reinterpret_cast<MusicCoreMetaBufDesc *>(m_metaBuf));
					}
				}
			} else if (m_curState.mediaSource != NULL) {
				ret = m_dbMgr->PostCmdSetTrackParams(
					reinterpret_cast<int>(m_curState.mediaSource),
					static_cast<int>(pl->seekFlags),
					static_cast<int>(m_curState.durationUs),
					static_cast<int>(m_curState.durationUs >> 32),
					static_cast<int>(m_curState.positionUs),
					static_cast<int>(m_curState.positionUs >> 32),
					m_curState.playParamA,
					m_curState.shuffleMode,
					0,
					-1,
					m_curState.playParamB,
					0,
					0,
					makeDbTagFromPair(pl->retryTagLo, pl->retryTagHi),
					0);
				if (ret != 0) {
					if (pl->isFinal == 1 && m_pendingOpens != 0)
						--m_pendingOpens;
					if ((pl->seekFlags >> 16) == 0xFFFCu) {
						uint8_t flags = static_cast<uint8_t>(*ioFlags | 0x40u);
						if ((pl->seekFlags & 0xFFFFu) != 0)
							*ioFlags = static_cast<uint8_t>(flags | 0x80u);
						else
							*ioFlags = static_cast<uint8_t>(flags & ~0x80u);
						m_metaReady = 0;
					}
				} else {
					*ioFlags &= ~0x10u;
					++m_extraState;
				}
			}
			if (pl->isFinal == 1 && m_pendingOpens == 0) {
				if (m_curState.mediaSource != NULL && ret == 0) {
					bool wasPlayable = IsPlayable();
					m_audioPaused = (m_playState == 4) ? 1 : 0;
					if (wasPlayable != IsPlayable())
						*ioFlags |= 4u;
				} else {
					m_playState = 7;
				}
			}
		}
	} else if (ev == 0x2180u) {
		if (pl->resultCode == 0)
			g_musicCoreLogPathSent = 2;
		*ioFlags &= ~0x10u;
	} else if (ev == 0x21A0u) {
		if (m_type == 1) {
			m_curState.playParamA = pl->configRepeat;
			m_curState.playParamB = pl->configShuffle;
			m_curState.bitrate = pl->configEq;
			m_curState.panLevel = pl->configSpeed;
			m_curState.volume = pl->configVol;
			ret = m_dbMgr->PostCmdSetMute(
				pl->configVol, 0,
				makeDbTagFromPair(pl->tagLo, plTagHi), 1);
		}
	} else if (ev == 0x21A1u || ev == 0x21A2u || ev == 0x21A3u ||
		   ev == 0x21A4u || ev == 0x21A5u || ev == 0x21B0u) {
		ret = 0;
	} else {
		ret = MUSICCORE_ERR_PARAM;
	}

	if (pl->notifyFlag == 1)
		*ioFlags = static_cast<uint8_t>((*ioFlags & ~0x80u) | 0x20u);

	int dirty = 0;
	if ((*ioFlags & 0x10u) != 0) {
		*ioFlags &= ~0x10u;
		dirty = 1;
	}
	musicCoreNotifyVolumePos(this);

	MusicCoreSlotEventPacket pkt;
	pkt.slotId = m_slotId;
	pkt.playerType = m_type;
	pkt.slotCookie = m_slotCookie;
	pkt.cmdCode = pl->tagHiCmd;
	pkt.tagLo = pl->tagLo;
	pkt.tagHi = static_cast<uint32_t>(pl->resultCode);
	musicCoreCopyQueryState(this, reinterpret_cast<MusicCoreSlotQueryHeader *>(&pkt),
				(m_session != NULL) ? &m_nextState : &m_curState);
	typedef void (*StateCb)(const void *, void *, int);
	StateCb cb = reinterpret_cast<StateCb>(m_ownerIds[0]);
	if (cb != NULL)
		cb(&pkt, reinterpret_cast<void *>(m_ownerIds[4]), dirty);
	return ret;
}

/* 0x811DFC32 */
int MusicCorePlayerBase::ResumePlayback(uint32_t tagLo, uint32_t tagHi, uint8_t *ioFlags)
{
	int params[5];
	params[0] = -1;
	params[1] = 1;
	params[2] = -2;
	params[3] = -2;
	params[4] = -2;
	if (m_savedPlayState != 7)
		return ApplyPlayParam(params, -1, tagLo, tagHi, ioFlags, 0, 0);

	ApplyPlayParam(params, -1, tagLo, tagHi, ioFlags, 0, 1);
	m_savedPlayState = -1;
	int ret = 0;
	if (m_session != NULL) {
		typedef int (*PauseFn)(MusicCoreActiveSession *, uint8_t, int,
				       uint32_t, uint32_t, uint8_t);
		void *const *vtbl = *reinterpret_cast<void *const *const *>(m_session);
		PauseFn fn = reinterpret_cast<PauseFn>(vtbl[15]); /* +0x3C */
		ret = fn(m_session, 0, -1, tagLo, tagHi, 0);
		if (ret != 0)
			return ret;
		*ioFlags &= ~0x10u;
	} else {
		m_audioPaused = 0;
		m_curTrackB = -1;
		*ioFlags |= 0x10u;
	}
	m_playState = 7;
	return ret;
}

/* 0x811DCC74 */
void musicCoreCopyQueryState(MusicCorePlayerBase *player,
			     MusicCoreSlotQueryHeader *outInfo,
			     const MusicCorePlayerStateData *state)
{
	(void)player;
	uint32_t *outWords = reinterpret_cast<uint32_t *>(outInfo);
	int64_t posUs = state->positionUs;
	outWords[7] = static_cast<uint32_t>(state->stateCode);
	if (posUs == -2)
		posUs = -1;
	*reinterpret_cast<int64_t *>(&outWords[10]) = posUs;

	int srcMode = queryMediaSourceMode(state->mediaSource);
	if (srcMode == 0 || srcMode == 1) {
		outWords[8] = static_cast<uint32_t>(srcMode);
		*reinterpret_cast<int64_t *>(&outWords[12]) = -1;
		*reinterpret_cast<int64_t *>(&outWords[14]) = -1;
	} else if (srcMode == 2) {
		outWords[8] = 2u;
		*reinterpret_cast<int64_t *>(&outWords[12]) = state->seekTargetUs;
		*reinterpret_cast<int64_t *>(&outWords[14]) = state->durationUs;
	} else {
		outWords[8] = static_cast<uint32_t>(-1);
		*reinterpret_cast<int64_t *>(&outWords[12]) = -1;
		*reinterpret_cast<int64_t *>(&outWords[14]) = -1;
	}

	outWords[16] = static_cast<uint32_t>(state->codecFlags);
	outWords[17] = static_cast<uint32_t>(state->paramC);
	outWords[18] = static_cast<uint32_t>(state->paramB);
	outWords[19] = static_cast<uint32_t>(state->mediaFlags);
	outWords[20] = static_cast<uint32_t>(state->codecExtra[0]);
	outWords[21] = static_cast<uint32_t>(state->codecExtra[1]);
	outWords[22] = static_cast<uint32_t>(state->codecExtra[2]);
	outWords[23] = static_cast<uint32_t>(state->codecExtra[3]);
	outWords[24] = static_cast<uint32_t>(state->mediaFormat);
	outWords[25] = static_cast<uint32_t>(state->playParamA);
	outWords[26] = (state->playParamB != 0) ? 1u : 0u;
	outWords[27] = static_cast<uint32_t>(state->shuffleMode);
	outWords[28] = static_cast<uint32_t>(state->volume);
	outWords[29] = static_cast<uint32_t>(state->panLevel);
	outWords[30] = static_cast<uint32_t>(state->fadeLevel);
	outWords[31] = static_cast<uint32_t>(state->sampleRate);
	outWords[32] = static_cast<uint32_t>(state->channels);
	outWords[33] = static_cast<uint32_t>(state->bitrate);
	outWords[34] = static_cast<uint32_t>(state->errorDetail);
}

/* 0x811DCDBC */
void musicCoreNotifyStateEvent(MusicCorePlayerBase *player,
			       uint16_t cmdCode, uint32_t tagLo, uint32_t tagHi,
			       uint8_t *ioFlags)
{
	MusicCoreSlotQueryHeader hdr;
	uint32_t *words = reinterpret_cast<uint32_t *>(&hdr);
	hdr.slotId = player->m_slotId;
	hdr.playerType = player->m_type;
	hdr.slotCookie = player->m_slotCookie;
	words[4] = static_cast<uint32_t>(cmdCode);
	words[5] = tagLo;
	words[6] = tagHi;
	musicCoreCopyQueryState(player, &hdr, &player->m_curState);

	typedef void (*StateCb)(const void *, void *, int);
	StateCb cb = reinterpret_cast<StateCb>(player->m_ownerIds[0]);
	if (cb != NULL) {
		int dirty = ((*ioFlags & 0x10u) != 0) ? 1 : 0;
		cb(&hdr, reinterpret_cast<void *>(player->m_ownerIds[4]), dirty);
	}
}

/* 0x811DCFC6 */
int musicCoreNotifyVolumePos(MusicCorePlayerBase *player)
{
	typedef int (*VolumeCb)(const void *, void *);
	if (player->m_ownerIds[1] == 0)
		return 0;

	MusicCoreVolumeEventPacket pkt;
	pkt.slotId = player->m_slotId;
	pkt.playerType = player->m_type;

	int volume = (player->m_session != NULL)
		? player->m_session->m_sm.GetVolume()
		: player->m_curState.paramA;
	int valid = 1;
	if (volume == -1 || volume == -2 || volume == -3 || volume == -4) {
		volume = 0;
		valid = 0;
	}
	pkt.volume = volume;

	int64_t posUs = (player->m_session != NULL)
		? player->m_session->m_sm.GetPositionUs()
		: player->m_curState.positionUs;
	if (posUs == -2)
		posUs = -1;
	pkt.positionUs = posUs;

	if (valid == 1) {
		VolumeCb cb = reinterpret_cast<VolumeCb>(player->m_ownerIds[1]);
		return cb(&pkt, reinterpret_cast<void *>(player->m_ownerIds[4]));
	}
	return 0;
}

/* 0x811DD11A */
int musicCoreFormatRejNode(MusicCorePlayerBase *player,
			   char *dst, int *outKind,
			   const MusicCoreRejNodeData *node,
			   const MusicCorePlayerStateData *state)
{
	(void)player;
	if (node == NULL)
		return MUSICCORE_ERR_INTERNAL;

	int kind = node->kind;
	*outKind = kind;
	if (kind <= 1) {
		if (kind > 0) {
			const char *uri = *reinterpret_cast<const char *const *>(
				&node->text[8]);
			sce_paf_strncpy(dst, uri, 0x400u);
			dst[0x400] = '\0';
			return 0;
		}
		return MUSICCORE_ERR_PARAM;
	}
	if (kind <= 2) {
		sce_paf_strncpy(dst, node->text, 0x800u);
		dst[0x800] = '\0';
		uint32_t *outWords = reinterpret_cast<uint32_t *>(dst);
		outWords[513] = node->valA;
		outWords[514] = node->valB;
		outWords[516] = node->valC;
		outWords[517] = node->valD;
		outWords[518] = (state->playParamB != 0) ? 1u : 0u;
		outWords[519] = node->valE;
		outWords[520] = node->valF;
		return 0;
	}
	if (kind > 3)
		return MUSICCORE_ERR_PARAM;
	return 0;
}

/* 0x811DC89C */
int MusicCorePlayerBase::SetMetaReady(uint8_t enable)
{
	uint32_t tagLo = 0;
	uint32_t tagHi = (static_cast<uint32_t>(m_slotId) & 0xFFu) | 0x8000u;
	if (enable != 1u) {
		m_metaReady = 0;
		return 0;
	}
	if (m_session != NULL) {
		m_metaReady = 1;
		int ret = m_session->PostCmdResetTrack(
			0, tagLo, tagHi | (0x8108u << 16), enable, 1);
		if (ret != 0)
			m_metaReady = 0;
		return ret;
	}
	if (m_curState.mediaSource != NULL) {
		if (m_dbMgr == NULL) {
			m_metaReady = 0;
			return MUSICCORE_ERR_INTERNAL;
		}
		MusicCorePlaylistBase *pl =
			static_cast<MusicCorePlaylistBase *>(m_curState.mediaSource);
		pl->NotifyCurTrack(m_curState.codecMode, &m_curState.positionUs);
		uint32_t flags = (enable != 0) ? 0xFFFC0001u : 0xFFFC0000u;
		int ret = m_dbMgr->PostCmdSetTrackParams(
			reinterpret_cast<int>(m_curState.mediaSource),
			static_cast<int>(flags),
			-1,
			static_cast<int>(m_curState.durationUs),
			static_cast<int>(m_curState.durationUs >> 32),
			static_cast<int>(m_curState.positionUs),
			static_cast<int>(m_curState.positionUs >> 32),
			m_curState.playParamA,
			m_curState.shuffleMode,
			0,
			-1,
			m_curState.playParamB,
			0,
			makeDbTagFromPair(tagLo, tagHi | (0x8108u << 16)),
			1);
		if (ret != 0) {
			m_metaReady = 0;
		} else {
			m_metaReady = 1;
			m_extraState++;
		}
		return ret;
	}
	m_metaReady = 0;
	return 0;
}

/* 0x811DCAC8 */
int MusicCorePlayerBase::DispatchCmd(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags)
{
	switch (cmd->cmdCode) {
	case 0x3102u: return HandleCmdEnableA(cmd, ioFlags);
	case 0x3103u: return HandleCmdDisableA(cmd, ioFlags);
	case 0x3105u: return HandleCmdStop(cmd, ioFlags);
	case 0x310Au: return HandleCmdPlay(cmd, ioFlags);
	case 0x310Bu: return HandleCmdPause(cmd, ioFlags);
	case 0x310Cu: return HandleCmdSuspend(cmd, ioFlags);
	case 0x310Du: return HandleCmdSetPlayParam(cmd, ioFlags);
	case 0x310Eu: return HandleCmdSetRepeat(cmd, ioFlags);
	case 0x310Fu: return HandleCmdSetShuffle(cmd, ioFlags);
	case 0x3111u: return HandleCmdLoadTrack(cmd, ioFlags);
	case 0x3112u: return HandleCmdLoadUri(cmd, ioFlags);
	case 0x3113u: return HandleCmdSetLogPath(cmd, ioFlags);
	case 0x311Au: return HandleCmdResetTrack(cmd, ioFlags);
	case 0x3114u: return HandleCmdSetVolume(cmd, ioFlags);
	case 0x3115u: return HandleCmdSetEffect(cmd, ioFlags);
	case 0x3116u: return HandleCmdSetEq(cmd, ioFlags);
	case 0x3117u: return HandleCmdTrickPlay(cmd, ioFlags);
	case 0x3118u: return HandleCmdReleaseAudio(cmd, ioFlags);
	case 0x3119u: return HandleCmdResume(cmd, ioFlags);
	case 0x311Bu: return HandleCmdFlushLog(cmd, ioFlags);
	case 0x3200u: return HandleSessionEvent(cmd, ioFlags);
	case 0x3201u: return HandleSessionNotify1(cmd, ioFlags);
	case 0x3203u: return HandleSessionNotify3(cmd, ioFlags);
	case 0x3204u: return HandleSessionNotify4(cmd, ioFlags);
	case 0x3205u: return HandleSessionNotify5(cmd, ioFlags);
	case 0x3206u: return HandleSessionNotify6(cmd, ioFlags);
	case 0x3207u: return HandleSessionReject(cmd, ioFlags);
	case 0x3400u: return HandleDbEvent(cmd, ioFlags);
	default:      return MUSICCORE_ERR_PARAM;
	}
}
