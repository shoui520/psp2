/*
 * musiccore_state_machine.cpp: MusicCoreSessionStateMachine & MusicCoreStateStopped
 * (3.650.011-CEX: 0x811E4670..0x811E6D63, 0x811F261E).
 */
#include "musiccore_state_machine.h"
#include "musiccore_msgqueue.h"
#include "musiccore_util.h"
#include <std/string.h>
#include <stdlib.h>
#include <kernel/processmgr.h>
#include <thread/thread.h>

static int g_musicCoreStateCtx = 0;

struct MusicCoreBlacklistEntry {
	int64_t id0;
	int64_t id1;
	int64_t id2;
};

static MusicCoreBlacklistEntry g_musicCoreBlacklist[20];
static paf::thread::Mutex g_musicCoreBlacklistMutex("SceShellMusicCoreRejListLock", 0);

/* 0x811F261E */
int musicCoreIsTrackBlacklisted(int64_t id, uint32_t idType)
{
	if (id == -1)
		return 0;

	int found = 0;
	g_musicCoreBlacklistMutex.Lock();
	if (idType == 0) {
		for (uint32_t i = 0; i < 20u; i++) {
			if (g_musicCoreBlacklist[i].id0 == id) {
				found = 1;
				break;
			}
		}
	} else if (idType == 1) {
		for (uint32_t i = 0; i < 20u; i++) {
			if (g_musicCoreBlacklist[i].id1 == id) {
				found = 1;
				break;
			}
		}
	} else if (idType == 2) {
		for (uint32_t i = 0; i < 20u; i++) {
			if (g_musicCoreBlacklist[i].id2 == id) {
				found = 1;
				break;
			}
		}
	}
	g_musicCoreBlacklistMutex.Unlock();
	return found;
}

/* 0x811E4670 */
MusicCoreSessionStateMachine::MusicCoreSessionStateMachine(MusicCoreStateCallbackBase *mgr)
	: m_mgr(mgr),
	  m_stateIdle(this, &g_musicCoreStateCtx),
	  m_stateOpening(this, &g_musicCoreStateCtx),
	  m_stateNoTrack(this, &g_musicCoreStateCtx),
	  m_statePlaying(this, &g_musicCoreStateCtx),
	  m_statePaused(this, &g_musicCoreStateCtx),
	  m_stateStopping(this, &g_musicCoreStateCtx),
	  m_stateStopped(this, &g_musicCoreStateCtx),
	  m_stateClosing(this, &g_musicCoreStateCtx),
	  m_codecHelper(NULL),
	  m_extraBuf(NULL),
	  m_audioOut(NULL),
	  m_curState(&m_stateIdle),
	  m_fadeOutPending(0),
	  m_fadeInPending(0),
	  m_hasPreloadMeta(0),
	  m_stopPending(0),
	  m_closePending(0),
	  m_pausePending(0),
	  m_nextPlaylist(NULL),
	  m_preloadTrackIdx(-2),
	  m_preloadSpeed((int)0x80000000u),
	  m_metaAlign(0),
	  m_preloadMeta(),
	  m_lastError(0),
	  m_preloadErr(0),
	  m_playStatus(7),
	  m_targetState(-1),
	  m_pendingErr(-1),
	  m_needCodecReopen(0),
	  m_curPlaylist(NULL),
	  m_curPosMs(-1),
	  m_seekStartMs(-1),
	  m_seekEndMs(-1),
	  m_curMeta(),
	  m_status()
{
}

/* 0x811E48C0 / 0x811E495C */
MusicCoreSessionStateMachine::~MusicCoreSessionStateMachine()
{
	if (m_hasPreloadMeta == 1)
		m_preloadMeta.Release(0);
	m_hasPreloadMeta = 0;
}

/* 0x811E496C */
int MusicCoreSessionStateMachine::BindSubsystems(MusicCoreAudioOutput *audioOut,
						 MusicCoreCodecHelper *codecHelper,
						 void *extraBuf)
{
	m_codecHelper = codecHelper;
	m_audioOut = audioOut;
	m_extraBuf = extraBuf;
	return 0;
}

/* 0x811E4976 */
void MusicCoreSessionStateMachine::FillSnapshot(MusicCoreStateSnapshot *outSnap)
{
	int stateId = 0;
	if (m_curState != NULL)
		stateId = (int)m_curState->m_stateId;

	outSnap->stateCode = stateId;
	outSnap->subState = m_status.m_statusFlags;
	outSnap->trackIdLo = (uint32_t)(m_curMeta.m_trackId & 0xFFFFFFFFu);
	outSnap->trackIdHi = (uint32_t)((uint64_t)m_curMeta.m_trackId >> 32);
	outSnap->contentIdLo = (uint32_t)(m_curMeta.m_contentId & 0xFFFFFFFFu);
	outSnap->contentIdHi = (uint32_t)((uint64_t)m_curMeta.m_contentId >> 32);
	outSnap->albumIdLo = (uint32_t)(m_curMeta.m_albumId & 0xFFFFFFFFu);
	outSnap->albumIdHi = (uint32_t)((uint64_t)m_curMeta.m_albumId >> 32);
	outSnap->speed = (m_status.m_speed == -2) ? -2 : m_status.m_speed;

	int trackIdx = -2;
	if (m_curPlaylist != NULL)
		trackIdx = m_curPlaylist->GetTrackIndex(m_status.m_speed);
	outSnap->shuffleMode = trackIdx;

	outSnap->durationMs = m_curMeta.m_durationMs;
	outSnap->metaExtra[0] = m_curMeta.m_sampleRate;
	outSnap->metaExtra[1] = m_curMeta.m_bitRate;
	outSnap->metaExtra[2] = m_curMeta.m_channels;
	outSnap->metaExtra[3] = m_curMeta.m_bitsPerSample;
	outSnap->flagsA = (int)reinterpret_cast<uintptr_t>(m_curPlaylist);

	int curPos;
	if (m_curState != NULL) {
		outSnap->alcMode = m_curMeta.m_playCount;
		curPos = m_curState->GetCurrentVolume();
	} else {
		curPos = m_curPosMs;
	}
	outSnap->loopStartMs = curPos;
	outSnap->loopEndMs = m_seekStartMs;
	outSnap->playPosMs = m_seekEndMs;

	outSnap->flagsB = m_status.m_curPosMs;
	outSnap->flagsC = m_status.m_shuffleMode;
	outSnap->trackIndex = m_status.m_trackIndex;
	outSnap->trackCount = m_status.m_trackCount;
	outSnap->volumeMode = m_status.m_volumeMode;
	outSnap->volume = m_status.m_volume;
	outSnap->eqMode = m_status.m_eqMode;
	outSnap->effectMode = m_status.m_effectMode;
	outSnap->effectParams[0] = m_status.m_effectParamA;
	outSnap->effectParams[1] = m_status.m_effectParamB;
	outSnap->effectParams[2] = m_status.m_effectParamC;
	outSnap->alcMode = m_curMeta.m_playCount;
	outSnap->fadeMode = m_status.m_fadeMode;
	outSnap->extraParamA = m_status.m_alcMode;
	outSnap->extraParamB = m_status.m_extraA;
	if (m_status.m_extraA != 0)
		m_status.m_extraA = 0;
}

