/*
 * musiccore_states.cpp: MusicCoreStateBase and 7 state subclasses
 * (Idle, Opening, NoTrack, Playing, Paused, Stopping, Closing)
 * (3.650.011-CEX: 0x811FBEEC..0x811FDB5B).
 */
#include <stddef.h>
#include <std/string.h>
#include "musiccore_state_machine.h"
#include "musiccore_util.h"

#define MUSICCORE_ERR_INTERNAL		((int)0x8FFF0002)
#define MUSICCORE_ERR_BUSY		((int)0x8FFF0003)
#define MUSICCORE_ERR_PARAM		((int)0x8FFF0005)
#define MUSICCORE_ERR_NO_PLAYLIST	((int)0x8FFF0006)
#define MUSICCORE_ERR_INVALID_STATE	((int)0x8FFF0007)
#define MUSICCORE_ERR_BAD_SPEED		((int)0x8FFF0008)
#define MUSICCORE_ERR_BAD_CODEC		((int)0x8FFF0009)
#define MUSICCORE_ERR_BAD_SOURCE	((int)0x8FFF000A)
#define MUSICCORE_ERR_OPEN_FAIL		((int)0x8FFF000B)
#define MUSICCORE_ERR_END_OF_LIST	((int)0x8FFF000D)
#define MUSICCORE_ERR_LIST_END_FWD	((int)0x8FFF000F)
#define MUSICCORE_ERR_LIST_END_REV	((int)0x8FFF0010)

struct MusicCoreIdlePreloadInit {
	uint8_t fadeOutPending;
	uint8_t fadeInPending;
	uint8_t hasPreloadMeta;
	uint8_t stopPending;
	uint8_t closePending;
	uint8_t pausePending;
	uint8_t flagsAlign[2];
	MusicCorePlaylistBase *nextPlaylist;
	int preloadTrackIdx;
	int preloadSpeed;
	int metaAlign;
	MusicCoreTrackMeta preloadMeta;
	int lastError;
	int preloadErr;

	MusicCoreIdlePreloadInit()
		: fadeOutPending(0),
		  fadeInPending(0),
		  hasPreloadMeta(0),
		  stopPending(0),
		  closePending(0),
		  pausePending(0),
		  nextPlaylist(NULL),
		  preloadTrackIdx(-2),
		  preloadSpeed((int)0x80000000),
		  lastError(0),
		  preloadErr(0)
	{}

	~MusicCoreIdlePreloadInit() {
		if (hasPreloadMeta == 1)
			preloadMeta.Release(0);
	}
};

struct MusicCoreExtraTrackBuf {
	uint32_t trackIdLo;		/* +0x00 */
	uint32_t trackIdHi;		/* +0x04 */
	int64_t contentId;		/* +0x08 */
	int trackIndex;			/* +0x10 */
	uint32_t startMs;		/* +0x14 */
	uint32_t startMsDup;		/* +0x18 */
	uint32_t endMs;			/* +0x1C */
	uint32_t durationMs;		/* +0x20 */
	uint32_t sampleRate;		/* +0x24 */
	uint32_t bitrate;		/* +0x28 */
	uint32_t channels;		/* +0x2C */
	uint32_t bitsPerSample;		/* +0x30 */
	uint32_t extraParam;		/* +0x34 */
	int speed;			/* +0x38 */
};

/* =========================================================================
 * MusicCoreStateBase (vtable 0x81533F3C)
 * ========================================================================= */

/* 0x811FCF14 */
MusicCoreStateBase::MusicCoreStateBase(MusicCoreSessionStateMachine *owner,
				       uint32_t stateId, void *ctx)
	: m_owner(owner), m_stateId(stateId)
{
	int *outErr = static_cast<int *>(ctx);
	*outErr = 0;
	if (owner == NULL)
		*outErr = MUSICCORE_ERR_PARAM;
}

