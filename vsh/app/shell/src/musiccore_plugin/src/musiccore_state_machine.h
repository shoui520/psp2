/*
 * musiccore_state_machine.h: MusicCore session state machine and 8 state classes
 * (3.650.011-CEX: 0x811E4670..0x811E6D63, 0x811FBEEC..0x811FDB5B).
 */
#ifndef MUSICCORE_STATE_MACHINE_H
#define MUSICCORE_STATE_MACHINE_H

#include <stdint.h>
#include <audioout.h>
#include "musiccore_track_meta.h"
#include "musiccore_audio_output.h"
#include "musiccore_codec_helper.h"

class MusicCoreSessionStateMachine;
class MusicCoreStateMgr;

class MusicCoreStateCallbackBase {
public:
	~MusicCoreStateCallbackBase() {}
	virtual int OnSessionStarted() = 0;				/* slot 0 (+0x00) */
	virtual int OnSessionError(int err) = 0;			/* slot 1 (+0x04) */
	virtual int OnVolumeUpdated(int pos) = 0;			/* slot 2 (+0x08) */
	virtual int OnTrackEnded() = 0;					/* slot 3 (+0x0C) */
	virtual int OnTrackChanged(const void *info) = 0;		/* slot 4 (+0x10) */
	virtual int OnCodecNotify(int param) = 0;			/* slot 5 (+0x14) */
	virtual int OnPlayStateChanged(uint8_t active, int state,
				       uint8_t flag, const void *data,
				       int *ioPending, int extra) = 0;	/* slot 6 (+0x18) */
};

struct MusicCoreStateCmdTag {
	union {
		uint64_t raw;
		struct {
			uint32_t handleId;
			uint16_t channel : 8;
			uint16_t reserved : 7;
			uint16_t urgent : 1;
			uint16_t cmdCode;
		};
	};
};

struct MusicCoreEffectParam {
	int mode;
	int paramA;
	int paramB;
	int paramC;
};

struct MusicCoreStateSnapshot {
	int stateCode;			/* +0x00 (0) */
	int subState;			/* +0x04 (0) */
	uint32_t trackIdLo;		/* +0x08 (-1) */
	uint32_t trackIdHi;		/* +0x0C (-1) */
	uint32_t contentIdLo;		/* +0x10 (-1) */
	uint32_t contentIdHi;		/* +0x14 (-1) */
	uint32_t albumIdLo;		/* +0x18 (-1) */
	uint32_t albumIdHi;		/* +0x1C (-1) */
	int speed;			/* +0x20 (-2) */
	int shuffleMode;		/* +0x24 (0) */
	int loopStartMs;		/* +0x28 (-1) */
	int loopEndMs;			/* +0x2C (-1) */
	int playPosMs;			/* +0x30 (-1) */
	int durationMs;			/* +0x34 (0) */
	int metaExtra[4];		/* +0x38..+0x47 */
	int flagsA;			/* +0x48 (0) */
	int flagsB;			/* +0x4C (0) */
	int flagsC;			/* +0x50 (0) */
	int trackIndex;			/* +0x54 (-1) */
	int trackCount;			/* +0x58 (-1) */
	int volumeMode;			/* +0x5C (1) */
	int volume;			/* +0x60 (0x8000) */
	int eqMode;			/* +0x64 (0) */
	int effectMode;			/* +0x68 (0) */
	int effectParams[3];		/* +0x6C..+0x74 (0) */
	int alcMode;			/* +0x78 (0) */
	int fadeMode;			/* +0x7C (0) */
	int extraParamA;		/* +0x80 (0) */
	int extraParamB;		/* +0x84 (0) */
	int playStatus;			/* +0x88 (7) */
	int trackTokenA;		/* +0x8C (-1) */
	int trackTokenB;		/* +0x90 (-1) */

