/*
 * musiccore_engine.h: playback engine core and slot query helpers
 * (3.650.011-CEX: 0x811D5D66..0x811D6226, 0x811D305A).
 */
#ifndef MUSICCORE_ENGINE_H
#define MUSICCORE_ENGINE_H

#include <stdint.h>
#include <thread/thread.h>
#include "musiccore_engine_pool.h"
#include "musiccore_msgqueue.h"
#include "musiccore_audio_output.h"
#include "musiccore_state_mgr.h"
#include "musiccore_db_mgr.h"

struct MusicCoreSlotPriorityInfo {
	int8_t slotType;		/* +0x00 */
	int8_t slotId;			/* +0x01 */
	uint8_t hasActiveSession;	/* +0x02 */
	uint8_t valid;			/* +0x03 */
	uint8_t active;			/* +0x04 */
	uint8_t enabledA;		/* +0x05 */
	uint8_t enabledB;		/* +0x06 */
	uint8_t sessionMode;		/* +0x07 */
	int priority;			/* +0x08 */
	int maxCap;			/* +0x0C */
	uint8_t audioPaused;		/* +0x10 */
	uint8_t hasMedia;		/* +0x11 */
	uint8_t hasCustomLimit;		/* +0x12 */
	uint8_t reserved;		/* +0x13 */
};

struct MusicCoreSystemStateReport {
	uint8_t activeSlotId;
	int8_t activePlayerType;
	int8_t playbackState;
	uint8_t headerPad;
	int bgmPriority;
	uint8_t engineState;
	uint8_t exclusiveActive;
	uint8_t bgmSlotId;
	uint8_t slotPad;
	MusicCoreSlotPriorityInfo exclusive;
	MusicCoreSlotPriorityInfo app;
	MusicCoreSlotPriorityInfo bgm;

	__attribute__((noinline)) MusicCoreSystemStateReport();
};

struct MusicCoreIdleTracker {
	typedef int (*Callback)(int channel, const char *trackTag, uint8_t paused);

	void UpdateStatus(int8_t status, uint64_t now);
	void CheckTimeout(uint64_t now);

	Callback callback;
	int8_t status;
	uint64_t idleSince;
};

struct MusicCoreSlotQueryHeader {
	uint8_t slotId;			/* +0x00 */
	int8_t playerType;		/* +0x01 */
	uint8_t priorityState;		/* +0x02 */
	uint8_t preemptedBy;		/* +0x03 */
	int bgmPriority;		/* +0x04 */
	uint8_t extraFlag;		/* +0x08 */
	uint8_t alignPad[3];		/* +0x09 */
	int slotCookie;			/* +0x0C */
	uint8_t stateWords[0x7C];	/* +0x10..+0x8B */
};

struct MusicCorePublicSlotInfo {
	uint8_t slotId;			/* +0x00 */
	int8_t playerType;		/* +0x01 */
	uint8_t priorityState;		/* +0x02 */
	uint8_t headerPad[13];		/* +0x03..+0x0F */
	int16_t slotIndex;		/* +0x10 */
	uint8_t statusPad[2];		/* +0x12..+0x13 */
	int statusA;			/* +0x14 */
	int statusB;			/* +0x18 */
	uint32_t words[28];		/* +0x1C..+0x8B */
};

struct MusicCorePlayerStateData {
	int headerTag;			/* +0x00 */
	int stateCode;			/* +0x04 */
	int64_t durationUs;		/* +0x08 */
	int64_t positionUs;		/* +0x10 */
	int64_t seekTargetUs;		/* +0x18 */
	int codecMode;			/* +0x20 */
	int codecFlags;			/* +0x24 */
	int paramA;			/* +0x28 */
	int paramB;			/* +0x2C */
	int paramC;			/* +0x30 */
	int mediaFlags;			/* +0x34 */
	int codecExtra[4];		/* +0x38..+0x47 */
	void *mediaSource;		/* +0x48 */
	int playParamA;			/* +0x4C */
	int playParamB;			/* +0x50 */
	int loopCount;			/* +0x54 */
	int repeatMode;			/* +0x58 */
	int shuffleMode;		/* +0x5C */
	int volume;			/* +0x60 */
	int panLevel;			/* +0x64 */
	int fadeLevel;			/* +0x68 */
	int sampleRate;			/* +0x6C */
	int channels;			/* +0x70 */
	int bitrate;			/* +0x74 */
	int mediaFormat;		/* +0x78 */
	int eqMode;			/* +0x7C */
	int speedMode;			/* +0x80 */
	int errorDetail;		/* +0x84 */
};