/* 0x811FCF38 / 0x811FCF46 */
MusicCoreStateBase::~MusicCoreStateBase()
{
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF64 */
int MusicCoreStateBase::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	(void)speed;
	(void)flag;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdPlay(int speed)
{
	(void)speed;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	(void)fadeFlag;
	(void)repeatArg;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdPause()
{
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdSkip(const uint32_t *params)
{
	(void)params;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdSetRepeat(int repeatMode)
{
	(void)repeatMode;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdSetShuffle(int shuffleMode)
{
	(void)shuffleMode;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdSetVolume(int volTarget, int volDuration)
{
	(void)volTarget;
	(void)volDuration;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF76 */
int MusicCoreStateBase::OnCmdSetEffect(MusicCoreEffectParam params)
{
	(void)params;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdSetEq(int mode)
{
	(void)mode;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdResetTrack(uint8_t flag)
{
	(void)flag;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF8E */
int MusicCoreStateBase::OnCmdSuspend()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return 0;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	(void)params;
	(void)trickArg;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF64 */
int MusicCoreStateBase::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	(void)speed;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnEventCodecOpenDone()
{
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnEventCodecStopDone(int err)
{
	(void)err;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnEventCodecError()
{
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnEventCodecEndOfTrack()
{
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnEventCodecCloseDone()
{
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCF5C */
int MusicCoreStateBase::OnEventFadeDone(uint8_t isOut)
{
	(void)isOut;
	return MUSICCORE_ERR_INVALID_STATE;
}

/* 0x811FCFA0 */
bool MusicCoreStateBase::ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd)
{
	(void)cmdCode;
	*outWaitCmd = 0x1100u;
	return false;
}

/* 0x811FCFAA */
int MusicCoreStateBase::GetCurrentVolume()
{
	if (m_owner == NULL)
		return 0;
	return m_owner->m_curPosMs;
}

/* 0x814098DC */
void MusicCoreStateBase::UpdateCachedVolume(int pos)
{
	(void)pos;
}

/* =========================================================================
 * MusicCoreStatePlaying (stateId = 3, vtable 0x81533CD0)
 * ========================================================================= */

/* 0x811FBEEC */
MusicCoreStatePlaying::MusicCoreStatePlaying(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 3, ctx)
{
}

/* 0x811FBF08 / 0x811FBF24 */
MusicCoreStatePlaying::~MusicCoreStatePlaying()
{
}

/* 0x811FBF44 */
int MusicCoreStatePlaying::OnEnter()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (m_owner->m_status.m_speed == -2)
		return MUSICCORE_ERR_BAD_SPEED;

	if (m_owner->m_needCodecReopen == 1) {
		m_owner->m_needCodecReopen = 0;
		int err = m_owner->m_codecHelper->CloseCodec();
		if (err != 0)
			return err;

		int sourceMode;
		int srcType = m_owner->m_curMeta.m_sourceType;
		if (srcType == 2) {
			sourceMode = 2;
		} else if (srcType == 16) {
			sourceMode = 3;
		} else {
			return MUSICCORE_ERR_BAD_SOURCE;
		}

		int codecId;
		switch (m_owner->m_curMeta.m_codecType) {
		case 4:
			codecId = 4;
			break;
		case 7:
			codecId = 1;
			break;
		case 10:
			codecId = 0;
			break;
		case 13:
			codecId = 6;
			break;
		default:
			return MUSICCORE_ERR_BAD_CODEC;
		}

		err = m_owner->m_codecHelper->OpenCodec(
			codecId,
			reinterpret_cast<void *>((uintptr_t)sourceMode),
			reinterpret_cast<void *>((uintptr_t)m_owner->m_curMeta.m_extraParam));
		if (err != 0)
			return err;
	}

	uint8_t faded = 0;
	m_owner->m_audioOut->SetDbFade((unsigned int)-1, m_owner->m_pendingErr, &faded);
	m_owner->m_pendingErr = -1;

	uint32_t startMs = (uint32_t)GetCurrentVolume();
	uint32_t endMs = (uint32_t)m_owner->m_seekEndMs;
	if (m_owner->m_status.m_volumeMode < 0) {
		startMs = (uint32_t)m_owner->m_seekStartMs;
		endMs = (uint32_t)GetCurrentVolume();
	}

	if (m_owner->m_extraBuf != NULL) {
		MusicCoreExtraTrackBuf *eb = static_cast<MusicCoreExtraTrackBuf *>(m_owner->m_extraBuf);
		eb->trackIdLo = (uint32_t)(m_owner->m_curMeta.m_trackId & 0xFFFFFFFFu);
		eb->trackIdHi = (uint32_t)((uint64_t)m_owner->m_curMeta.m_trackId >> 32);
		eb->contentId = m_owner->m_curMeta.m_contentId;
		eb->trackIndex = m_owner->m_curPlaylist->GetTrackIndex(m_owner->m_status.m_speed);
		eb->startMs = startMs;
		eb->startMsDup = startMs;
		eb->endMs = endMs;
		eb->durationMs = m_owner->m_curMeta.m_durationMs;
		eb->sampleRate = m_owner->m_curMeta.m_sampleRate;
		eb->bitrate = m_owner->m_curMeta.m_bitRate;
		eb->channels = m_owner->m_curMeta.m_channels;
		eb->bitsPerSample = m_owner->m_curMeta.m_bitsPerSample;
		eb->extraParam = m_owner->m_curMeta.m_extraParam;
		eb->speed = m_owner->m_status.m_volumeMode;
	}

	if (m_owner->m_curMeta.m_parser != NULL)
		m_owner->m_curMeta.m_parserBound = 1;

	int ret = m_owner->m_codecHelper->StartDecode(
		m_owner->m_curMeta.m_parser,
		startMs, endMs,
		(uint32_t)m_owner->m_status.m_volumeMode,
		(int)(uintptr_t)m_owner->m_extraBuf);
	if (ret != 0)
		return ret;

	if (m_owner->m_status.m_fadeMode == 0) {
		++m_owner->m_curMeta.m_playCount;
		m_owner->m_curMeta.CommitPlayCount();
		++m_owner->m_status.m_tailFlag;
	}
	++m_owner->m_status.m_fadeMode;
	return 0;
}

/* 0x81409E2C */
int MusicCoreStatePlaying::OnExit()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStatePlaying::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return 0;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	(void)playlist;
	(void)speed;
	(void)flag;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC126 */
int MusicCoreStatePlaying::OnCmdPlay(int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_playStatus = 4;
	if (speed != -1)
		m_owner->m_pendingErr = speed;
	uint8_t faded = 0;
	m_owner->m_audioOut->SetDbFade((unsigned int)-1, m_owner->m_pendingErr, &faded);
	m_owner->m_pendingErr = -1;
	return 0;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	(void)fadeFlag;
	(void)repeatArg;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC190 */
int MusicCoreStatePlaying::OnCmdPause()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_playStatus = 5;
	return 0;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdSkip(const uint32_t *params)
{
	(void)params;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC4BC */
int MusicCoreStatePlaying::OnCmdSetRepeat(int repeatMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_curPosMs = repeatMode;
	return 0;
}

/* 0x811FC1A8 */
int MusicCoreStatePlaying::OnCmdSetShuffle(int shuffleMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_durationMs = shuffleMode;
	if (m_owner->m_curPlaylist != NULL) {
		uint8_t opened = 0;
		m_owner->m_curPlaylist->OpenShuffle(
			m_owner->m_status.m_durationMs,
			m_owner->m_curMeta.m_trackId,
			&opened, 0);
		m_owner->m_curPlaylist->GetStatus(&m_owner->m_status);
	}
	return 0;
}

/* 0x811E6ACC */
int MusicCoreStatePlaying::OnCmdSetVolume(int volTarget, int volDuration)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	uint8_t started = 0;
	int ret = m_owner->m_audioOut->SetDbFade((unsigned int)volTarget, volDuration, &started);
	if (ret == 0)
		m_owner->m_status.m_volume = volTarget;
	return ret;
}

/* 0x811FC224 */
int MusicCoreStatePlaying::OnCmdSetEffect(MusicCoreEffectParam params)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetEffectType(params.mode);
	if (ret == 0)
		m_owner->m_status.m_eqMode = params.mode;
	return ret;
}

/* 0x811E6B2C */
int MusicCoreStatePlaying::OnCmdSetEq(int mode)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetAlcMode(mode);
	if (ret == 0)
		m_owner->m_status.m_effectParamC = mode;
	return ret;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdResetTrack(uint8_t flag)
{
	(void)flag;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	(void)params;
	(void)trickArg;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStatePlaying::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	(void)playlist;
	(void)speed;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC266 */
int MusicCoreStatePlaying::OnEventCodecOpenDone()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int nextState = 3;
	if (m_owner->m_playStatus == 4)
		nextState = 4;
	else if (m_owner->m_playStatus == 5)
		nextState = 5;
	return m_owner->TransitionTo(nextState);
}

/* 0x811FC294 */
int MusicCoreStatePlaying::OnEventCodecStopDone(int err)
{
	(void)err;
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return m_owner->TransitionTo(7);
}

/* 0x811FC2AA */
int MusicCoreStatePlaying::OnEventFadeDone(uint8_t isOut)
{
	if (isOut == 1 && m_owner->m_playStatus == 7)
		return MUSICCORE_ERR_BUSY;
	return 0;
}

/* 0x811FC2C8 */
bool MusicCoreStatePlaying::ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd)
{
	switch (cmdCode) {
	case 0x1102u:
	case 0x1104u:
	case 0x1106u:
	case 0x110Bu:
	case 0x110Fu:
	case 0x1111u:
	case 0x1112u:
	case 0x1206u:
		*outWaitCmd = 0x1200u;
		return true;
	default:
		return false;
	}
}

/* =========================================================================
 * MusicCoreStateStopping (stateId = 6, vtable 0x81533D4C)
 * ========================================================================= */

/* 0x811FC310 */
MusicCoreStateStopping::MusicCoreStateStopping(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 6, ctx)
{
}

/* 0x811FC32C / 0x811FC348 */
MusicCoreStateStopping::~MusicCoreStateStopping()
{
}

/* 0x811FC368 */
int MusicCoreStateStopping::OnEnter()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return m_owner->m_codecHelper->StopDecode();
}

/* 0x81409E2C */
int MusicCoreStateStopping::OnExit()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateStopping::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return 0;
}

/* 0x811FC37E */
int MusicCoreStateStopping::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_fadeOutPending = 1;
	if (flag == 1)
		m_owner->m_fadeInPending = 1;
	return 0;
}

/* 0x811FC3A0 */
int MusicCoreStateStopping::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;
	m_owner->m_status.m_durationMs = speed;
	int ret = m_owner->PrepareNextPlaylist(playlist);
	if (ret == 0 && flag == 1) {
		m_owner->m_playStatus = 7;
		m_owner->m_fadeInPending = 1;
	}
	return ret;
}

/* 0x811FC188 */
int MusicCoreStateStopping::OnCmdPlay(int speed)
{
	(void)speed;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC3DE */
int MusicCoreStateStopping::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	(void)fadeFlag;
	(void)repeatArg;
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_playStatus = 7;
	m_owner->m_pendingErr = -1;
	m_owner->m_fadeInPending = 1;
	return 0;
}

/* 0x811FC188 */
int MusicCoreStateStopping::OnCmdPause()
{
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC402 */
int MusicCoreStateStopping::OnCmdSkip(const uint32_t *params)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	uint32_t *mutParams = const_cast<uint32_t *>(params);
	if (mutParams[1] != 0x80000000u && (int)mutParams[1] == m_owner->m_preloadSpeed)
		mutParams[1] = 0x80000000u;

	uint8_t changed = 0;
	MusicCorePlaylistBase *pl = m_owner->m_nextPlaylist;
	if (pl == NULL)
		pl = m_owner->m_curPlaylist;

	uint8_t opened = 0;
	if (pl == m_owner->m_nextPlaylist) {
		pl->OpenShuffle(m_owner->m_status.m_durationMs,
				m_owner->m_curMeta.m_trackId, &opened, 0);
	}
	int ret = m_owner->PreloadNextTrack(params, pl, &changed, 0);
	if (opened == 1)
		pl->CloseShuffle(0);
	return ret;
}

/* 0x811FC4BC */
int MusicCoreStateStopping::OnCmdSetRepeat(int repeatMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_curPosMs = repeatMode;
	return 0;
}

/* 0x811FC1A8 */
int MusicCoreStateStopping::OnCmdSetShuffle(int shuffleMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_durationMs = shuffleMode;
	if (m_owner->m_curPlaylist != NULL) {
		uint8_t opened = 0;
		m_owner->m_curPlaylist->OpenShuffle(
			m_owner->m_status.m_durationMs,
			m_owner->m_curMeta.m_trackId,
			&opened, 0);
		m_owner->m_curPlaylist->GetStatus(&m_owner->m_status);
	}
	return 0;
}

/* 0x811E6ACC */
int MusicCoreStateStopping::OnCmdSetVolume(int volTarget, int volDuration)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	uint8_t started = 0;
	int ret = m_owner->m_audioOut->SetDbFade((unsigned int)volTarget, volDuration, &started);
	if (ret == 0)
		m_owner->m_status.m_volume = volTarget;
	return ret;
}

/* 0x811FC224 */
int MusicCoreStateStopping::OnCmdSetEffect(MusicCoreEffectParam params)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetEffectType(params.mode);
	if (ret == 0)
		m_owner->m_status.m_eqMode = params.mode;
	return ret;
}

/* 0x811E6B2C */
int MusicCoreStateStopping::OnCmdSetEq(int mode)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetAlcMode(mode);
	if (ret == 0)
		m_owner->m_status.m_effectParamC = mode;
	return ret;
}

/* 0x811FC4D4 */
int MusicCoreStateStopping::OnCmdResetTrack(uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	MusicCorePlaylistBase *pl = m_owner->m_nextPlaylist;
	if (pl == NULL)
		pl = m_owner->m_curPlaylist;
	if (pl == NULL)
		return MUSICCORE_ERR_NO_PLAYLIST;

	uint8_t opened = 0;
	if (pl == m_owner->m_nextPlaylist) {
		pl->OpenShuffle(m_owner->m_status.m_durationMs,
				m_owner->m_curMeta.m_trackId, &opened, 0);
	}

	uint32_t skipParams[5];
	skipParams[0] = (flag != 0 ? 1u : 0u) | 0xFFFC0000u;
	skipParams[1] = 0x80000000u;
	skipParams[2] = 0xFFFFFFFEu;
	skipParams[3] = 0xFFFFFFFEu;
	skipParams[4] = 0xFFFFFFFFu;
	uint8_t changed = 0;
	int ret = m_owner->PreloadNextTrack(skipParams, pl, &changed, 0);
	if (opened == 1)
		pl->CloseShuffle(0);

	if (ret == MUSICCORE_ERR_END_OF_LIST) {
		m_owner->m_lastError = MUSICCORE_ERR_END_OF_LIST;
		m_owner->m_stopPending = 1;
		ret = 0;
	} else if (ret != 0) {
		m_owner->m_pausePending = 1;
	}
	return ret;
}

/* 0x811FC188 */
int MusicCoreStateStopping::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	(void)params;
	(void)trickArg;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateStopping::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	(void)playlist;
	(void)speed;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC5CC */
int MusicCoreStateStopping::OnEventCodecStopDone(int err)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	int nextState = 6;
	m_owner->m_status.m_alcMode = 0;

	if (m_owner->m_nextPlaylist != NULL) {
		int swRet = m_owner->SwitchPlaylist(m_owner->m_nextPlaylist, 1, 0, 1);
		if (swRet != 0) {
			m_owner->OnPlayStateChanged(0, 0, 0, NULL,
						    reinterpret_cast<int *>(&m_owner->m_nextPlaylist), 1);
			m_owner->m_nextPlaylist = NULL;
		}
		nextState = 3;
	}

	uint8_t hadPreload = m_owner->m_hasPreloadMeta;
	bool moveFailed = false;
	if (hadPreload == 1) {
		m_owner->m_hasPreloadMeta = 0;
		m_owner->m_curPlaylist->GetStatus(&m_owner->m_status);
		int mvRet = m_owner->m_preloadMeta.MoveTo(&m_owner->m_curMeta, 1);
		if (mvRet != 0) {
			m_owner->m_preloadMeta.Release(1);
			m_owner->m_status.m_alcMode = 2;
			nextState = 7;
			moveFailed = true;
		} else {
			m_owner->m_status.m_fadeMode = 0;
			MusicCoreTrackMeta copyMeta(m_owner->m_curMeta);
			m_owner->QueryTagsOrClear(&copyMeta,
						  reinterpret_cast<void *>((uintptr_t)m_owner->m_status.m_extraB));
			nextState = 3;
		}
	}

	if (!moveFailed) {
		if (m_owner->m_closePending == 1) {
			m_owner->m_status.m_volumeMode = m_owner->m_preloadSpeed;
			nextState = 3;
		}

		if (hadPreload == 1 || m_owner->m_preloadTrackIdx != -2) {
			m_owner->m_curPosMs = GetCurrentVolume();
			musicCoreClampPlayRange(
				(uint32_t)m_owner->m_status.m_trackIndex,
				(uint32_t)m_owner->m_status.m_trackCount,
				(uint32_t)m_owner->m_preloadTrackIdx,
				m_owner->m_curMeta.m_durationMs,
				m_owner->m_status.m_volumeMode,
				reinterpret_cast<uint32_t *>(&m_owner->m_seekStartMs),
				reinterpret_cast<uint32_t *>(&m_owner->m_seekEndMs),
				reinterpret_cast<uint32_t *>(&m_owner->m_curPosMs));
			m_owner->m_status.m_extraC = m_owner->m_curPosMs;
			nextState = 3;
		}

		if (m_owner->m_stopPending == 1 &&
		    m_owner->m_lastError == MUSICCORE_ERR_END_OF_LIST &&
		    m_owner->m_nextPlaylist == NULL) {
			m_owner->SwitchPlaylist(NULL, 0, 0, 0);
		}

		if (m_owner->m_fadeOutPending == 1) {
			if (m_owner->m_fadeInPending == 1 || err != 0)
				m_owner->m_playStatus = 7;
			m_owner->m_status.m_alcMode = 5;
			nextState = 8;
		} else if (m_owner->m_fadeInPending == 1) {
			m_owner->m_status.m_alcMode = 3;
			nextState = 7;
		} else if (m_owner->m_stopPending == 1) {
			int lastErr = m_owner->m_lastError;
			if (lastErr == MUSICCORE_ERR_END_OF_LIST && m_owner->m_nextPlaylist == NULL) {
				m_owner->m_status.m_extraA = lastErr;
				m_owner->m_status.m_alcMode = 6;
				nextState = 2;
			} else if (lastErr == MUSICCORE_ERR_LIST_END_FWD ||
				   lastErr == MUSICCORE_ERR_LIST_END_REV) {
				m_owner->m_status.m_extraA = lastErr;
				nextState = 7;
			} else {
				if (lastErr != 0)
					m_owner->m_status.m_extraA = lastErr;
				nextState = 7;
			}
		} else if (m_owner->m_pausePending == 1) {
			m_owner->m_status.m_extraA = m_owner->m_lastError;
			m_owner->m_status.m_alcMode = 2;
			nextState = 7;
		} else if (err != 0) {
			m_owner->m_status.m_extraA = err;
			m_owner->m_status.m_alcMode = 2;
			nextState = 7;
		} else if (nextState == 6) {
			m_owner->m_status.m_alcMode = 6;
			nextState = 7;
		} else if (nextState == 3) {
			int sup = m_owner->m_codecHelper->IsCodecSupported(
				(int)(uintptr_t)m_owner->m_curMeta.m_parser);
			m_owner->m_needCodecReopen = (sup != 1) ? 1 : 0;
		}
	}

	int outErr = 0;
	if (m_owner->m_preloadErr != 0)
		outErr = m_owner->m_preloadErr;

	m_owner->m_fadeOutPending = 0;
	m_owner->m_fadeInPending = 0;
	if (m_owner->m_hasPreloadMeta == 1)
		m_owner->m_preloadMeta.Release(0);
	m_owner->m_hasPreloadMeta = 0;
	m_owner->m_nextPlaylist = NULL;
	m_owner->m_stopPending = 0;
	m_owner->m_closePending = 0;
	m_owner->m_pausePending = 0;
	m_owner->m_preloadTrackIdx = -2;
	m_owner->m_preloadSpeed = (int)0x80000000;
	m_owner->m_lastError = 0;
	m_owner->m_preloadErr = 0;

	int trRet = m_owner->TransitionTo(nextState);
	if (trRet != 0)
		return trRet;
	return outErr;
}

/* 0x81409E2C */
int MusicCoreStateStopping::OnEventCodecError()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateStopping::OnEventFadeDone(uint8_t isOut)
{
	(void)isOut;
	return 0;
}

/* 0x811FCA42 */
bool MusicCoreStateStopping::ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd)
{
	if (cmdCode == 0x1105u || cmdCode == 0x1107u ||
	    cmdCode == 0x1111u || cmdCode == 0x1112u) {
		*outWaitCmd = 0x1201u;
		return true;
	}
	return false;
}

/* =========================================================================
 * MusicCoreStateClosing (stateId = 8, vtable 0x81533DC8)
 * ========================================================================= */

/* 0x811FCA80 */
MusicCoreStateClosing::MusicCoreStateClosing(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 8, ctx)
{
}

/* 0x811FCA9C / 0x811FCAB8 */
MusicCoreStateClosing::~MusicCoreStateClosing()
{
}

/* 0x811FCAD8 */
int MusicCoreStateClosing::OnEnter()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (m_owner->m_audioOut != NULL) {
		int ret = m_owner->m_audioOut->ClosePort();
		if (ret != 0)
			return ret;
	}
	int ret = m_owner->m_codecHelper->CloseCodec();
	if (ret == 0) {
		ret = m_owner->OnCodecNotify(m_owner->m_status.m_tailFlag);
		if (ret == 0)
			m_owner->m_status.m_tailFlag = 0;
	}
	return ret;
}

/* 0x81409E2C */
int MusicCoreStateClosing::OnExit()
{
	return 0;
}

/* 0x811FC188 */
int MusicCoreStateClosing::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return MUSICCORE_ERR_BUSY;
}

/* 0x81409E2C */
int MusicCoreStateClosing::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	return 0;
}