	inline void InitDefaults() {
		stateCode = 0;
		subState = 0;
		trackIdLo = 0xFFFFFFFFu;
		trackIdHi = 0xFFFFFFFFu;
		contentIdLo = 0xFFFFFFFFu;
		contentIdHi = 0xFFFFFFFFu;
		albumIdLo = 0xFFFFFFFFu;
		albumIdHi = 0xFFFFFFFFu;
		speed = -2;
		shuffleMode = 0;
		loopStartMs = -1;
		loopEndMs = -1;
		playPosMs = -1;
		durationMs = 0;
		flagsA = 0;
		flagsB = 0;
		flagsC = 0;
		trackIndex = -1;
		trackCount = -1;
		volumeMode = 1;
		volume = 0x8000;
		eqMode = 0;
		effectMode = 0;
		effectParams[0] = 0;
		effectParams[1] = 0;
		effectParams[2] = 0;
		alcMode = 0;
		fadeMode = 0;
		extraParamA = 0;
		extraParamB = 0;
		playStatus = 7;
		trackTokenA = -1;
		trackTokenB = -1;
	}
};

struct MusicCoreStateCmdPayload {
	MusicCoreStateSnapshot snapshot;	/* +0x00..+0x93 */
	int openMode;				/* +0x94 */
	int playlistArg;			/* +0x98 */
	int repeatArg;				/* +0x9C */
	uint8_t fadeFlag;			/* +0xA0 */
	uint8_t fadeAlign[3];			/* +0xA1..+0xA3 */
	uint32_t paramTrackStep;		/* +0xA4 (-1) */
	uint32_t paramVolume;			/* +0xA8 (0x80000000) */
	uint32_t paramStartMs;			/* +0xAC (-2) */
	uint32_t paramEndMs;			/* +0xB0 (-2) */
	uint32_t paramPosMs;			/* +0xB4 (-2) */
	int paramShuffle;			/* +0xB8 */
	int paramSpeed;				/* +0xBC */
	int paramEq;				/* +0xC0 */
	int paramAlc;				/* +0xC4 */
	int paramVolTarget;			/* +0xC8 */
	int paramVolDuration;			/* +0xCC */
	int paramEffectA;			/* +0xD0 */
	int paramEffectB;			/* +0xD4 */
	int paramEffectC;			/* +0xD8 */
	int paramEffectD;			/* +0xDC */
	int paramBgmPriority;			/* +0xE0 */
	int paramReserved;			/* +0xE4 */
	uint32_t tagLo;				/* +0xE8 */
	uint32_t tagHi;				/* +0xEC */
	int extraWord;				/* +0xF0 */
	uint8_t flagByte;			/* +0xF4 */
	uint8_t flagByteB;			/* +0xF5 */
	uint8_t flagByteC;			/* +0xF6 */
	uint8_t flagByteD;			/* +0xF7 */

	inline void InitDefaults() {
		snapshot.InitDefaults();
		paramTrackStep = 0xFFFFFFFFu;
		paramVolume = 0x80000000u;
		paramStartMs = 0xFFFFFFFEu;
		paramEndMs = 0xFFFFFFFEu;
		paramPosMs = 0xFFFFFFFEu;
	}
};

struct MusicCoreStateResponse {
	MusicCoreStateCmdTag tag;		/* +0x00..+0x07 */
	int resultCode;				/* +0x08 */
	int reservedWord;			/* +0x0C */
	MusicCoreStateSnapshot snapshot;	/* +0x10..+0xA3 */
	int extraOut[4];			/* +0xA4..+0xB3 */
};

class MusicCoreSessionStatus {
public:
	MusicCoreSessionStatus()
		: m_statusFlags(0),
		  m_speed(-2),
		  m_alignPad(0),
		  m_trackId(-1),
		  m_repeatMode(-2),
		  m_shuffleMode(0),
		  m_loopStartMs(-1),
		  m_loopEndMs(-1),
		  m_curPosMs(0),
		  m_durationMs(0),
		  m_trackIndex(-1),
		  m_trackCount(-1),
		  m_volumeMode(1),
		  m_volume(0x8000),
		  m_eqMode(0),
		  m_effectMode(0),
		  m_effectParamA(0),
		  m_effectParamB(0),
		  m_effectParamC(0),
		  m_alcMode(0),
		  m_fadeMode(0),
		  m_extraA(0),
		  m_extraB(0),
		  m_extraC(0),
		  m_cachedVolume(-1),
		  m_tailFlag(0)
	{}
	virtual ~MusicCoreSessionStatus() {}