struct MusicCoreMetaBuf {
	void *ptr;
	uint32_t size;
};

struct MusicCoreMetaBufDesc {
	MusicCoreMetaBuf entries[3];
};

struct MusicCoreOwnerInfo {
	uint32_t id[5];
};

struct MusicCorePlayerCmd {
	uint32_t reserved[2];		/* +0x00..+0x07 */
	uint32_t tagLo;			/* +0x08 */
	union {
		uint32_t tagHi;		/* +0x0C */
		struct {
			uint16_t tagFlags;	/* +0x0C */
			uint16_t cmdCode;	/* +0x0E */
		};
	};
	void *payload;			/* +0x10 */
};

class MusicCoreOrderListFactory;
class MusicCoreDbMgr;

struct MusicCorePlayerCallbacks {
	void *stateCb;			/* +0x00 */
	void *volumeCb;			/* +0x04 */
	void *errorCb;			/* +0x08 */
	void *pauseCb;			/* +0x0C */
	void *userArg;			/* +0x10 */
};

struct MusicCoreOpenSlotReq {
	void *vtable;			/* +0x00 */
	uint32_t slotFlag;		/* +0x04 */
	int priority;			/* +0x08 */
	int ownerIds[6];		/* +0x0C..+0x23 */
};

typedef MusicCoreStateMgr MusicCoreActiveSession;