/* 0x811FCB20 */
int MusicCoreStateClosing::OnEventCodecCloseDone()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return m_owner->TransitionTo(0);
}

/* 0x811FCB36 */
bool MusicCoreStateClosing::ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd)
{
	if (cmdCode == 0x1101u) {
		*outWaitCmd = 0x1205u;
		return true;
	}
	return false;
}

/* =========================================================================
 * MusicCoreStateOpening (stateId = 1, vtable 0x81533E44)
 * ========================================================================= */

/* 0x811FCB50 */
MusicCoreStateOpening::MusicCoreStateOpening(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 1, ctx)
{
}

/* 0x811FCB6C / 0x811FCB88 */
MusicCoreStateOpening::~MusicCoreStateOpening()
{
}

/* 0x811FCBA8 */
int MusicCoreStateOpening::OnEnter()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (m_owner->m_audioOut != NULL) {
		unsigned int eqParams[4];
		eqParams[0] = (unsigned int)m_owner->m_status.m_eqMode;
		eqParams[1] = (unsigned int)m_owner->m_status.m_effectMode;
		eqParams[2] = (unsigned int)m_owner->m_status.m_effectParamA;
		eqParams[3] = (unsigned int)m_owner->m_status.m_effectParamB;
		int ret = m_owner->m_audioOut->OpenPort(
			(unsigned int)m_owner->m_status.m_volume,
			eqParams,
			(unsigned int)m_owner->m_status.m_effectParamC);
		if (ret != 0)
			return ret;
		uint8_t faded = 0;
		m_owner->m_audioOut->SetLinearFade(-1, m_owner->m_targetState, &faded);
		m_owner->m_targetState = -1;
	}
	m_owner->m_status.m_tailFlag = 0;
	return m_owner->OnSessionStarted();
}