	int m_statusFlags;		/* +0x04 (+0x118C) */
	int m_speed;			/* +0x08 (+0x1190) */
	int m_alignPad;			/* +0x0C (+0x1194) */
	int64_t m_trackId;		/* +0x10 (+0x1198) */
	int m_repeatMode;		/* +0x18 (+0x11A0) */
	int m_shuffleMode;		/* +0x1C (+0x11A4) */
	int m_loopStartMs;		/* +0x20 (+0x11A8) */
	int m_loopEndMs;		/* +0x24 (+0x11AC) */
	int m_curPosMs;			/* +0x28 (+0x11B0) */
	int m_durationMs;		/* +0x2C (+0x11B4) */
	int m_trackIndex;		/* +0x30 (+0x11B8) */
	int m_trackCount;		/* +0x34 (+0x11BC) */
	int m_volumeMode;		/* +0x38 (+0x11C0) */
	int m_volume;			/* +0x3C (+0x11C4) */
	int m_eqMode;			/* +0x40 (+0x11C8) */
	int m_effectMode;		/* +0x44 (+0x11CC) */
	int m_effectParamA;		/* +0x48 (+0x11D0) */
	int m_effectParamB;		/* +0x4C (+0x11D4) */
	int m_effectParamC;		/* +0x50 (+0x11D8) */
	int m_alcMode;			/* +0x54 (+0x11DC) */
	int m_fadeMode;			/* +0x58 (+0x11E0) */
	int m_extraA;			/* +0x5C (+0x11E4) */
	int m_extraB;			/* +0x60 (+0x11E8) */
	int m_extraC;			/* +0x64 (+0x11EC) */
	int m_cachedVolume;		/* +0x68 (+0x11F0) */
	int m_tailFlag;			/* +0x6C (+0x11F4) */
};

class MusicCoreStateBase {
public:
	__attribute__((noinline)) MusicCoreStateBase(MusicCoreSessionStateMachine *owner,
						     uint32_t stateId, void *ctx);
	__attribute__((noinline)) virtual ~MusicCoreStateBase();
	virtual int OnEnter() = 0;								/* slot 2 (+0x08) */
	virtual int OnExit() = 0;								/* slot 3 (+0x0C) */
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);		/* slot 4 (+0x10) */
	virtual int OnCmdClose(int playlistArg, uint8_t flag);					/* slot 5 (+0x14) */
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);	/* slot 6 (+0x18) */
	virtual int OnCmdPlay(int speed);							/* slot 7 (+0x1C) */
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);					/* slot 8 (+0x20) */
	virtual int OnCmdPause();								/* slot 9 (+0x24) */
	virtual int OnCmdSkip(const uint32_t *params);						/* slot 10 (+0x28) */
	virtual int OnCmdSetRepeat(int repeatMode);						/* slot 11 (+0x2C) */
	virtual int OnCmdSetShuffle(int shuffleMode);						/* slot 12 (+0x30) */
	virtual int OnCmdSetVolume(int volTarget, int volDuration);				/* slot 13 (+0x34) */
	virtual int OnCmdSetEffect(MusicCoreEffectParam params);						/* slot 14 (+0x38) */
	virtual int OnCmdSetEq(int mode);					/* slot 15 (+0x3C) */
	virtual int OnCmdResetTrack(uint8_t flag);						/* slot 16 (+0x40) */
	virtual int OnCmdSuspend();								/* slot 17 (+0x44) */
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);			/* slot 18 (+0x48) */
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);			/* slot 19 (+0x4C) */
	virtual int OnEventCodecOpenDone();							/* slot 20 (+0x50) */
	virtual int OnEventCodecStopDone(int err);						/* slot 21 (+0x54) */
	virtual int OnEventCodecError();							/* slot 22 (+0x58) */
	virtual int OnEventCodecEndOfTrack();							/* slot 23 (+0x5C) */
	virtual int OnEventCodecCloseDone();							/* slot 24 (+0x60) */
	virtual int OnEventFadeDone(uint8_t isOut);						/* slot 25 (+0x64) */
	virtual bool ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd);			/* slot 26 (+0x68) */
	virtual int GetCurrentVolume();								/* slot 27 (+0x6C) */
	virtual void UpdateCachedVolume(int pos);						/* slot 28 (+0x70) */

	MusicCoreSessionStateMachine *m_owner;	/* +0x04 */
	uint32_t m_stateId;			/* +0x08 */
};