/* 0x811E4A9E */
int MusicCoreSessionStateMachine::DispatchCmd(uint16_t cmdCode,
					      const MusicCoreStateCmdPayload *req,
					      MusicCoreStateSnapshot *outSnap,
					      int *outStatus, uint8_t *outFlag)
{
	if (m_curState == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	int ret = 0;
	if (cmdCode <= 0x1112u) {
		if (cmdCode >= 0x1100u) {
			switch (cmdCode) {
			case 0x1100u:
				break;
			case 0x1101u:
				if (m_mgr != NULL)
					m_status.m_extraB = req->extraWord;
				ret = m_curState->OnCmdOpen(req, req->playlistArg);
				if (ret != 0)
					m_status.m_extraB = 0;
				break;
			case 0x1102u:
				ret = m_curState->OnCmdClose(req->playlistArg, req->flagByteB);
				if (ret == 0 && m_mgr != NULL)
					m_status.m_extraB = 0;
				break;
			case 0x1103u:
				ret = m_curState->OnCmdSuspend();
				break;
			case 0x1104u:
				ret = m_curState->OnCmdLoadTrack(
					reinterpret_cast<MusicCorePlaylistBase *>((uintptr_t)req->repeatArg),
					req->paramSpeed, req->flagByteB);
				if (ret != 0) {
					int pending = req->repeatArg;
					OnPlayStateChanged(0, 0, 0, NULL, &pending, 1);
				}
				break;
			case 0x1105u:
				ret = m_curState->OnCmdPlay(req->paramVolDuration);
				break;
			case 0x1106u:
				ret = m_curState->OnCmdStop(req->fadeFlag, req->paramVolDuration);
				break;
			case 0x1107u:
				ret = m_curState->OnCmdPause();
				break;
			case 0x1108u:
				ret = m_curState->OnCmdSetRepeat(req->paramShuffle);
				break;
			case 0x1109u:
				ret = m_curState->OnCmdSetShuffle(req->paramSpeed);
				break;
			case 0x110Au:
			case 0x1110u:
				ret = MUSICCORE_MQ_BAD_PARAM;
				break;
			case 0x110Bu:
				ret = m_curState->OnCmdSkip(&req->paramTrackStep);
				break;
			case 0x110Cu:
				ret = m_curState->OnCmdSetVolume(req->paramVolTarget, req->paramVolDuration);
				break;
			case 0x110Du: {
				MusicCoreEffectParam ep;
				ep.mode = req->paramEffectA;
				ep.paramA = req->paramEffectB;
				ep.paramB = req->paramEffectC;
				ep.paramC = req->paramEffectD;
				ret = m_curState->OnCmdSetEffect(ep);
				break;
			}
			case 0x110Eu:
				ret = m_curState->OnCmdSetEq(req->paramBgmPriority);
				break;
			case 0x110Fu:
				ret = m_curState->OnCmdResetTrack(req->flagByte);
				*outFlag = req->flagByte;
				break;
			case 0x1111u:
				ret = m_curState->OnCmdTrickPlay(&req->paramTrackStep, req->paramVolDuration);
				break;
			case 0x1112u:
				ret = m_curState->OnCmdSeek(
					reinterpret_cast<MusicCorePlaylistBase *>((uintptr_t)req->repeatArg),
					req->paramSpeed);
				if (ret != 0) {
					int pending = req->repeatArg;
					OnPlayStateChanged(0, 0, 0, NULL, &pending, 1);
				}
				break;
			default:
				abort();
			}
		} else {
			ret = MUSICCORE_MQ_BAD_PARAM;
		}
	} else if (cmdCode >= 0x1200u && cmdCode <= 0x1206u) {
		switch (cmdCode) {
		case 0x1200u:
			ret = m_curState->OnEventCodecOpenDone();
			break;
		case 0x1201u:
			ret = m_curState->OnEventCodecStopDone(req->paramAlc);
			break;
		case 0x1202u:
			ret = m_curState->OnEventCodecError();
			break;
		case 0x1203u:
			ret = MUSICCORE_MQ_BAD_PARAM;
			break;
		case 0x1204u:
			ret = m_curState->OnEventCodecEndOfTrack();
			break;
		case 0x1205u:
			ret = m_curState->OnEventCodecCloseDone();
			break;
		case 0x1206u:
			ret = m_curState->OnEventFadeDone(req->flagByteC);
			break;
		}
	} else {
		ret = MUSICCORE_MQ_BAD_PARAM;
	}

	FillSnapshot(outSnap);
	outStatus[0] = m_playStatus;
	outStatus[1] = m_targetState;
	outStatus[2] = m_pendingErr;
	return ret;
}

/* 0x811E4D52 */
bool MusicCoreSessionStateMachine::ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd)
{
	if (m_curState != NULL)
		return m_curState->ShouldDeferCmd(cmdCode, outWaitCmd);
	return true;
}