/* 0x81409E2C */
int MusicCoreStateOpening::OnExit()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateOpening::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return 0;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	(void)playlist;
	(void)speed;
	(void)flag;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdPlay(int speed)
{
	(void)speed;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	(void)fadeFlag;
	(void)repeatArg;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdPause()
{
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdSkip(const uint32_t *params)
{
	(void)params;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC4BC */
int MusicCoreStateOpening::OnCmdSetRepeat(int repeatMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_curPosMs = repeatMode;
	return 0;
}

/* 0x811FCC3C */
int MusicCoreStateOpening::OnCmdSetShuffle(int shuffleMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_durationMs = shuffleMode;
	return 0;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdResetTrack(uint8_t flag)
{
	(void)flag;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	(void)params;
	(void)trickArg;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FC188 */
int MusicCoreStateOpening::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	(void)playlist;
	(void)speed;
	return MUSICCORE_ERR_BUSY;
}

/* 0x811FCC52 */
int MusicCoreStateOpening::OnEventCodecEndOfTrack()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	int nextState;
	if (m_owner->m_curPlaylist != NULL) {
		uint8_t opened = 0;
		m_owner->m_curPlaylist->OpenShuffle(
			m_owner->m_status.m_durationMs,
			m_owner->m_curMeta.m_trackId,
			&opened, 0);
		m_owner->m_curPlaylist->GetStatus(&m_owner->m_status);

		int ps = m_owner->m_playStatus;
		if (ps == 4 || ps == 5) {
			m_owner->m_needCodecReopen = 1;
			nextState = 3;
		} else if (ps == 7) {
			nextState = 7;
		} else {
			return MUSICCORE_ERR_INTERNAL;
		}
	} else {
		nextState = 2;
	}
	m_owner->TransitionTo(nextState);
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateOpening::OnEventFadeDone(uint8_t isOut)
{
	(void)isOut;
	return 0;
}

/* 0x811FCD16 */
bool MusicCoreStateOpening::ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd)
{
	switch (cmdCode) {
	case 0x1102u:
	case 0x1104u:
	case 0x1105u:
	case 0x1106u:
	case 0x1107u:
	case 0x110Bu:
	case 0x110Fu:
	case 0x1111u:
	case 0x1112u:
		*outWaitCmd = 0x1204u;
		return true;
	default:
		return false;
	}
}

/* =========================================================================
 * MusicCoreStateNoTrack (stateId = 2, vtable 0x81533EC0)
 * ========================================================================= */

/* 0x811FCD48 */
MusicCoreStateNoTrack::MusicCoreStateNoTrack(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 2, ctx)
{
}

/* 0x811FCD64 / 0x811FCD80 */
MusicCoreStateNoTrack::~MusicCoreStateNoTrack()
{
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnEnter()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnExit()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return 0;
}

/* 0x811E6990 */
int MusicCoreStateNoTrack::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return m_owner->TransitionTo(8);
}

/* 0x811FCDA2 */
int MusicCoreStateNoTrack::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;

	m_owner->m_status.m_durationMs = speed;
	m_owner->PrepareNextPlaylist(NULL);
	int ret = m_owner->SwitchPlaylist(playlist, 1, 1, 1);
	if (ret != 0)
		return ret;

	int nextState;
	if (flag == 1) {
		m_owner->m_playStatus = 7;
		m_owner->m_needCodecReopen = 1;
		nextState = 7;
	} else {
		int ps = m_owner->m_playStatus;
		if (ps == 4 || ps == 5) {
			m_owner->m_needCodecReopen = 1;
			nextState = 3;
		} else if (ps == 7) {
			m_owner->m_needCodecReopen = 1;
			nextState = 7;
		} else {
			return MUSICCORE_ERR_INTERNAL;
		}
	}
	m_owner->TransitionTo(nextState);
	return ret;
}

/* 0x811FCE3A */
int MusicCoreStateNoTrack::OnCmdPlay(int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_pendingErr = speed;
	m_owner->m_playStatus = 4;
	return 0;
}

/* 0x811FCE56 */
int MusicCoreStateNoTrack::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	(void)repeatArg;
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_playStatus = 7;
	m_owner->m_pendingErr = -1;
	if (fadeFlag == 1)
		m_owner->m_curPosMs = 0;
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnCmdPause()
{
	return 0;
}

/* 0x811E6A70 */
int MusicCoreStateNoTrack::OnCmdSkip(const uint32_t *params)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return m_owner->ApplyTrackSelection(params, m_owner->m_curPlaylist, 0);
}