class MusicCoreStateIdle : public MusicCoreStateBase {
public:
	MusicCoreStateIdle(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStateIdle();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
};

class MusicCoreStateOpening : public MusicCoreStateBase {
public:
	MusicCoreStateOpening(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStateOpening();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);
	virtual int OnCmdPlay(int speed);
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);
	virtual int OnCmdPause();
	virtual int OnCmdSkip(const uint32_t *params);
	virtual int OnCmdSetRepeat(int repeatMode);
	virtual int OnCmdSetShuffle(int shuffleMode);
	virtual int OnCmdResetTrack(uint8_t flag);
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);
	virtual int OnEventCodecEndOfTrack();
	virtual int OnEventFadeDone(uint8_t isOut);
	virtual bool ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd);
};

class MusicCoreStateNoTrack : public MusicCoreStateBase {
public:
	MusicCoreStateNoTrack(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStateNoTrack();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);
	virtual int OnCmdPlay(int speed);
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);
	virtual int OnCmdPause();
	virtual int OnCmdSkip(const uint32_t *params);
	virtual int OnCmdSetRepeat(int repeatMode);
	virtual int OnCmdSetShuffle(int shuffleMode);
	virtual int OnCmdSetVolume(int volTarget, int volDuration);
	virtual int OnCmdSetEffect(MusicCoreEffectParam params);
	virtual int OnCmdSetEq(int mode);
	virtual int OnCmdResetTrack(uint8_t flag);
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);
	virtual int OnEventFadeDone(uint8_t isOut);
};

class MusicCoreStatePlaying : public MusicCoreStateBase {
public:
	MusicCoreStatePlaying(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStatePlaying();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);
	virtual int OnCmdPlay(int speed);
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);
	virtual int OnCmdPause();
	virtual int OnCmdSkip(const uint32_t *params);
	virtual int OnCmdSetRepeat(int repeatMode);
	virtual int OnCmdSetShuffle(int shuffleMode);
	virtual int OnCmdSetVolume(int volTarget, int volDuration);
	virtual int OnCmdSetEffect(MusicCoreEffectParam params);
	virtual int OnCmdSetEq(int mode);
	virtual int OnCmdResetTrack(uint8_t flag);
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);
	virtual int OnEventCodecOpenDone();
	virtual int OnEventCodecStopDone(int err);
	virtual int OnEventFadeDone(uint8_t isOut);
	virtual bool ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd);
};

class MusicCoreStatePaused : public MusicCoreStateBase {
public:
	MusicCoreStatePaused(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStatePaused();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);
	virtual int OnCmdPlay(int speed);
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);
	virtual int OnCmdPause();
	virtual int OnCmdSkip(const uint32_t *params);
	virtual int OnCmdSetRepeat(int repeatMode);
	virtual int OnCmdSetShuffle(int shuffleMode);
	virtual int OnCmdSetVolume(int volTarget, int volDuration);
	virtual int OnCmdSetEffect(MusicCoreEffectParam params);
	virtual int OnCmdSetEq(int mode);
	virtual int OnCmdResetTrack(uint8_t flag);
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);
	virtual int OnEventCodecStopDone(int err);
	virtual int OnEventCodecError();
	virtual int OnEventFadeDone(uint8_t isOut);
	virtual int GetCurrentVolume();
	virtual void UpdateCachedVolume(int pos);

	__attribute__((noinline)) int ApplySkipHelper(const uint32_t *params);
};