/* 0x811E4D66 */
__attribute__((noinline)) int MusicCoreSessionStateMachine::GetVolume()
{
	if (m_curState != NULL) {
		int vol = m_curState->GetCurrentVolume();
		m_status.m_cachedVolume = vol;
		return vol;
	}
	if (m_status.m_cachedVolume != -1)
		return m_status.m_cachedVolume;
	return 0;
}

/* 0x811E4D8C */
__attribute__((noinline)) int64_t MusicCoreSessionStateMachine::GetPositionUs() const
{
	return m_curMeta.m_contentId;
}

/* 0x811E4D96 */
int MusicCoreSessionStateMachine::TransitionTo(int stateId)
{
	if (m_curState != NULL) {
		int exitRet = m_curState->OnExit();
		if (exitRet != 0)
			return exitRet;
	}

	MusicCoreStateBase *nextState = NULL;
	switch (stateId) {
	case 0: nextState = &m_stateIdle; break;
	case 1: nextState = &m_stateOpening; break;
	case 2: nextState = &m_stateNoTrack; break;
	case 3: nextState = &m_statePlaying; break;
	case 4: nextState = &m_statePaused; break;
	case 6: nextState = &m_stateStopping; break;
	case 7: nextState = &m_stateStopped; break;
	case 8: nextState = &m_stateClosing; break;
	default:
		return MUSICCORE_MQ_BAD_PARAM;
	}
	if (nextState == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	int enterRet = nextState->OnEnter();
	if (enterRet != 0) {
		switch (stateId) {
		case 0:
		case 1:
			m_curState = &m_stateIdle;
			break;
		case 2:
		case 6:
		case 8:
			break;
		case 3:
		case 7:
			m_curState = &m_stateStopped;
			break;
		case 4:
		case 5:
			m_curState = &m_stateStopping;
			break;
		default:
			return enterRet;
		}
		return enterRet;
	}

	m_curState = nextState;
	return 0;
}

/* 0x811E4E44 */
void MusicCoreSessionStateMachine::InitDefaultSkipParams(uint32_t *outParams)
{
	outParams[0] = 0xFFFFFFFEu;
	outParams[1] = 1u;
	outParams[2] = 0xFFFFFFFFu;
	outParams[3] = 0xFFFFFFFFu;
	outParams[4] = 0xFFFFFFFFu;
}

struct MusicCoreTagQueryBuf {
	char *titleBuf;			/* +0x00 */
	uint32_t titleCap;		/* +0x04 */
	char *artistBuf;		/* +0x08 */
	uint32_t artistCap;		/* +0x0C */
	char *albumBuf;			/* +0x10 */
	uint32_t albumCap;		/* +0x14 */
	paf::thread::Mutex *mutex;	/* +0x18 */
};

/* 0x811E4E5A */
int MusicCoreSessionStateMachine::QueryTagsOrClear(MusicCoreTrackMeta *meta, void *outTags)
{
	int ret = meta->QueryTags(outTags);
	if (ret != 0 && outTags != NULL) {
		MusicCoreTagQueryBuf *buf = reinterpret_cast<MusicCoreTagQueryBuf *>(outTags);
		if (buf->mutex != NULL)
			buf->mutex->Lock();
		if (buf->titleBuf != NULL && buf->titleCap != 0)
			buf->titleBuf[0] = '\0';
		if (buf->artistBuf != NULL && buf->artistCap != 0)
			buf->artistBuf[0] = '\0';
		if (buf->albumBuf != NULL && buf->albumCap != 0)
			buf->albumBuf[0] = '\0';
		if (buf->mutex != NULL)
			buf->mutex->Unlock();
	}
	return ret;
}

/* 0x811E4EAC */
static void calcSkipDirection(uint32_t req, int repeatMode, int speed, int wrapFlag,
			      int *outMode, int *outStep)
{
	if ((req >> 16) == 0xFFFEu)
		req = 0xFFFFFFFDu;
	else if ((req >> 16) == 0xFFFDu)
		req = 0xFFFFFFFCu;

	if (req > 0xFFFFFFFCu) {
		if (req <= 0xFFFFFFFDu) {
			*outMode = (repeatMode == 1) ? 2 : 1;
			*outStep = 1;
		} else if (req == 0xFFFFFFFFu) {
			*outMode = 0;
			*outStep = 0;
		} else if (wrapFlag == 1) {
			*outStep = (speed >= 0) ? 1 : -1;
			*outMode = (repeatMode == 1) ? 2 : 1;
		} else if (repeatMode == 2) {
			*outMode = 0;
			*outStep = 0;
		} else {
			*outStep = (speed >= 0) ? 1 : -1;
			*outMode = (repeatMode == 1) ? 2 : 1;
		}
	} else if (req <= 0xFFFFFFFBu) {
		if (*outMode == 0) {
			*outMode = (repeatMode == 1) ? 2 : 1;
			*outStep = (speed < 0) ? -1 : 1;
		}
	} else {
		*outMode = (repeatMode == 1) ? 2 : 1;
		*outStep = -1;
	}
}

/* 0x811E4F9E */
static uint32_t mapTrackRequest(uint32_t req, int repeatMode, int speed, uint8_t fromOpen)
{
	switch (req) {
	case 0xFFFFFFFFu:
		return 0xFFFFFFFEu;
	case 0xFFFFFFFEu:
		if (fromOpen == 1 || repeatMode == 2)
			return 0xFFFFFFFFu;
		return (speed >= 0) ? 0xFFFFFFFDu : 0xFFFFFFFCu;
	case 0xFFFFFFFDu:
		return 0xFFFFFFFDu;
	case 0xFFFFFFFCu:
		return 0xFFFFFFFCu;
	case 0xFFFC0000u:
		return 0xFFFFFFFFu;
	default:
		if ((req >> 16) == 0xFFFEu || (req >> 16) == 0xFFFDu)
			return 0xFFFFFFFEu;
		return req;
	}
}

/* 0x811E501C */
static int resolveAndOpenTrack(uint32_t req, MusicCorePlaylistBase *playlist,
			       uint8_t fromOpen, int speed, int repeatMode,
			       int *ioShuffleSeed, uint32_t *ioPosMs,
			       MusicCoreCodecHelper *codecHelper, uint8_t *outWrapped,
			       MusicCoreTrackMeta *outMeta, int *outLastErr,
			       uint8_t allowReseed)
{
	if (playlist == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	MusicCoreSessionStatus status;
	MusicCoreTrackMeta tmpMeta;
	int err = 0;
	playlist->GetStatus(&status);

	uint32_t attempts = 0;
	int savedSpeed = status.m_speed;
	int multiDir = 0;
	uint32_t multiCount = 0;
	if ((req >> 16) == 0xFFFEu) {
		multiDir = 1;
		multiCount = req & 0xFFFFu;
	} else if ((req >> 16) == 0xFFFDu) {
		multiDir = -1;
		multiCount = req & 0xFFFFu;
	}

	int dirMode = 0;
	int dirStep = 0;
	int lastGoodIdx = -2;

	for (;;) {
		if (multiCount != 0) {
			if (multiDir == 1)
				req = 0xFFFFFFFDu;
			else if (multiDir == -1)
				req = 0xFFFFFFFCu;
		}

		uint8_t wrapped = 0;
		int wrapFlag = status.m_loopStartMs;
		int allowFallback = 1;
		if (wrapFlag != 1) {
			allowFallback = 0;
			if (wrapFlag != 0 && (fromOpen == 0 || status.m_trackId == -1))
				allowFallback = 1;
		}

		if (attempts <= (uint32_t)status.m_statusFlags) {
			for (;;) {
				uint32_t mapped = mapTrackRequest(req, repeatMode, speed, fromOpen);
				err = playlist->ResolveTrackIndex(mapped, outWrapped);
				playlist->GetStatus(&status);
				if (err == 0) {
					err = tmpMeta.LoadFromPlaylist(status.m_speed, playlist);
					if (err == 0) {
						MusicCoreCodecBase *codec = (codecHelper != NULL) ? codecHelper->m_codec : NULL;
						err = tmpMeta.OpenParser(codec, 1);
						if (err != 0)
							tmpMeta.Release(1);
					}
				}
				if (err == 0) {
					if (wrapped == 1) {
						err = (dirStep >= 0) ? (int)0x8FFF000Fu : (int)0x8FFF0010u;
						tmpMeta.Release(1);
					}
					break;
				}
				if (allowFallback == 1) {
					calcSkipDirection(req, repeatMode, speed, wrapFlag, &dirMode, &dirStep);
				} else {
					dirMode = 0;
					dirStep = 0;
				}
				uint8_t endOfList = 0;
				req = playlist->AdvanceOnError(mapped, dirMode, dirStep,
							       &attempts, &err, &wrapped, &endOfList);
				if (req == 0xFFFFFFFEu)
					break;
				*ioPosMs = 0xFFFFFFFFu;
				if (endOfList == 1 && *ioShuffleSeed != 0 && allowReseed == 1) {
					SceUInt64 now = sceKernelGetProcessTimeWide();
					if (now == 0)
						now = 0x016BCB64u;
					*ioShuffleSeed = (int)now;
					playlist->ReseedShuffle(*ioShuffleSeed, -1);
				}
				if (attempts > (uint32_t)status.m_statusFlags)
					break;
			}
		}

		if (multiCount == 0)
			break;
		if (err != 0) {
			if (lastGoodIdx != -2) {
				err = tmpMeta.LoadFromPlaylist(lastGoodIdx, playlist);
				if (err == 0) {
					MusicCoreCodecBase *codec = (codecHelper != NULL) ? codecHelper->m_codec : NULL;
					err = tmpMeta.OpenParser(codec, 1);
					if (err != 0)
						tmpMeta.Release(1);
				}
			}
			break;
		}
		if (multiCount == 1)
			break;
		lastGoodIdx = status.m_speed;
		multiCount--;
		tmpMeta.Release(0);
	}

	if (err == 0) {
		tmpMeta.MoveTo(outMeta, 0);
	} else {
		if (savedSpeed != -2)
			playlist->ResolveTrackIndex((uint32_t)savedSpeed, outWrapped);
		*outLastErr = err;
	}
	return err;
}

/* 0x811E5446 */
static int selectUnblacklistedTrack(MusicCorePlaylistBase *playlist, int64_t curTrackId,
				    int repeatMode, int speed, int *ioShuffleSeed,
				    MusicCoreCodecHelper *codecHelper, uint8_t forceNext,
				    uint32_t *ioPosMs, MusicCoreTrackMeta *outMeta,
				    uint8_t *outChanged)
{
	if (playlist == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	uint8_t wrapped = 0;
	uint32_t idType = playlist->GetIdType();
	int64_t effectiveId = curTrackId;
	uint32_t req = 0xFFFC0000u;
	if (musicCoreIsTrackBlacklisted(curTrackId, idType) == 1) {
		effectiveId = -1;
		req = 0xFFFFFFFDu;
	}

	MusicCoreTrackMeta tmpMeta;
	int lastErr = 0;
	int ret = resolveAndOpenTrack(req, playlist, 0, speed, repeatMode, ioShuffleSeed,
				      ioPosMs, codecHelper, &wrapped, &tmpMeta, &lastErr, 0);
	int64_t foundId = -1;
	if (ret == 0) {
		foundId = tmpMeta.m_trackId;
	} else if (ret == (int)0x8FFF0010u || ret == (int)0x8FFF000Fu) {
		uint32_t retryReq = (ret == (int)0x8FFF0010u) ? 0xFFFFFFFDu : 0xFFFFFFFCu;
		ret = resolveAndOpenTrack(retryReq, playlist, 0, speed, repeatMode, ioShuffleSeed,
					  ioPosMs, codecHelper, &wrapped, &tmpMeta, &lastErr, 1);
		if (ret == 0)
			foundId = tmpMeta.m_trackId;
	}

	int64_t checkId = foundId;
	if (forceNext == 1) {
		checkId = -1;
		int validRet = playlist->CheckTrackValid(&checkId);
		if (validRet != 0) {
			if (validRet != (int)0x8FFF0008u) {
				tmpMeta.Release(0);
				*outChanged = 0;
				return ret;
			}
			if (playlist->HasShuffle() != 0) {
				if (*ioShuffleSeed != 0) {
					uint8_t opened = 0;
					if (playlist->OpenShuffle(*ioShuffleSeed, -1, &opened, 0) != 0)
						return MUSICCORE_MQ_NOT_INIT;
				}
				ret = resolveAndOpenTrack(0xFFFFFFFBu, playlist, 0, speed, repeatMode,
							  ioShuffleSeed, ioPosMs, codecHelper,
							  &wrapped, &tmpMeta, &lastErr, 1);
				foundId = (ret == 0) ? tmpMeta.m_trackId : -1;
			}
			checkId = foundId;
		}
	}

	if (effectiveId == -1 || effectiveId != checkId) {
		if (foundId != -1) {
			ret = tmpMeta.MoveTo(outMeta, 1);
			if (ret != 0) {
				tmpMeta.Release(0);
				*outChanged = 0;
			} else {
				*outChanged = 1;
			}
		}
	} else {
		tmpMeta.Release(0);
		*outChanged = 0;
	}
	return ret;
}

/* 0x811E585E */
int MusicCoreSessionStateMachine::ApplyTrackSelection(const uint32_t *params,
						      MusicCorePlaylistBase *playlist,
						      uint8_t fromOpen)
{
	uint32_t reqTrack = params[0];
	int reqSpeed = (int)params[1];
	uint32_t reqStart = params[2];
	uint32_t reqEnd = params[3];
	uint32_t reqPos = params[4];

	if (playlist == NULL && (reqTrack != 0xFFFFFFFFu || reqPos != 0xFFFFFFFEu))
		return (int)0x8FFF0006u;

	int ret = 0;
	if (playlist != NULL) {
		int64_t curTrackId = m_curMeta.m_trackId;
		int repeatMode = m_status.m_repeatMode;
		int shuffleSeed = m_status.m_durationMs;
		int curSpeed = m_status.m_volumeMode;
		int savedTrackIdx = m_status.m_speed;

		if ((reqTrack >> 16) == 0xFFFCu) {
			int relRet = m_curMeta.Release(1);
			uint8_t changed = 0;
			playlist->NotifyCurTrack(m_status.m_speed, &m_curMeta.m_contentId);
			ret = selectUnblacklistedTrack(playlist, curTrackId, repeatMode, curSpeed,
						       &shuffleSeed, m_codecHelper,
						       ((reqTrack & 0xFFFFu) != 0) ? 1u : 0u,
						       &reqPos, &m_curMeta, &changed);
			if (ret != 0) {
				if (savedTrackIdx != -2 &&
				    m_curMeta.LoadFromPlaylist(savedTrackIdx, playlist) == 0) {
					MusicCoreCodecBase *codec = (m_codecHelper != NULL) ? m_codecHelper->m_codec : NULL;
					m_curMeta.OpenParser(codec, 0);
				} else {
					if (relRet == 0)
						m_status.m_fadeMode = 0;
					return ret;
				}
			} else {
				playlist->GetStatus(&m_status);
				MusicCoreTrackMeta copyMeta;
				copyMeta.CopyFieldsFrom(m_curMeta);
				QueryTagsOrClear(&copyMeta, m_extraBuf);
				if (relRet == 0)
					m_status.m_fadeMode = 0;
			}
		} else if (reqTrack != 0xFFFFFFFFu || savedTrackIdx == -2) {
			int relRet = m_curMeta.Release(1);
			uint8_t wrapped = 0;
			int lastErr = 0;
			ret = resolveAndOpenTrack(reqTrack, playlist, fromOpen, curSpeed, repeatMode,
						  &shuffleSeed, &reqPos, m_codecHelper,
						  &wrapped, &m_curMeta, &lastErr, 1);
			if (ret != 0) {
				if (savedTrackIdx != -2 &&
				    m_curMeta.LoadFromPlaylist(savedTrackIdx, m_curPlaylist) == 0) {
					MusicCoreCodecBase *codec = (m_codecHelper != NULL) ? m_codecHelper->m_codec : NULL;
					m_curMeta.OpenParser(codec, 0);
				}
				if (relRet == 0)
					m_status.m_fadeMode = 0;
				return ret;
			}
			playlist->GetStatus(&m_status);
			MusicCoreTrackMeta copyMeta;
			copyMeta.CopyFieldsFrom(m_curMeta);
			QueryTagsOrClear(&copyMeta, m_extraBuf);
			if (relRet == 0)
				m_status.m_fadeMode = 0;
		}
	}

	int newSpeed = m_status.m_volumeMode;
	if (reqSpeed == (int)0x80000000u) {
		if (newSpeed == (int)0x80000000u)
			newSpeed = 1;
	} else {
		newSpeed = reqSpeed;
	}
	m_status.m_volumeMode = newSpeed;

	if (reqStart != 0xFFFFFFFEu)
		m_status.m_trackIndex = (int)reqStart;
	if (reqEnd != 0xFFFFFFFEu)
		m_status.m_trackCount = (int)reqEnd;

	if (playlist != NULL) {
		if (m_curState != NULL) {
			m_curPosMs = m_curState->GetCurrentVolume();
			newSpeed = m_status.m_volumeMode;
		}
		uint32_t s = (uint32_t)m_seekStartMs;
		uint32_t e = (uint32_t)m_seekEndMs;
		uint32_t p = (uint32_t)m_curPosMs;
		musicCoreClampPlayRange((uint32_t)m_status.m_trackIndex,
					(uint32_t)m_status.m_trackCount,
					reqPos, (uint32_t)m_curMeta.m_durationMs,
					newSpeed, &s, &e, &p);
		m_seekStartMs = (int)s;
		m_seekEndMs = (int)e;
		m_curPosMs = (int)p;
		m_status.m_extraC = m_curPosMs;
	}
	return ret;
}

/* 0x811E609A */
int MusicCoreSessionStateMachine::PreloadNextTrack(const uint32_t *params,
						   MusicCorePlaylistBase *playlist,
						   uint8_t *outChanged, uint8_t fromOpen)
{
	uint32_t reqTrack = params[0];
	int reqSpeed = (int)params[1];
	uint32_t reqStart = params[2];
	uint32_t reqEnd = params[3];
	uint32_t reqPos = params[4];

	*outChanged = 0;
	if (playlist == NULL && (reqTrack != 0xFFFFFFFFu || reqPos != 0xFFFFFFFEu))
		return (int)0x8FFF0006u;

	int ret = 0;
	if (playlist != NULL) {
		if ((reqTrack >> 16) == 0xFFFCu) {
			uint8_t hadPrev = 0;
			if (m_hasPreloadMeta == 1) {
				m_preloadMeta.Release(1);
				m_hasPreloadMeta = 0;
				hadPrev = 1;
			}
			uint8_t changed = 0;
			playlist->NotifyCurTrack(m_status.m_speed, &m_curMeta.m_contentId);
			ret = selectUnblacklistedTrack(playlist, m_curMeta.m_trackId,
						       m_status.m_repeatMode, m_status.m_volumeMode,
						       &m_status.m_durationMs, m_codecHelper,
						       ((reqTrack & 0xFFFFu) != 0) ? 1u : 0u,
						       &reqPos, &m_preloadMeta, &changed);
			if (ret != 0) {
				if (ret == (int)0x8FFF000Du) {
					m_hasPreloadMeta = 0;
					m_preloadTrackIdx = -2;
					*outChanged = 1;
					return ret;
				}
			} else if (changed == 1) {
				m_hasPreloadMeta = 1;
				*outChanged = (hadPrev == 1) ? 0 : 1;
			} else {
				*outChanged = 0;
				m_hasPreloadMeta = 0;
				if (hadPrev != 1)
					playlist->GetStatus(&m_status);
			}
		} else if (reqTrack != 0xFFFFFFFFu || m_status.m_speed == -2) {
			uint8_t wrapped = 0;
			uint8_t hadPrev = 0;
			if (m_hasPreloadMeta == 1) {
				m_preloadMeta.Release(1);
				m_hasPreloadMeta = 0;
				hadPrev = 1;
			}
			ret = resolveAndOpenTrack(reqTrack, playlist, fromOpen,
						  m_status.m_volumeMode, m_status.m_repeatMode,
						  &m_status.m_durationMs, &reqPos, m_codecHelper,
						  &wrapped, &m_preloadMeta, &m_preloadErr, 1);
			if (ret != 0) {
				if (hadPrev == 1) {
					if (m_preloadMeta.LoadFromPlaylist(m_status.m_speed, m_curPlaylist) != 0) {
						m_hasPreloadMeta = 0;
						*outChanged = 0;
					} else {
						MusicCoreCodecBase *codec = (m_codecHelper != NULL) ? m_codecHelper->m_codec : NULL;
						m_preloadMeta.OpenParser(codec, 0);
						m_hasPreloadMeta = 1;
						*outChanged = 1;
					}
				}
				return ret;
			}
			playlist->GetStatus(&m_status);
			m_hasPreloadMeta = wrapped;
			*outChanged = 1;
		}
	}

	int newSpeed = m_status.m_volumeMode;
	if (reqSpeed == (int)0x80000000u) {
		if (newSpeed == (int)0x80000000u)
			newSpeed = 1;
		else if (m_preloadSpeed != (int)0x80000000u)
			newSpeed = m_preloadSpeed;
	} else {
		newSpeed = reqSpeed;
	}
	m_preloadSpeed = newSpeed;
	if (reqStart != 0xFFFFFFFEu)
		m_lastError = (int)reqStart;
	if (reqEnd != 0xFFFFFFFEu)
		m_preloadErr = (int)reqEnd;
	return ret;
}

/* 0x811E63C0 */
int MusicCoreSessionStateMachine::SwitchPlaylist(MusicCorePlaylistBase *playlist,
						 uint8_t notifyFlag, uint8_t loadFirst,
						 uint8_t activeNotify)
{
	int savedPos = -1;
	int savedStart = -1;
	int savedEnd = -1;
	int savedIdx = -1;
	int savedCount = -1;
	int savedVolMode = 1;
	int savedAlc = 0;
	int savedExtraA = 0;

	if (m_curPlaylist != NULL) {
		if (m_curMeta.Release(1) == 0)
			m_status.m_fadeMode = 0;
		savedPos = m_curPosMs;
		savedStart = m_seekStartMs;
		savedEnd = m_seekEndMs;
		savedIdx = m_status.m_trackIndex;
		savedCount = m_status.m_trackCount;
		savedVolMode = m_status.m_volumeMode;
		savedAlc = m_status.m_alcMode;
		savedExtraA = m_status.m_extraA;

		m_curPosMs = -1;
		m_seekStartMs = -1;
		m_seekEndMs = -1;
		m_status.m_trackIndex = -1;
		m_status.m_trackCount = -1;
		m_status.m_volumeMode = 1;
		m_status.m_alcMode = 0;
		m_status.m_extraA = 0;
	}

	int ret = 0;
	if (playlist == NULL) {
		m_status.m_statusFlags = 0;
		m_status.m_speed = -2;
		m_status.m_trackId = -1;
		m_status.m_repeatMode = -2;
		m_status.m_shuffleMode = 0;
		m_status.m_loopStartMs = -1;
		m_status.m_loopEndMs = -1;
	} else {
		MusicCoreSessionStatus tmpStatus;
		playlist->GetStatus(&tmpStatus);
		if (loadFirst == 1 && m_status.m_durationMs != 0) {
			SceUInt64 now = sceKernelGetProcessTimeWide();
			if (now == 0)
				now = 0x016BCB64u;
			m_status.m_durationMs = (int)now;
		}
		uint8_t opened = 0;
		playlist->OpenShuffle(m_status.m_durationMs, tmpStatus.m_trackId, &opened, 1);
		if (loadFirst == 1) {
			uint32_t skipParams[5] = { 0xFFFFFFFEu, 1u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
			ret = ApplyTrackSelection(skipParams, playlist, 1);
			if (ret != 0) {
				if (opened == 1)
					playlist->CloseShuffle(0);
				m_curPosMs = savedPos;
				m_seekStartMs = savedStart;
				m_seekEndMs = savedEnd;
				m_status.m_trackIndex = savedIdx;
				m_status.m_trackCount = savedCount;
				m_status.m_volumeMode = savedVolMode;
				m_status.m_alcMode = savedAlc;
				m_status.m_extraA = savedExtraA;
				return ret;
			}
		}
	}

	int oldPlaylist = (int)reinterpret_cast<uintptr_t>(m_curPlaylist);
	if (m_curPlaylist != NULL)
		m_curPlaylist->CloseShuffle(0);
	m_curPlaylist = playlist;

	MusicCoreStateSnapshot snap;
	snap.InitDefaults();
	FillSnapshot(&snap);
	OnPlayStateChanged(activeNotify, (int)reinterpret_cast<uintptr_t>(playlist),
			   notifyFlag, &snap, &oldPlaylist, 0);
	return ret;
}

/* 0x811E6772 */
int MusicCoreSessionStateMachine::PrepareNextPlaylist(MusicCorePlaylistBase *playlist)
{
	if (playlist != NULL) {
		if (m_status.m_durationMs != 0) {
			SceUInt64 now = sceKernelGetProcessTimeWide();
			if (now == 0)
				now = 0x016BCB64u;
			m_status.m_durationMs = (int)now;
		}
		MusicCoreSessionStatus tmpStatus;
		uint8_t opened = 0;
		playlist->GetStatus(&tmpStatus);
		playlist->OpenShuffle(m_status.m_durationMs, tmpStatus.m_trackId, &opened, 1);
		uint8_t changed = 0;
		uint32_t skipParams[5] = { 0xFFFFFFFEu, 1u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
		int ret = PreloadNextTrack(skipParams, playlist, &changed, 1);
		if (opened == 1)
			playlist->CloseShuffle(0);
		if (ret != 0)
			return ret;
	}

	int oldNext = (int)reinterpret_cast<uintptr_t>(m_nextPlaylist);
	OnPlayStateChanged(0, 0, 0, NULL, &oldNext, 1);
	m_nextPlaylist = playlist;
	return 0;
}

/* 0x811E68A4 */
int MusicCoreSessionStateMachine::OnSessionStarted()
{
	if (m_mgr != NULL)
		return m_mgr->OnSessionStarted();
	return MUSICCORE_MQ_NOT_INIT;
}

/* 0x811E68BA */
int MusicCoreSessionStateMachine::OnSessionError(int err)
{
	if (m_mgr != NULL)
		return m_mgr->OnSessionError(err);
	return MUSICCORE_MQ_NOT_INIT;
}

/* 0x81426410 */
int MusicCoreSessionStateMachine::OnVolumeUpdated(int pos)
{
	(void)pos;
	return MUSICCORE_MQ_NOT_INIT;
}

/* 0x81426410 */
int MusicCoreSessionStateMachine::OnTrackEnded()
{
	return MUSICCORE_MQ_NOT_INIT;
}

/* 0x811E68D0 */
int MusicCoreSessionStateMachine::OnTrackChanged(const void *info)
{
	if (m_mgr != NULL)
		return m_mgr->OnTrackChanged(info);
	return MUSICCORE_MQ_NOT_INIT;
}

/* 0x811E68E6 */
int MusicCoreSessionStateMachine::OnCodecNotify(int param)
{
	if (m_mgr != NULL)
		return m_mgr->OnCodecNotify(param);
	return MUSICCORE_MQ_NOT_INIT;
}

/* 0x811E68FC */
int MusicCoreSessionStateMachine::OnPlayStateChanged(uint8_t active, int state,
						     uint8_t flag, const void *data,
						     int *ioPending, int extra)
{
	if (m_mgr == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (*ioPending != 0 || active == 1)
		return m_mgr->OnPlayStateChanged(active, state, flag, data, ioPending, extra);
	return 0;
}

/* ==================== MusicCoreStateStopped (id=7, vtable 0x815331F0) ==================== */

/* 0x811E6938 */
MusicCoreStateStopped::MusicCoreStateStopped(MusicCoreSessionStateMachine *owner, void *ctx)
	: MusicCoreStateBase(owner, 7, ctx)
{
}

/* 0x811E6954 / 0x811E6970 */
MusicCoreStateStopped::~MusicCoreStateStopped()
{
}

int MusicCoreStateStopped::OnEnter() { return 0; }
int MusicCoreStateStopped::OnExit() { return 0; }
int MusicCoreStateStopped::OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg)
{
	(void)req;
	(void)playlistArg;
	return 0;
}

/* 0x811E6990 */
int MusicCoreStateStopped::OnCmdClose(int playlistArg, uint8_t flag)
{
	(void)playlistArg;
	(void)flag;
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	return m_owner->TransitionTo(8);
}

/* 0x811E69A6 */
int MusicCoreStateStopped::OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (playlist == NULL)
		return MUSICCORE_MQ_BAD_PARAM;
	m_owner->m_status.m_durationMs = speed;
	m_owner->PrepareNextPlaylist(NULL);
	int ret = m_owner->SwitchPlaylist(playlist, 1, 1, 1);
	if (ret == 0 && flag == 1)
		m_owner->m_playStatus = 7;
	return ret;
}

/* 0x811E69F6 */
int MusicCoreStateStopped::OnCmdPlay(int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	m_owner->m_playStatus = 4;
	m_owner->m_pendingErr = speed;
	if (m_owner->m_codecHelper != NULL) {
		int ok = m_owner->m_codecHelper->IsCodecSupported(
			(int)(uintptr_t)m_owner->m_curMeta.m_parser);
		m_owner->m_needCodecReopen = (ok != 1) ? 1u : 0u;
	} else {
		m_owner->m_needCodecReopen = 1;
	}
	return m_owner->TransitionTo(3);
}

/* 0x811E6A44 */
int MusicCoreStateStopped::OnCmdStop(uint8_t fadeFlag, int repeatArg)
{
	(void)repeatArg;
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	m_owner->m_playStatus = 7;
	if (fadeFlag == 1)
		m_owner->m_curPosMs = 0;
	m_owner->m_pendingErr = -1;
	return 0;
}

int MusicCoreStateStopped::OnCmdPause() { return 0; }

/* 0x811E6A70 */
int MusicCoreStateStopped::OnCmdSkip(const uint32_t *params)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	return m_owner->ApplyTrackSelection(params, m_owner->m_curPlaylist, 0);
}

/* 0x811FC4BC */
int MusicCoreStateStopped::OnCmdSetRepeat(int repeatMode)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	m_owner->m_status.m_curPosMs = repeatMode;
	return 0;
}

/* 0x811E6A8C */
int MusicCoreStateStopped::OnCmdSetShuffle(int shuffleMode)
{
	m_owner->m_status.m_durationMs = shuffleMode;
	if (m_owner->m_curPlaylist != NULL) {
		m_owner->m_curPlaylist->ReseedShuffle(shuffleMode, m_owner->m_curMeta.m_trackId);
		m_owner->m_curPlaylist->GetStatus(&m_owner->m_status);
	}
	return 0;
}

/* 0x811E6ACC */
int MusicCoreStateStopped::OnCmdSetVolume(int volTarget, int volDuration)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	uint8_t started = 0;
	int ret = m_owner->m_audioOut->SetDbFade((unsigned int)volTarget, volDuration, &started);
	if (ret == 0)
		m_owner->m_status.m_volume = volTarget;
	return ret;
}

/* 0x811FC224 */
int MusicCoreStateStopped::OnCmdSetEffect(MusicCoreEffectParam params)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	int ret = m_owner->m_audioOut->SetEffectType(params.mode);
	if (ret == 0)
		m_owner->m_status.m_eqMode = params.mode;
	return ret;
}