/* 0x811FC4BC */
int MusicCoreStateNoTrack::OnCmdSetRepeat(int repeatMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_curPosMs = repeatMode;
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnCmdSetShuffle(int shuffleMode)
{
	(void)shuffleMode;
	return 0;
}

/* 0x811E6ACC */
int MusicCoreStateNoTrack::OnCmdSetVolume(int volTarget, int volDuration)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	uint8_t started = 0;
	int ret = m_owner->m_audioOut->SetDbFade((unsigned int)volTarget, volDuration, &started);
	if (ret == 0)
		m_owner->m_status.m_volume = volTarget;
	return ret;
}

/* 0x811FC224 */
int MusicCoreStateNoTrack::OnCmdSetEffect(MusicCoreEffectParam params)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetEffectType(params.mode);
	if (ret == 0)
		m_owner->m_status.m_eqMode = params.mode;
	return ret;
}

/* 0x811E6B2C */
int MusicCoreStateNoTrack::OnCmdSetEq(int mode)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetAlcMode(mode);
	if (ret == 0)
		m_owner->m_status.m_effectParamC = mode;
	return ret;
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnCmdResetTrack(uint8_t flag)
{
	(void)flag;
	return 0;
}

/* 0x811FCE82 */
int MusicCoreStateNoTrack::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->ApplyTrackSelection(params, m_owner->m_curPlaylist, 0);
	if (ret == 0) {
		m_owner->m_playStatus = 4;
		m_owner->m_pendingErr = trickArg;
	}
	return ret;
}