class MusicCoreStateStopping : public MusicCoreStateBase {
public:
	MusicCoreStateStopping(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStateStopping();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);
	virtual int OnCmdPlay(int speed);
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);
	virtual int OnCmdPause();
	virtual int OnCmdSkip(const uint32_t *params);
	virtual int OnCmdSetRepeat(int repeatMode);
	virtual int OnCmdSetShuffle(int shuffleMode);
	virtual int OnCmdSetVolume(int volTarget, int volDuration);
	virtual int OnCmdSetEffect(MusicCoreEffectParam params);
	virtual int OnCmdSetEq(int mode);
	virtual int OnCmdResetTrack(uint8_t flag);
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);
	virtual int OnEventCodecStopDone(int err);
	virtual int OnEventCodecError();
	virtual int OnEventFadeDone(uint8_t isOut);
	virtual bool ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd);
};

class MusicCoreStateStopped : public MusicCoreStateBase {
public:
	MusicCoreStateStopped(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStateStopped();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnCmdLoadTrack(MusicCorePlaylistBase *playlist, int speed, uint8_t flag);
	virtual int OnCmdPlay(int speed);
	virtual int OnCmdStop(uint8_t fadeFlag, int repeatArg);
	virtual int OnCmdPause();
	virtual int OnCmdSkip(const uint32_t *params);
	virtual int OnCmdSetRepeat(int repeatMode);
	virtual int OnCmdSetShuffle(int shuffleMode);
	virtual int OnCmdSetVolume(int volTarget, int volDuration);
	virtual int OnCmdSetEffect(MusicCoreEffectParam params);
	virtual int OnCmdSetEq(int mode);
	virtual int OnCmdResetTrack(uint8_t flag);
	virtual int OnCmdTrickPlay(const uint32_t *params, int trickArg);
	virtual int OnCmdSeek(MusicCorePlaylistBase *playlist, int speed);
	virtual int OnEventFadeDone(uint8_t isOut);
};

class MusicCoreStateClosing : public MusicCoreStateBase {
public:
	MusicCoreStateClosing(MusicCoreSessionStateMachine *owner, void *ctx);
	virtual ~MusicCoreStateClosing();
	virtual int OnEnter();
	virtual int OnExit();
	virtual int OnCmdOpen(const MusicCoreStateCmdPayload *req, int playlistArg);
	virtual int OnCmdClose(int playlistArg, uint8_t flag);
	virtual int OnEventCodecCloseDone();
	virtual bool ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd);
};

int musicCoreIsTrackBlacklisted(int64_t id, uint32_t idType);

class MusicCoreSessionStateMachine : public MusicCoreStateCallbackBase {
public:
	MusicCoreSessionStateMachine(MusicCoreStateCallbackBase *mgr);
	virtual int OnSessionStarted();					/* slot 0 (+0x00) */
	virtual int OnSessionError(int err);				/* slot 1 (+0x04) */
	virtual int OnVolumeUpdated(int pos);				/* slot 2 (+0x08) */
	virtual int OnTrackEnded();					/* slot 3 (+0x0C) */
	virtual int OnTrackChanged(const void *info);			/* slot 4 (+0x10) */
	virtual int OnCodecNotify(int param);				/* slot 5 (+0x14) */
	virtual int OnPlayStateChanged(uint8_t active, int state,
				       uint8_t flag, const void *data,
				       int *ioPending, int extra);	/* slot 6 (+0x18) */
	virtual ~MusicCoreSessionStateMachine();			/* slot 7..8 (+0x1C, +0x20) */

	int BindSubsystems(MusicCoreAudioOutput *audioOut,
			   MusicCoreCodecHelper *codecHelper,
			   void *extraBuf);
	void FillSnapshot(MusicCoreStateSnapshot *outSnap);
	int DispatchCmd(uint16_t cmdCode, const MusicCoreStateCmdPayload *req,
			MusicCoreStateSnapshot *outSnap, int *outStatus,
			uint8_t *outFlag);
	bool ShouldDeferCmd(uint16_t cmdCode, uint16_t *outWaitCmd);
	__attribute__((noinline)) int GetVolume();
	__attribute__((noinline)) int64_t GetPositionUs() const;
	int TransitionTo(int stateId);
	void InitDefaultSkipParams(uint32_t *outParams);
	int QueryTagsOrClear(MusicCoreTrackMeta *meta, void *outTags);
	int ApplyTrackSelection(const uint32_t *params, MusicCorePlaylistBase *playlist,
				uint8_t fromOpen);
	int PreloadNextTrack(const uint32_t *params, MusicCorePlaylistBase *playlist,
			     uint8_t *outChanged, uint8_t fromOpen);
	int SwitchPlaylist(MusicCorePlaylistBase *playlist, uint8_t notifyFlag,
			   uint8_t loadFirst, uint8_t activeNotify);
	int PrepareNextPlaylist(MusicCorePlaylistBase *playlist);