/* 0x811E6B2C */
int MusicCoreStateStopped::OnCmdSetEq(int mode)
{
	if (m_owner == NULL || m_owner->m_audioOut == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	int ret = m_owner->m_audioOut->SetAlcMode(mode);
	if (ret == 0)
		m_owner->m_status.m_effectParamC = mode;
	return ret;
}

/* 0x811E6B60 */
int MusicCoreStateStopped::OnCmdResetTrack(uint8_t flag)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (m_owner->m_curPlaylist == NULL)
		return (int)0x8FFF0006u;

	uint32_t params[5] = {
		(uint32_t)((flag != 0) ? 1 : 0) | 0xFFFC0000u,
		0x80000000u,
		0xFFFFFFFEu,
		0xFFFFFFFEu,
		0xFFFFFFFFu
	};
	int ret = m_owner->ApplyTrackSelection(params, m_owner->m_curPlaylist, 0);
	switch (ret) {
	case (int)0x8FFF000Du:
		m_owner->SwitchPlaylist(NULL, 0, 0, 0);
		m_owner->m_status.m_alcMode = 6;
		m_owner->m_status.m_extraA = (int)0x8FFF000Du;
		return m_owner->TransitionTo(2);
	case (int)0x8FFF000Fu:
	case (int)0x8FFF0010u: {
		uint32_t retryParams[5] = { 0xFFFFFFFFu, 0x80000000u, 0xFFFFFFFEu, 0xFFFFFFFEu, 0xFFFFFFFEu };
		m_owner->InitDefaultSkipParams(retryParams);
		retryParams[0] = 0xFFFFFFFCu;
		m_owner->ApplyTrackSelection(retryParams, m_owner->m_curPlaylist, 0);
		m_owner->m_status.m_extraA = m_owner->m_lastError;
		return 0;
	}
	case 0:
		break;
	default:
		m_owner->m_status.m_extraA = ret;
		m_owner->m_status.m_alcMode = 2;
		break;
	}
	return ret;
}