/* 0x811FCEB2 */
int MusicCoreStateNoTrack::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;

	m_owner->m_status.m_durationMs = speed;
	m_owner->PrepareNextPlaylist(NULL);
	int ret = m_owner->SwitchPlaylist(playlist, 1, 1, 1);
	if (ret == 0) {
		m_owner->m_playStatus = 4;
		m_owner->m_pendingErr = 0;
		m_owner->m_needCodecReopen = 1;
		m_owner->TransitionTo(3);
	}
	return ret;
}

/* 0x81409E2C */
int MusicCoreStateNoTrack::OnEventFadeDone(uint8_t isOut)
{
	(void)isOut;
	return 0;
}

/* =========================================================================
 * MusicCoreStateIdle (stateId = 0, vtable 0x81533FB8)
 * ========================================================================= */

/* 0x811FCFBC */
MusicCoreStateIdle::MusicCoreStateIdle(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 0, ctx)
{
}

/* 0x811FCFD8 / 0x811FCFF4 */
MusicCoreStateIdle::~MusicCoreStateIdle()
{
}

/* 0x811FD014 */
int MusicCoreStateIdle::OnEnter()
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	MusicCoreIdlePreloadInit init;
	m_owner->m_playStatus = 7;
	m_owner->m_targetState = -1;
	m_owner->m_pendingErr = -1;

	m_owner->m_fadeOutPending = init.fadeOutPending;
	m_owner->m_fadeInPending = init.fadeInPending;
	m_owner->m_hasPreloadMeta = init.hasPreloadMeta;
	m_owner->m_stopPending = init.stopPending;
	m_owner->m_closePending = init.closePending;
	m_owner->m_pausePending = init.pausePending;
	m_owner->m_nextPlaylist = init.nextPlaylist;
	m_owner->m_preloadTrackIdx = init.preloadTrackIdx;
	m_owner->m_preloadSpeed = init.preloadSpeed;
	m_owner->m_preloadMeta = init.preloadMeta;
	m_owner->m_lastError = init.lastError;
	m_owner->m_preloadErr = init.preloadErr;

	m_owner->m_needCodecReopen = 1;
	m_owner->m_curMeta.Release(0);
	if (m_owner->m_curPlaylist != NULL)
		m_owner->m_curPlaylist = NULL;
	m_owner->m_curPosMs = -1;
	m_owner->m_seekStartMs = -1;
	m_owner->m_seekEndMs = -1;

	m_owner->m_status.m_statusFlags = 0;
	m_owner->m_status.m_speed = -2;
	m_owner->m_status.m_trackId = -1;
	m_owner->m_status.m_repeatMode = -2;
	m_owner->m_status.m_shuffleMode = 0;
	m_owner->m_status.m_loopStartMs = -1;
	m_owner->m_status.m_loopEndMs = -1;
	m_owner->m_status.m_curPosMs = 0;
	m_owner->m_status.m_durationMs = 0;
	m_owner->m_status.m_trackIndex = -1;
	m_owner->m_status.m_trackCount = -1;
	m_owner->m_status.m_volumeMode = 1;
	m_owner->m_status.m_volume = 0x8000;
	m_owner->m_status.m_eqMode = 0;
	m_owner->m_status.m_effectMode = 0;
	m_owner->m_status.m_effectParamA = 0;
	m_owner->m_status.m_effectParamB = 0;
	m_owner->m_status.m_effectParamC = 0;
	m_owner->m_status.m_alcMode = 0;
	m_owner->m_status.m_fadeMode = 0;
	m_owner->m_status.m_extraA = 0;
	return 0;
}

/* 0x81409E2C */
int MusicCoreStateIdle::OnExit()
{
	return 0;
}

/* 0x811FD306 */
int MusicCoreStateIdle::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	if (req != NULL) {
		const uint32_t *raw = reinterpret_cast<const uint32_t *>(req);
		m_owner->m_status.m_curPosMs = (int)raw[19];
		m_owner->m_status.m_durationMs = (int)raw[20];
		m_owner->m_status.m_volume = (int)raw[24];
		m_owner->m_status.m_eqMode = (int)raw[25];
		m_owner->m_status.m_effectMode = (int)raw[26];
		m_owner->m_status.m_effectParamA = (int)raw[27];
		m_owner->m_status.m_effectParamB = (int)raw[28];
		m_owner->m_status.m_effectParamC = (int)raw[29];
		m_owner->m_status.m_alcMode = (int)raw[32];
		m_owner->m_status.m_extraA = (int)raw[33];
		m_owner->m_status.m_trackIndex = (int)raw[21];
		m_owner->m_status.m_trackCount = (int)raw[22];
		m_owner->m_status.m_fadeMode = (int)raw[31];
		m_owner->m_playStatus = (int)raw[34];
		m_owner->m_targetState = (int)raw[35];
		m_owner->m_pendingErr = (int)raw[36];

		uint32_t selParams[5];
		selParams[0] = raw[8];
		selParams[1] = raw[23];
		selParams[2] = (uint32_t)m_owner->m_status.m_trackIndex;
		selParams[3] = (uint32_t)m_owner->m_status.m_trackCount;
		selParams[4] = raw[10];

		MusicCorePlaylistBase *pl =
			reinterpret_cast<MusicCorePlaylistBase *>((uintptr_t)raw[18]);
		if (pl != NULL) {
			uint8_t opened = 0;
			int64_t seed = pl->GetListId();
			pl->OpenShuffle((int)raw[20], seed, &opened, 0);
			int ret = m_owner->ApplyTrackSelection(selParams, pl, 0);
			if (opened == 1)
				pl->CloseShuffle(0);
			if (ret == 0) {
				ret = m_owner->SwitchPlaylist(pl, 0, 0, 0);
				if (ret != 0) {
					int plVal = (int)(uintptr_t)pl;
					m_owner->OnPlayStateChanged(0, 0, 0, NULL, &plVal, 0);
				}
			} else {
				int swRet = m_owner->SwitchPlaylist(pl, 0, 0, 0);
				if (swRet == 0) {
					m_owner->m_status.m_alcMode = 2;
					m_owner->m_status.m_extraA = ret;
					m_owner->m_playStatus = 7;
				} else {
					int plVal = (int)(uintptr_t)pl;
					m_owner->OnPlayStateChanged(0, 0, 0, NULL, &plVal, 0);
				}
			}
		}
	}

	if (playlistArg != -1)
		m_owner->m_targetState = playlistArg;
	return m_owner->TransitionTo(1);
}