class MusicCorePlayerBase : public MusicCoreSlotBase {
public:
	MusicCorePlayerBase(int8_t type, MusicCoreEnginePool *enginePool, int maxCap,
			    int *outErr, uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCorePlayerBase();
	virtual uint32_t GetTotalSize() const;
	virtual int BindCallbacks(uint8_t slotId, const MusicCorePlayerCallbacks *cbs,
				  MusicCoreDbMgr *dbMgr, void *ownerArg);
	virtual int UnbindCallbacks();
	virtual void SetSessionMode(uint8_t mode);
	virtual uint8_t GetSessionMode() const;
	virtual int GetPriority() const;
	virtual int GetMaxCap() const;
	virtual int OpenSlot(const MusicCoreOpenSlotReq *req, uint8_t *ioFlags);
	virtual int CloseSlot(uint8_t *ioFlags);
	virtual int IsActive() const;
	virtual uint8_t GetActiveFlag() const;
	virtual int EnableB(uint8_t *ioFlags);
	virtual int DisableB(uint8_t *ioFlags);
	virtual MusicCoreSlotPriorityInfo GetPriorityInfo() const;
	virtual bool CanStartSession() const;
	virtual bool CheckCanStart(MusicCoreSlotPriorityInfo info) const = 0;
	virtual bool IsPlayable() const;
	virtual bool CheckPlayable(MusicCoreSlotPriorityInfo info) const = 0;
	virtual uint8_t IsMetaReady() const;
	virtual int GetMeta(MusicCoreMetaBufDesc *desc);
	virtual void OnTickActive() {}
	virtual void OnTickIdle() {}
	virtual uint8_t GetPowerTickFlag() const;
	virtual void SetPowerTickFlag(uint8_t val);
	virtual uint8_t GetAutoSuspendFlag() const;
	virtual uint8_t GetExtraFlag() const;
	virtual int HandleCmdEnableA(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdDisableA(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdStop(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdPlay(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdPause(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSuspend(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetPlayParam(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetRepeat(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetShuffle(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdLoadTrack(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdLoadUri(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetLogPath(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdResetTrack(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetVolume(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetEffect(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdSetEq(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdTrickPlay(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdReleaseAudio(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdResume(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleCmdFlushLog(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionEvent(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify1(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify3(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify4(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify5(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionNotify6(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int HandleSessionReject(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int OnSessionStateChange(int reason, uint8_t *ioFlags, uint8_t *outRestart);
	virtual int HandleDbEvent(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);
	virtual int ResumePlayback(uint32_t tagLo, uint32_t tagHi, uint8_t *ioFlags);

	int ApplyPlayParamOffline(uint32_t tagLo, uint32_t tagHi,
				  const int *params, uint8_t *ioFlags);
	int ApplyPlayParam(const int *params, int trickArg,
			   uint32_t tagLo, uint32_t tagHi,
			   uint8_t *ioFlags, uint8_t isTrick, uint8_t urgent);
	void ClearMatchingRejList(void *mediaSource);
	int FillQueryInfo(MusicCoreSlotQueryHeader *outInfo, int *outVolume, uint8_t *outHasVolume);
	int PopError(uint32_t *ioSize, int rejMode, void *outBuf, uint8_t *outHasError);
	int SetMetaReady(uint8_t enable);
	int DispatchCmd(const MusicCorePlayerCmd *cmd, uint8_t *ioFlags);

	int8_t m_type;				/* +0x04 */
	uint8_t m_slotId;			/* +0x05 */
	uint8_t m_slotAlign[2];			/* +0x06 */
	MusicCoreEnginePool *m_enginePool;	/* +0x08 */
	uint32_t m_ownerIds[5];			/* +0x0C..+0x1F */
	MusicCoreDbMgr *m_dbMgr;		/* +0x20 */
	uint32_t m_pendingOpens;		/* +0x24 */
	MusicCoreActiveSession *m_session;	/* +0x28 */
	void *m_ownerArg;			/* +0x2C */
	uint8_t m_active;			/* +0x30 */
	uint8_t m_enabledA;			/* +0x31 */
	uint8_t m_enabledB;			/* +0x32 */
	uint8_t m_audioPaused;			/* +0x33 */
	uint8_t m_sessionMode;			/* +0x34 */
	uint8_t m_modeAlign[3];			/* +0x35..+0x37 */
	int m_priority;				/* +0x38 */
	int m_maxCap;				/* +0x3C */
	int m_customLimit;			/* +0x40 */
	int m_limitAlign;			/* +0x44 */
	MusicCorePlayerStateData m_curState;	/* +0x48..+0xCF */
	int m_playState;			/* +0xD0 */
	int m_curTrackA;			/* +0xD4 */
	int m_curTrackB;			/* +0xD8 */
	int m_curStateAlign;			/* +0xDC */
	MusicCorePlayerStateData m_nextState;	/* +0xE0..+0x167 */
	uint8_t m_metaReady;			/* +0x168 */
	uint8_t m_metaAlign[7];			/* +0x169..+0x16F */
	paf::thread::Mutex m_metaMutex;		/* +0x170..+0x18F */
	MusicCoreMetaBuf m_metaBuf[3];		/* +0x190..+0x1A7 */
	paf::thread::Mutex *m_metaMutexPtr;	/* +0x1A8 */
	int m_orderListMaxCap;			/* +0x1AC */
	MusicCoreOrderListFactory *m_orderList;	/* +0x1B0 */
	int m_startTime;			/* +0x1B4 */
	MusicCoreRejList *m_rejList;		/* +0x1B8 */
	uint8_t m_hasPendingRej;		/* +0x1BC */
	uint8_t m_rejAlign[3];			/* +0x1BD..+0x1BF */
	int m_savedPlayState;			/* +0x1C0 */
	int m_rejStateA;			/* +0x1C4 */
	int m_rejStateB;			/* +0x1C8 */
	int m_extraState;			/* +0x1CC */
	uint8_t m_extraFlags;			/* +0x1D0 */
	uint8_t m_altExtraFlag;			/* +0x1D1 */
	uint8_t m_extraAlign[2];		/* +0x1D2..+0x1D3 */
	int m_slotCookie;			/* +0x1D4 */
};

struct MusicCoreCmdReply {
	int result;
	uint8_t flags;
};

struct MusicCoreCmdTag {
	uint32_t handleId;
	uint8_t slotId;
	uint8_t reserved : 7;
	uint8_t internal : 1;
	uint16_t cmdCode;
} __attribute__((aligned(8)));

struct MusicCoreRawStatusPayload {
	uint8_t raw[0x90];
} __attribute__((aligned(8)));

struct MusicCoreMetaCbPayload {
	uint8_t raw[0x828];
} __attribute__((aligned(8)));

struct MusicCorePosCbPayload {
	uint8_t slotId;
	int8_t channel;
	uint8_t pad[2];
	int position;
	int64_t trackId;
};

struct MusicCoreVolCbPayload {
	uint8_t slotId;
	int8_t channel;
	uint8_t pad[2];
	int volume;
};

struct MusicCoreSlotSnapshot {
	union {
		uint8_t raw[0x90];
		struct {
			uint8_t slotId;				/* +0x00 */
			uint8_t slotCategory;			/* +0x01 */
			int8_t preemptedState;			/* +0x02 */
			int8_t preemptedBy;			/* +0x03 */
			int bgmPriority;			/* +0x04 */
			uint8_t extraFlag;			/* +0x08 */
			uint8_t flagAlign[3];			/* +0x09..+0x0B */
			int playStatus;				/* +0x0C */
			int slotCookie;				/* +0x10 */
			int pendingEvent;			/* +0x14 */
			int errorCode;				/* +0x18 */
			int mediaFlags;				/* +0x1C */
			int playbackMode;			/* +0x20 */
			int durationAlign;			/* +0x24 */
			int64_t trackId;			/* +0x28 */
			int64_t durationUs;			/* +0x30 */
			int64_t positionUs;			/* +0x38 */
			int fields[18];				/* +0x40..+0x87 */
			int secondaryError;			/* +0x88 */
			int tailWord;				/* +0x8C */
		};
	};
};

struct MusicCoreSuspendCmdReq {
	void *vtable;				/* +0x00 */
	uint8_t suspendFlag;			/* +0x04 */
};

struct MusicCorePlaylistCmdReq {
	void *vtable;				/* +0x00 */
	const uint64_t *trackIds;		/* +0x04 */
	int trackCount;				/* +0x08 */
	int startIndex;				/* +0x0C */
};

struct MusicCoreDbStateCmdReq {
	void *vtable;				/* +0x00 */
	uint16_t headerFlags;			/* +0x04 */
	uint16_t subCode;			/* +0x06 */
	uint8_t bodyBytes[0x18];		/* +0x08..+0x1F */
	uint8_t stateFlag;			/* +0x20 */
};

/* vtable 0x81532E88 */
struct MusicCoreBgmPrioCmdReq {
	int priority;				/* +0x04 */
	uint8_t enableFlag;			/* +0x08 */
	MusicCoreBgmPrioCmdReq(int prio, uint8_t enable) : priority(prio), enableFlag(enable) {}
	virtual ~MusicCoreBgmPrioCmdReq() {}
};

/* vtable 0x81532E98 */
struct MusicCoreNotify6CmdReq {
	int flagA;				/* +0x04 */
	int flagB;				/* +0x08 */
	MusicCoreNotify6CmdReq(int a, int b) : flagA(a), flagB(b) {}
	virtual ~MusicCoreNotify6CmdReq() {}
};

struct MusicCoreCbArgCmdReq {
	void *vtable;				/* +0x00 */
	uint32_t primaryVal;			/* +0x04 */
	uint32_t secondaryVal;			/* +0x08 */
};

class MusicCoreEngine {
public:
	MusicCoreEngine(MusicCoreEnginePool *pool, int *outErr, uint32_t bufSize);
	virtual ~MusicCoreEngine();
	virtual uint32_t GetTotalSize() const;

	int Start();
	int Stop();
	int RunLoop();
	static int ThreadEntry(SceSize args, void *argp);

	MusicCorePlayerBase *GetPlayerSlot(uint8_t slotId, uint8_t requireActive);
	int GetMeta(uint8_t slotId, MusicCoreMetaBufDesc *desc);
	int GetSlotPriorityInfo(uint8_t slotId, uint8_t *outPreemptedBy, int *outBgmPriority);
	int QuerySlotInfo(uint8_t slotId, MusicCoreSlotQueryHeader *outInfo,
			  int *outVolume, uint8_t *outHasVolume,
			  uint32_t *ioErrSize, void *outErrBuf, uint8_t *outHasError, int rejMode);
	int SendCommand(MusicCoreCmdTag cmdTag,
			const void *reqData, uint32_t reqSize,
			SceUInt *timeout, MusicCoreCmdReply *outReply);
	int SetAudioMute(uint8_t muted, uint32_t *outDelayMs);

	void ResetSnapshot(MusicCoreSlotSnapshot *snap);
	int DispatchCmd(uint32_t handleId, uint8_t slotId, uint8_t flags, uint16_t cmdCode,
			const void *reqBuf, uint32_t reqSize,
			MusicCoreCmdReply *outReply, uint8_t *ioEventFlags);
	void NotifySystemState(uint8_t force);
	int PrepareUriWorkBuf(MusicCorePlayerCmd *cmd);
	int HasSystemStateChanged(const MusicCoreSystemStateReport *report);
	int NotifyAllSlots();
	int MapError(int errCode);
	int EnqueueInternalEvent(uint32_t handleId, uint8_t slotId, uint16_t cmdCode,
				 const void *payload, uint32_t size);
	void UpdateSnapshotSlot(int slotType, const MusicCoreSlotQueryHeader *hdr);

	MusicCorePlayerBase *FindInactiveSlot(int8_t slotType);
	MusicCorePlayerBase *FindBusySlot(int8_t slotType);
	MusicCorePlayerBase *GetSlotByCategory(int8_t slotType, uint8_t index, uint8_t requireActive);
	int HandleCmdOpenSlot(const MusicCoreMsgItem *item, MusicCoreCmdReply *outReply, uint8_t *ioFlags);
	int HandleCmdCloseSlot(const MusicCoreMsgItem *item, uint8_t *ioFlags);
	int HandleCmdSuspendAll(const MusicCoreMsgItem *item, uint8_t *ioFlags);
	int HandleCmdSetPlaylist(const MusicCoreMsgItem *item);
	int HandleCmdSelectSlot(const MusicCoreMsgItem *item, uint8_t *ioFlags);
	int HandleCmdDbState(const MusicCoreMsgItem *item, uint8_t *ioFlags);
	MusicCorePlayerBase *SelectTopPrioritySlot(int minPriority);
	int HandleCmdBgmPriority(const MusicCoreMsgItem *item, uint8_t *ioFlags);
	int HasActiveMetaReady();
	int ApplyBgmPriority();
	int SwitchActiveSlot(uint8_t *ioFlags, int argA, int argB, uint8_t argC);
	int HandleEngineCmd(const MusicCoreMsgItem *item, MusicCoreCmdReply *outReply, uint8_t *ioFlags);
	int SendDeferredInternal(const MusicCoreMsgItem *item);
	bool IsCmdBlockedByPending(const MusicCoreMsgItem *item);
	int SaveSlotSnapshot(const MusicCoreSlotSnapshot *snap);
	int DidSlotTrackChange(const MusicCoreSlotSnapshot *snap);
	int DidSlotSnapshotChange(const MusicCoreSlotSnapshot *snap);
	static int OnSlotStatusUpdate(MusicCoreSlotSnapshot snap, MusicCoreEngine *engine, uint8_t forceNotify);

	static void OnStateMgrResponse(const void *resp, void *userArg);
	static int OnStateMgrEvent(const void *ev, void *userArg, int mode);
	static int OnAudioOutAdopt(void *userArg, int priority, int enableFlag);
	static int OnAudioOutFadeDone(void *userArg, int flagA, int flagB);
	static void OnDbMgrResponse(const void *resp, void *userArg);
	static void OnDbMgrEvent(const void *ev, void *userArg);
	static int OnPlayerState(const void *pkt, void *userArg);
	static int OnPlayerVolume(const void *pkt, void *userArg);
	static void OnPlayerError(int kind, const void *metaBuf,
				  const MusicCoreSlotQueryHeader *hdr,
				  int errCode, void *userArg);
	static void OnShellSuspendEvent(int eventId, const void *data, SceSize size, void *userArg);
	static void OnShellResumeEvent(int eventId, const void *data, SceSize size, void *userArg);

	MusicCoreEnginePool *m_pool;		/* +0x04 */
	SceUID m_threadId;			/* +0x08 */
	SceUID m_waitSema;			/* +0x0C */
	int m_initErr;				/* +0x10 */
	int m_alignPad;				/* +0x14 */
	paf::thread::Mutex m_mutex;		/* +0x18..+0x37 */
	paf::thread::Mutex m_ackMutex;		/* +0x38..+0x57 */
	paf::thread::Cond m_ackCond;		/* +0x58..+0x6B */
	MusicCoreAckNotifier m_ackNotifier;	/* +0x6C..+0x7B */
	MusicCoreMsgQueue *m_cmdQueue;		/* +0x7C */
	void *m_statusCb;			/* +0x80 */
	uint32_t m_statusIntervalUs;		/* +0x84 */
	void *m_posCb;				/* +0x88 */
	uint32_t m_posIntervalUs;		/* +0x8C */
	void *m_metaCb;				/* +0x90 */
	void *m_volumeCb;			/* +0x94 */
	void *m_imposeCb;			/* +0x98 */
	uint32_t m_callbackPad;			/* +0x9C */
	MusicCoreStateMgr m_stateMgr;		/* +0xA0..+0x132F */
	MusicCoreDbMgr m_dbMgr;			/* +0x1330..+0x14C7 */
	MusicCorePlayerBase *m_curSlot;		/* +0x14C8 */
	uint8_t m_curSlotActive;		/* +0x14CC */
	uint8_t m_curSlotAlign[0x03];		/* +0x14CD..+0x14CF */
	MusicCoreSlotPool *m_type1Pool;		/* +0x14D0 */
	uint8_t m_appSlotId;			/* +0x14D4 */
	uint8_t m_appSlotAlign[0x03];		/* +0x14D5..+0x14D7 */
	MusicCoreSlotPool *m_type0Pool;		/* +0x14D8 */
	uint8_t m_bgmSlotId;			/* +0x14DC */
	uint8_t m_bgmSlotAlign[0x03];		/* +0x14DD..+0x14DF */
	MusicCoreSlotPool *m_type2Pool;		/* +0x14E0 */
	uint8_t m_exSlotId;			/* +0x14E4 */
	uint8_t m_exSlotAlign[0x03];		/* +0x14E5..+0x14E7 */
	MusicCoreAudioOutput m_audioOutput;	/* +0x14E8..+0x15C7 */
	int m_audioState;			/* +0x15C8 */
	uint8_t m_snapAlign[4];			/* +0x15CC..+0x15CF */
	MusicCoreSlotSnapshot m_snapshots[11];	/* +0x15D0..+0x1BFF */
	MusicCoreSystemStateReport m_systemState; /* +0x1C00..+0x1C47 */
	uint8_t m_flagsA;			/* +0x1C48 */
	uint8_t m_flagsB;			/* +0x1C49 */
	uint8_t m_flagsC;			/* +0x1C4A */
	uint8_t m_flagsD;			/* +0x1C4B */
	int m_exclusiveActive;			/* +0x1C4C */
	uint8_t m_muteFlag;			/* +0x1C50 */
	uint8_t m_muteAlign[3];			/* +0x1C51..+0x1C53 */
	MusicCoreMsgQueue *m_storedQueue;	/* +0x1C54 */
	uint8_t m_activeType;			/* +0x1C58 */
	uint8_t m_activeFlag;			/* +0x1C59 */
	uint8_t m_activePad[6];			/* +0x1C5A..+0x1C5F */
	MusicCoreIdleTracker m_idleTracker;	/* +0x1C60..+0x1C6F */
	uint8_t m_shellSuspended;		/* +0x1C70 */
	uint8_t m_suspendPad[3];		/* +0x1C71..+0x1C73 */
	uint8_t m_stopRequested;		/* +0x1C74 */
	uint8_t m_tailPad[3];			/* +0x1C75..+0x1C77 */
};

extern MusicCoreEngine *g_musicEngine;

int musicCoreEngineInit();
int musicCoreEngineTerm();

int musicCoreEngineQuerySlotInfo(uint8_t slotId, MusicCorePublicSlotInfo *outInfo,
				 int *outVolume, uint8_t *outHasVolume);
int musicCoreEngineQuerySlotError(uint8_t slotId, int unusedArg, int *outErrorKind,
				  void *outErrBuf, uint8_t *outHasError);
int musicCoreEngineSetAudioMute(uint8_t muted, uint32_t *outDelayMs);
int musicCoreEngineSetRepeatMode(int handleId, uint8_t slotId, int mode);
int musicCoreEngineSetShuffleMode(int handleId, uint8_t slotId, int enable);
int musicCoreEngineSetEqMode(int handleId, uint8_t slotId, int mode);
int musicCoreEngineOpenSlot(int handleId, uint8_t slotType, int priority, uint8_t *outSlotId);
int musicCoreEngineOpenSlotWithOwner(int handleId, uint8_t slotType, int priority,
				     uint8_t *outSlotId, const int *ownerIds);
int musicCoreEngineCloseSlot(int handleId, uint8_t slotId);
int musicCoreEngineStopSlot(int handleId, uint8_t slotId);
int musicCoreEngineSetPauseCb(int handleId, void *cb);
int musicCoreEngineSetImposeCb(int handleId, void *cb);
int musicCoreEngineSetStatusCb(int handleId, void *cb);
int musicCoreEngineSetVolumeCb(int handleId, void *cb);
int musicCoreEngineSetPosCb(int handleId, void *cb, uint32_t intervalUs);
int musicCoreEngineSetMetaCb(int handleId, void *cb);
int musicCoreEngineSetDefaultMuteFlag(int handleId);
int musicCoreEngineSetMuteFlag(int handleId, uint8_t flag);
int musicCoreEngineClearMuteFlag(int handleId);
int musicCoreEngineSetConfig(int handleId, const void *configBuf, int paramB, int paramC);
int musicCoreEngineGetMeta(uint8_t slotId, MusicCoreMetaBuf *outBufs);
int musicCoreEngineLoadTrack(int handleId, uint8_t slotId, const void *trackDesc);
int musicCoreEngineLoadUri(int handleId, uint8_t slotId, const char *uri, int uriFlags);
int musicCoreEngineStopPlayback(int handleId, uint8_t slotId);
int musicCoreEnginePlay(int handleId, uint8_t slotId, int startParam);
int musicCoreEnginePause(int handleId, uint8_t slotId, uint8_t pauseFlag, int pauseParam);
int musicCoreEngineSetPlayParam(int handleId, uint8_t slotId, const int *playParams);
int musicCoreEngineSeek(int handleId, uint8_t slotId, int targetMs);
int musicCoreEngineSetEffect(int handleId, uint8_t slotId, int effectMode,
			     int effectParamA, int effectParamB, int effectParamC);
int musicCoreEngineSuspend(int handleId, uint8_t slotId);
int musicCoreEngineTrickPlay(int handleId, uint8_t slotId, const int *playParams, int trickArg);
int musicCoreEngineReleaseAudio(int handleId, uint8_t slotId);
int musicCoreEngineResume(int handleId, uint8_t slotId);

#endif /* MUSICCORE_ENGINE_H */