/* 0x811E6C80 */
int MusicCoreStateStopped::OnCmdTrickPlay(const uint32_t *params, int trickArg)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	int ret = m_owner->ApplyTrackSelection(params, m_owner->m_curPlaylist, 0);
	if (ret == 0) {
		m_owner->m_pendingErr = trickArg;
		m_owner->m_playStatus = 4;
		if (m_owner->m_codecHelper != NULL) {
			int ok = m_owner->m_codecHelper->IsCodecSupported(
			(int)(uintptr_t)m_owner->m_curMeta.m_parser);
			m_owner->m_needCodecReopen = (ok != 1) ? 1u : 0u;
		} else {
			m_owner->m_needCodecReopen = 1;
		}
		return m_owner->TransitionTo(3);
	}
	return ret;
}

/* 0x811E6CE0 */
int MusicCoreStateStopped::OnCmdSeek(MusicCorePlaylistBase *playlist, int speed)
{
	if (m_owner == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (playlist == NULL)
		return MUSICCORE_MQ_BAD_PARAM;
	m_owner->m_status.m_durationMs = speed;
	m_owner->PrepareNextPlaylist(NULL);
	int ret = m_owner->SwitchPlaylist(playlist, 1, 1, 1);
	if (ret == 0) {
		m_owner->m_playStatus = 4;
		m_owner->m_pendingErr = 0;
		if (m_owner->m_codecHelper != NULL) {
			int ok = m_owner->m_codecHelper->IsCodecSupported(
			(int)(uintptr_t)m_owner->m_curMeta.m_parser);
			m_owner->m_needCodecReopen = (ok != 1) ? 1u : 0u;
		} else {
			m_owner->m_needCodecReopen = 1;
		}
		return m_owner->TransitionTo(3);
	}
	return ret;
}

int MusicCoreStateStopped::OnEventFadeDone(uint8_t isOut)
{
	(void)isOut;
	return 0;
}