/* 0x81409E2C */
int MusicCoreStateIdle::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	return 0;
}

/* =========================================================================
 * MusicCoreStatePaused (stateId = 4, vtable 0x81534034)
 * ========================================================================= */

/* 0x811FD518 */
MusicCoreStatePaused::MusicCoreStatePaused(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 4, ctx)
{
}

/* 0x811FD534 / 0x811FD550 */
MusicCoreStatePaused::~MusicCoreStatePaused()
{
}

/* 0x81409E2C */
int MusicCoreStatePaused::OnEnter()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStatePaused::OnExit()
{
	return 0;
}

/* 0x81409E2C */
int MusicCoreStatePaused::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return 0;
}

/* 0x811FD570 */
int MusicCoreStatePaused::OnCmdClose(int playlistArg, uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_fadeOutPending = 1;
	if (flag == 1)
		m_owner->m_fadeInPending = 1;
	if (playlistArg != -1)
		m_owner->m_targetState = playlistArg;

	uint8_t faded = 0;
	m_owner->m_audioOut->SetLinearFade(-2, m_owner->m_targetState, &faded);
	int ret = 0;
	if (faded != 1)
		ret = m_owner->TransitionTo(6);
	m_owner->m_targetState = -1;
	return ret;
}

/* 0x811FD5F6 */
int MusicCoreStatePaused::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;

	m_owner->m_status.m_durationMs = speed;
	int ret = m_owner->PrepareNextPlaylist(playlist);
	if (ret == 0) {
		if (flag == 1) {
			m_owner->m_playStatus = 7;
			m_owner->m_fadeInPending = 1;
		}
		return m_owner->TransitionTo(6);
	}
	return ret;
}

/* 0x811FC126 */
int MusicCoreStatePaused::OnCmdPlay(int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_playStatus = 4;
	if (speed != -1)
		m_owner->m_pendingErr = speed;
	uint8_t faded = 0;
	m_owner->m_audioOut->SetDbFade((unsigned int)-1, m_owner->m_pendingErr, &faded);
	m_owner->m_pendingErr = -1;
	return 0;
}

/* 0x811FD63C */
int MusicCoreStatePaused::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_fadeInPending = 1;
	if (fadeFlag == 1)
		m_owner->m_preloadTrackIdx = 0;
	m_owner->m_playStatus = 7;
	if (repeatArg != -1)
		m_owner->m_pendingErr = repeatArg;

	uint8_t faded = 0;
	m_owner->m_audioOut->SetDbFade((unsigned int)-2, m_owner->m_pendingErr, &faded);
	int ret = 0;
	if (faded != 1)
		ret = m_owner->TransitionTo(6);
	m_owner->m_pendingErr = -1;
	return ret;
}

/* 0x81409E2C */
int MusicCoreStatePaused::OnCmdPause()
{
	return 0;
}

/* 0x811FD6C6 */
int MusicCoreStatePaused::ApplySkipHelper(const uint32_t *params)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	uint32_t *mutParams = const_cast<uint32_t *>(params);
	if (mutParams[1] != 0x80000000u && (int)mutParams[1] == m_owner->m_status.m_volumeMode)
		mutParams[1] = 0x80000000u;

	uint8_t changed = 0;
	int ret = m_owner->PreloadNextTrack(params, m_owner->m_curPlaylist, &changed, 0);
	if (ret != 0)
		return ret;

	if (changed == 1)
		return m_owner->TransitionTo(6);

	if (mutParams[1] != 0x80000000u) {
		ret = m_owner->m_codecHelper->Seek(
			(uint32_t)(m_owner->m_status.m_volumeMode < 0 ? 1 : 0), 0);
		if (ret != 0)
			return ret;
	}

	m_owner->m_curPosMs = GetCurrentVolume();
	musicCoreClampPlayRange(
		(uint32_t)m_owner->m_status.m_trackIndex,
		(uint32_t)m_owner->m_status.m_trackCount,
		(uint32_t)m_owner->m_preloadTrackIdx,
		m_owner->m_curMeta.m_durationMs,
		m_owner->m_status.m_volumeMode,
		reinterpret_cast<uint32_t *>(&m_owner->m_seekStartMs),
		reinterpret_cast<uint32_t *>(&m_owner->m_seekEndMs),
		reinterpret_cast<uint32_t *>(&m_owner->m_curPosMs));
	m_owner->m_preloadTrackIdx = -2;
	m_owner->m_status.m_extraC = m_owner->m_curPosMs;
	return 0;
}

/* 0x811FD7C0 */
int MusicCoreStatePaused::OnCmdSkip(const uint32_t *params)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	return ApplySkipHelper(params);
}

/* 0x811FC4BC */
int MusicCoreStatePaused::OnCmdSetRepeat(int repeatMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_curPosMs = repeatMode;
	return 0;
}

/* 0x811FC1A8 */
int MusicCoreStatePaused::OnCmdSetShuffle(int shuffleMode)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	m_owner->m_status.m_durationMs = shuffleMode;
	if (m_owner->m_curPlaylist != NULL) {
		uint8_t opened = 0;
		m_owner->m_curPlaylist->OpenShuffle(
			m_owner->m_status.m_durationMs,
			m_owner->m_curMeta.m_trackId,
			&opened, 0);
		m_owner->m_curPlaylist->GetStatus(&m_owner->m_status);
	}
	return 0;
}

/* 0x811E6ACC */
int MusicCoreStatePaused::OnCmdSetVolume(int volTarget, int volDuration)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	uint8_t started = 0;
	int ret = m_owner->m_audioOut->SetDbFade((unsigned int)volTarget, volDuration, &started);
	if (ret == 0)
		m_owner->m_status.m_volume = volTarget;
	return ret;
}