	MusicCoreStateCallbackBase *m_mgr;	/* +0x04 */
	MusicCoreStateIdle m_stateIdle;		/* +0x08..+0x13 */
	MusicCoreStateOpening m_stateOpening;	/* +0x14..+0x1F */
	MusicCoreStateNoTrack m_stateNoTrack;	/* +0x20..+0x2B */
	MusicCoreStatePlaying m_statePlaying;	/* +0x2C..+0x37 */
	MusicCoreStatePaused m_statePaused;	/* +0x38..+0x43 */
	MusicCoreStateStopping m_stateStopping;	/* +0x44..+0x4F */
	MusicCoreStateStopped m_stateStopped;	/* +0x50..+0x5B */
	MusicCoreStateClosing m_stateClosing;	/* +0x5C..+0x67 */
	MusicCoreCodecHelper *m_codecHelper;	/* +0x68 */
	void *m_extraBuf;			/* +0x6C */
	MusicCoreAudioOutput *m_audioOut;	/* +0x70 */
	MusicCoreStateBase *m_curState;		/* +0x74 */
	uint8_t m_fadeOutPending;		/* +0x78 */
	uint8_t m_fadeInPending;		/* +0x79 */
	uint8_t m_hasPreloadMeta;		/* +0x7A */
	uint8_t m_stopPending;			/* +0x7B */
	uint8_t m_closePending;			/* +0x7C */
	uint8_t m_pausePending;			/* +0x7D */
	uint8_t m_flagsAlign[2];		/* +0x7E..+0x7F */
	MusicCorePlaylistBase *m_nextPlaylist;	/* +0x80 */
	int m_preloadTrackIdx;			/* +0x84 */
	int m_preloadSpeed;			/* +0x88 */
	int m_metaAlign;			/* +0x8C */
	MusicCoreTrackMeta m_preloadMeta;	/* +0x90..+0x8F7 */
	int m_lastError;			/* +0x8F8 */
	int m_preloadErr;			/* +0x8FC */
	int m_playStatus;			/* +0x900 */
	int m_targetState;			/* +0x904 */
	int m_pendingErr;			/* +0x908 */
	uint8_t m_needCodecReopen;		/* +0x90C */
	uint8_t m_reopenAlign[3];		/* +0x90D..+0x90F */
	MusicCorePlaylistBase *m_curPlaylist;	/* +0x910 */
	int m_curPosMs;				/* +0x914 */
	int m_seekStartMs;			/* +0x918 */
	int m_seekEndMs;			/* +0x91C */
	MusicCoreTrackMeta m_curMeta;		/* +0x920..+0x1187 */
	MusicCoreSessionStatus m_status;	/* +0x1188..+0x11F7 */
};

int resolveAndOpenTrack(uint32_t req, MusicCorePlaylistBase *playlist,
			uint8_t fromOpen, int speed, int repeatMode,
			int *ioShuffleSeed, uint32_t *ioPosMs,
			MusicCoreCodecHelper *codecHelper, uint8_t *outWrapped,
			MusicCoreTrackMeta *outMeta, int *outLastErr,
			uint8_t allowReseed);
int selectUnblacklistedTrack(MusicCorePlaylistBase *playlist, int64_t curTrackId,
			     int repeatMode, int speed, int *ioShuffleSeed,
			     MusicCoreCodecHelper *codecHelper, uint8_t forceNext,
			     uint32_t *ioPosMs, MusicCoreTrackMeta *outMeta,
			     uint8_t *outChanged);

#endif /* MUSICCORE_STATE_MACHINE_H */
