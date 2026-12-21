/*
 * musiccore_state_mgr.h: MusicCore state manager thread & 33-slot command API
 * (3.650.011-CEX: 0x811E2130..0x811E466F, vtable 0x81533128).
 */
#ifndef MUSICCORE_STATE_MGR_H
#define MUSICCORE_STATE_MGR_H

#include <stdint.h>
#include <scetypes.h>
#include "musiccore_msgqueue.h"
#include "musiccore_audio_output.h"
#include "musiccore_codec_helper.h"
#include "musiccore_state_machine.h"

struct MusicCoreStateMgrCallbacks {
	void (*cmdResponseCb)(const void *resp, void *userArg);		/* +0x00 */
	int (*eventNotifyCb)(const void *event, void *userArg, int mode); /* +0x04 */
	void *userArg;							/* +0x08 */
};

class MusicCoreStateMgr : public MusicCoreStateCallbackBase {
public:
	MusicCoreStateMgr();

	virtual int OnSessionStarted();
	virtual int OnSessionError(int err);
	virtual int OnVolumeUpdated(int pos);
	virtual int OnTrackEnded();
	virtual int OnTrackChanged(const void *info);
	virtual int OnCodecNotify(int param);
	virtual int OnPlayStateChanged(uint8_t active, int state,
				       uint8_t flag, const void *data,
				       int *ioPending, int extra);
	virtual ~MusicCoreStateMgr();					/* slot 7..8 (+0x1C, +0x20) */
	virtual int Start(const MusicCoreStateMgrCallbacks *cbs,
			  MusicCoreAudioOutput *audioOut);		/* slot 9 (+0x24) */
	virtual int Stop();						/* slot 10 (+0x28) */
	virtual int PostCmdOpen(const void *initState, int extra, int playlistArg,
				uint32_t tagLo, uint32_t tagHi, uint8_t urgent,
				uint8_t defer);				/* slot 11 (+0x2C) */
	virtual int PostCmdClose(int mode, uint32_t tagLo, uint32_t tagHi,
				 uint8_t urgent, uint8_t flag);		/* slot 12 (+0x30) */
	virtual int PostCmdSkip(const int *params, uint32_t tagLo, uint32_t tagHi,
				uint8_t urgent);			/* slot 13 (+0x34) */
	virtual int PostCmdPlay(int speed, uint32_t tagLo, uint32_t tagHi,
				uint8_t urgent);			/* slot 14 (+0x38) */
	virtual int PostCmdStop(uint8_t fadeFlag, int repeatArg, int unused,
				uint32_t tagLo, uint32_t tagHi,
				uint8_t urgent);			/* slot 15 (+0x3C) */
	virtual int PostCmdPause(int unused, uint32_t tagLo, uint32_t tagHi,
				 uint8_t urgent);			/* slot 16 (+0x40) */
	virtual int PostCmdSetRepeat(int repeatMode, uint32_t tagLo, uint32_t tagHi,
				     uint8_t urgent);			/* slot 17 (+0x44) */
	virtual int PostCmdSetShuffle(int shuffleMode, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent);			/* slot 18 (+0x48) */
	virtual int PostCmdSuspend(int unused, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 19 (+0x4C) */
	virtual int PostCmdLoadTrack(int playlistArg, uint32_t tagLo, uint32_t tagHi,
				     int paramSpeed, uint8_t urgent, uint8_t defer,
				     uint8_t flag);			/* slot 20 (+0x50) */
	virtual int PostCmdSetVolume(int volTarget, int volDuration, int unused,
				     uint32_t tagLo, uint32_t tagHi,
				     uint8_t urgent);			/* slot 21 (+0x54) */
	virtual int PostCmdSetEffect(int a, int b, int c, int d,
				     int unused, uint32_t tagLo, uint32_t tagHi,
				     uint8_t urgent);			/* slot 22 (+0x58) */
	virtual int PostCmdSetEq(int eqMode, uint32_t tagLo, uint32_t tagHi,
				 uint8_t urgent);			/* slot 23 (+0x5C) */
	virtual int PostCmdTrickPlay(const int *params, int trickArg, int unused,
				     uint32_t tagLo, uint32_t tagHi,
				     uint8_t urgent);			/* slot 24 (+0x60) */
	virtual int PostCmdSeek(int posMs, uint32_t tagLo, uint32_t tagHi,
				int speed, uint8_t urgent);		/* slot 25 (+0x64) */
	virtual int PostCmdNotify2(int unused, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 26 (+0x68) */
	virtual int PostCmdNotify1(int mode, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 27 (+0x6C) */
	virtual int PostCmdNotify0(int unused, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 28 (+0x70) */
	virtual int PostCmdNotify4(int unused, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 29 (+0x74) */
	virtual int PostCmdNotify5(int unused, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 30 (+0x78) */
	virtual int PostCmdNotify6(int flagA, int flagB, int unused,
				   uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent);			/* slot 31 (+0x7C) */
	virtual int PostCmdResetTrack(int unused, uint32_t tagLo, uint32_t tagHi,
				      uint8_t flag, uint8_t urgent);	/* slot 32 (+0x80) */

	int SendCmd(MusicCoreStateCmdTag tag, const void *payload, uint32_t payloadSize, uint8_t defer);
	int CheckDeferItem(MusicCoreMsgItem *item, uint8_t *outDeferred);
	int WorkerLoop();

	static int ThreadEntry(SceSize args, void *argp);
	static int CodecTrackChangedThunk(MusicCoreStateMgr *self);
	static int CodecErrorThunk(MusicCoreStateMgr *self);
	static int CodecEndOfTrackThunk(MusicCoreStateMgr *self);
	static int AudioProgressThunk(MusicCoreStateMgr *self, int pos);

	SceUID m_waitSema;			/* +0x04 */
	SceUID m_threadId;			/* +0x08 */
	MusicCoreMsgQueue *m_msgQueue;		/* +0x0C */
	void (*m_cmdResponseCb)(const void *resp, void *userArg); /* +0x10 */
	int (*m_eventNotifyCb)(const void *event, void *userArg, int mode); /* +0x14 */
	void *m_cbUserArg;			/* +0x18 */
	int m_alignPad;				/* +0x1C */
	MusicCoreSessionStateMachine m_sm;	/* +0x20..+0x1217 */
	MusicCoreCodecHelper m_codecHelper;	/* +0x1218..+0x124B */
	int m_extraAlign;			/* +0x124C */
	uint64_t m_extraData[8];		/* +0x1250..+0x128F */
};

#endif /* MUSICCORE_STATE_MGR_H */