/* 0x811FC224 */
int MusicCoreStatePaused::OnCmdSetEffect(MusicCoreEffectParam params)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetEffectType(params.mode);
	if (ret == 0)
		m_owner->m_status.m_eqMode = params.mode;
	return ret;
}

/* 0x811E6B2C */
int MusicCoreStatePaused::OnCmdSetEq(int mode)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = m_owner->m_audioOut->SetAlcMode(mode);
	if (ret == 0)
		m_owner->m_status.m_effectParamC = mode;
	return ret;
}

/* 0x811FD7D4 */
int MusicCoreStatePaused::OnCmdResetTrack(uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (m_owner->m_curPlaylist == NULL)
		return MUSICCORE_ERR_NO_PLAYLIST;

	uint32_t skipParams[5];
	skipParams[0] = (flag != 0 ? 1u : 0u) | 0xFFFC0000u;
	skipParams[1] = 0x80000000u;
	skipParams[2] = 0xFFFFFFFEu;
	skipParams[3] = 0xFFFFFFFEu;
	skipParams[4] = 0xFFFFFFFFu;
	uint8_t changed = 0;
	int ret = m_owner->PreloadNextTrack(skipParams, m_owner->m_curPlaylist, &changed, 0);
	if (ret == MUSICCORE_ERR_END_OF_LIST) {
		m_owner->m_stopPending = 1;
		m_owner->m_lastError = MUSICCORE_ERR_END_OF_LIST;
		return m_owner->TransitionTo(6);
	}
	if (ret != 0) {
		m_owner->m_pausePending = 1;
		return m_owner->TransitionTo(6);
	}
	if (changed == 1)
		return m_owner->TransitionTo(6);
	return ret;
}

/* 0x811FD88E */
int MusicCoreStatePaused::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	int ret = ApplySkipHelper(params);
	if (ret == 0) {
		m_owner->m_playStatus = 4;
		if (trickArg != -1)
			m_owner->m_pendingErr = trickArg;
		uint8_t faded = 0;
		m_owner->m_audioOut->SetDbFade((unsigned int)-1, m_owner->m_pendingErr, &faded);
		m_owner->m_pendingErr = -1;
		return 0;
	}
	return ret;
}

/* 0x811FD904 */
int MusicCoreStatePaused::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;
	if (playlist == NULL)
		return MUSICCORE_ERR_PARAM;

	m_owner->m_status.m_durationMs = speed;
	int ret = m_owner->PrepareNextPlaylist(playlist);
	if (ret == 0) {
		m_owner->m_playStatus = 4;
		m_owner->m_pendingErr = 0;
		uint8_t faded = 0;
		m_owner->m_audioOut->SetDbFade((unsigned int)-2, 0, &faded);
		if (faded != 1)
			return m_owner->TransitionTo(6);
	}
	return ret;
}

/* 0x811FD980 */
int MusicCoreStatePaused::OnEventCodecStopDone(int err)
{
	if (m_owner == NULL)
		return MUSICCORE_ERR_INTERNAL;

	int ret = 0;
	m_owner->m_status.m_alcMode = 0;
	int nextState;

	if (err != 0) {
		int statusCode = m_owner->m_curMeta.m_status;
		if (err == MUSICCORE_ERR_BAD_SPEED ||
		    err == MUSICCORE_ERR_BAD_SOURCE ||
		    err == MUSICCORE_ERR_OPEN_FAIL) {
			statusCode = 1;
		} else if (err == MUSICCORE_ERR_BAD_CODEC) {
			statusCode = 7;
		}
		m_owner->m_status.m_extraA = err;
		if (statusCode == 2) {
			m_owner->m_status.m_alcMode = 2;
			m_owner->m_playStatus = 7;
			nextState = 7;
			int trRet = m_owner->TransitionTo(nextState);
			return (trRet != 0) ? trRet : ret;
		}
		m_owner->m_curMeta.m_status = statusCode;
	}

	uint32_t selParams[5];
	selParams[0] = 0xFFFFFFFEu;
	selParams[1] = 0x80000000u;
	selParams[2] = (uint32_t)m_owner->m_status.m_trackIndex;
	selParams[3] = (uint32_t)m_owner->m_status.m_trackCount;
	selParams[4] = 0xFFFFFFFFu;
	ret = m_owner->ApplyTrackSelection(selParams, m_owner->m_curPlaylist, 0);
	if (ret == 0) {
		int sup = m_owner->m_codecHelper->IsCodecSupported(
			(int)(uintptr_t)m_owner->m_curMeta.m_parser);
		m_owner->m_needCodecReopen = (sup != 1) ? 1 : 0;
		nextState = 3;
	} else if (ret == MUSICCORE_ERR_LIST_END_FWD) {
		m_owner->m_status.m_alcMode = 6;
		m_owner->InitDefaultSkipParams(selParams);
		selParams[0] = 0xFFFFFFFBu;
		m_owner->ApplyTrackSelection(selParams, m_owner->m_curPlaylist, 0);
		m_owner->m_playStatus = 7;
		nextState = 7;
		ret = 0;
	} else if (ret == MUSICCORE_ERR_LIST_END_REV) {
		m_owner->m_status.m_alcMode = 7;
		m_owner->InitDefaultSkipParams(selParams);
		selParams[0] = 0xFFFFFFFBu;
		m_owner->ApplyTrackSelection(selParams, m_owner->m_curPlaylist, 0);
		m_owner->m_playStatus = 7;
		nextState = 7;
		ret = 0;
	} else {
		m_owner->m_status.m_alcMode = 2;
		m_owner->m_playStatus = 7;
		nextState = 7;
	}

	int trRet = m_owner->TransitionTo(nextState);
	return (trRet != 0) ? trRet : ret;
}

/* 0x81409E2C */
int MusicCoreStatePaused::OnEventCodecError()
{
	return 0;
}

/* 0x811FDB10 */
int MusicCoreStatePaused::OnEventFadeDone(uint8_t isOut)
{
	if (isOut == 1 && (m_owner->m_playStatus == 7 || m_owner->m_fadeOutPending == 1))
		return m_owner->TransitionTo(6);
	return 0;
}

/* 0x811FDB3A */
int MusicCoreStatePaused::GetCurrentVolume()
{
	if (m_owner == NULL)
		return 0;
	int v = m_owner->m_status.m_extraC;
	m_owner->m_curPosMs = v;
	return v;
}

/* 0x811FDB50 */
void MusicCoreStatePaused::UpdateCachedVolume(int pos)
{
	if (m_owner != NULL)
		m_owner->m_status.m_extraC = pos;
}
