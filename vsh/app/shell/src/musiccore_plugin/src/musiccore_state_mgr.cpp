/*
 * musiccore_state_mgr.cpp: MusicCore state manager thread & 33-slot command API
 * (3.650.011-CEX: 0x811E2130..0x811E466F, vtable 0x81533128).
 */
#include "musiccore_state_mgr.h"
#include "musiccore_heap.h"
#include <std/new>
#include <std/string.h>
#include <string.h>
#include <kernel/threadmgr.h>

extern "C" {
int sceKernelSignalSema(SceUID semaid, int signal);
int sceKernelDeleteSema(SceUID semaid);
int sceKernelDeleteThread(SceUID thid);
int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);
}

static inline MusicCoreStateCmdTag makeCmdTag(uint32_t handleId, uint16_t cmdCode,
					 uint8_t urgent, uint32_t tagHi)
{
	MusicCoreStateCmdTag tag;
	uint32_t hi = (tagHi & 0x7FFFu) | ((uint32_t)(urgent & 1u) << 15) | ((uint32_t)cmdCode << 16);
	tag.raw = (uint64_t)handleId | ((uint64_t)hi << 32);
	return tag;
}

static inline MusicCoreStateCmdTag makeEventTag(uint16_t cmdCode)
{
	MusicCoreStateCmdTag tag;
	tag.handleId = 0;
	tag.channel = 0;
	tag.reserved = 0;
	tag.urgent = 1;
	tag.cmdCode = cmdCode;
	return tag;
}

/* 0x811E2130 */
MusicCoreStateMgr::MusicCoreStateMgr()
	: m_waitSema(-1),
	  m_threadId(-1),
	  m_msgQueue(NULL),
	  m_cmdResponseCb(NULL),
	  m_eventNotifyCb(NULL),
	  m_cbUserArg(NULL),
	  m_sm(this),
	  m_codecHelper()
{
	for (int i = 0; i < 8; i++)
		m_extraData[i] = 0;

	SceUID sema = sceKernelCreateSema("SceShellMusicCoreStateMgrWait", 0, 0, 1, NULL);
	if (sema >= 0) {
		m_waitSema = sema;
		m_cmdResponseCb = NULL;
		m_eventNotifyCb = NULL;
		m_cbUserArg = NULL;
	}
}

/* 0x811E21E4 */
int MusicCoreStateMgr::SendCmd(MusicCoreStateCmdTag tag, const void *payload,
			       uint32_t payloadSize, uint8_t defer)
{
	if (m_threadId == -1)
		return MUSICCORE_MQ_NOT_INIT;
	if (m_msgQueue == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (payloadSize != 0 && payload == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	MusicCoreMsgItem *item = NULL;
	int ret = m_msgQueue->AllocItem(&item, NULL);
	if (ret == 0) {
		if (item == NULL) {
			ret = MUSICCORE_MQ_NOT_INIT;
		} else if (payloadSize > item->reqCapacity) {
			ret = MUSICCORE_MQ_NO_MEM;
		} else {
			item->cmdHandleId = tag.handleId;
			item->cmdChannel = tag.channel;
			item->cmdFlags = (uint8_t)((tag.urgent << 7) | (tag.reserved & 0x7Fu));
			item->cmdCode = tag.cmdCode;
			item->reqSize = payloadSize;
			sce_paf_memset(item->reqBuf, 0, item->reqCapacity);
			sce_paf_memcpy(item->reqBuf, payload, item->reqSize);
			item->resSize = 0;
			if (defer == 1)
				ret = m_msgQueue->EnqueueDeferred(item, NULL);
			else
				ret = m_msgQueue->EnqueueAndWait(item, NULL, NULL);
			if (ret == 0)
				return 0;
		}
	}
	if (item != NULL)
		m_msgQueue->FreeItem(item, NULL);
	return ret;
}

/* 0x811E22DA */
int MusicCoreStateMgr::Stop()
{
	if (m_threadId != -1) {
		MusicCoreStateCmdPayload payload;
		payload.InitDefaults();
		MusicCoreStateCmdTag tag = makeEventTag(0x8100u);
		SendCmd(tag, &payload, sizeof(payload), 0);
		if (sceKernelWaitThreadEnd(m_threadId, NULL, NULL) >= 0)
			sceKernelDeleteThread(m_threadId);
		m_threadId = -1;
	}
	if (m_msgQueue != NULL) {
		m_msgQueue->~MusicCoreMsgQueue();
		void *ptr = m_msgQueue;
		m_msgQueue = NULL;
		musicCoreFree(ptr);
	}
	m_codecHelper.SetAudioCallbacks(NULL, NULL, NULL, NULL);
	m_codecHelper.SetCallbacks(NULL, NULL, NULL, NULL, NULL);
	m_cmdResponseCb = NULL;
	m_eventNotifyCb = NULL;
	m_cbUserArg = NULL;
	return 0;
}

/* 0x811E2414 / 0x811E2454 */
MusicCoreStateMgr::~MusicCoreStateMgr()
{
	Stop();
	sceKernelDeleteSema(m_waitSema);
}

/* 0x811E2498 */
int MusicCoreStateMgr::Start(const MusicCoreStateMgrCallbacks *cbs,
			     MusicCoreAudioOutput *audioOut)
{
	if (cbs->cmdResponseCb == NULL || cbs->eventNotifyCb == NULL || cbs->userArg == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	m_cmdResponseCb = cbs->cmdResponseCb;
	m_eventNotifyCb = cbs->eventNotifyCb;
	m_cbUserArg = cbs->userArg;

	int err = 0;
	int ret = audioOut->SetProgressCallback(
		reinterpret_cast<MusicCoreAudioOutput::ProgressCb>(AudioProgressThunk), this);
	if (ret != 0)
		return ret;

	ret = m_codecHelper.SetCallbacks(
		reinterpret_cast<void *>(audioOut->m_fnStart),
		reinterpret_cast<void *>(audioOut->m_fnStop),
		reinterpret_cast<void *>(audioOut->m_fnPushPcm),
		reinterpret_cast<void *>(audioOut->m_fnFlush),
		audioOut);
	if (ret != 0)
		return ret;

	ret = m_codecHelper.SetAudioCallbacks(
		reinterpret_cast<void *>(CodecTrackChangedThunk),
		reinterpret_cast<void *>(CodecErrorThunk),
		reinterpret_cast<void *>(CodecEndOfTrackThunk),
		this);
	if (ret != 0)
		return ret;

	ret = m_sm.BindSubsystems(audioOut, &m_codecHelper, m_extraData);
	if (ret != 0)
		return ret;

	uint32_t mqSize = MusicCoreMsgQueue::CalcBufferSize(sizeof(MusicCoreStateCmdPayload), 0, 64u);
	void *mqMem = musicCoreMalloc(mqSize);
	if (mqMem == NULL)
		return MUSICCORE_MQ_NO_MEM;

	MusicCoreMsgQueue *mq = new (mqMem) MusicCoreMsgQueue(
		"SceShellMusicCoreStateMgrThr", sizeof(MusicCoreStateCmdPayload), 0, 64u, &err, mqSize);
	if (mq == NULL)
		return MUSICCORE_MQ_NO_MEM;
	if (err != 0)
		return err;

	m_msgQueue = mq;
	SceUID thid = sceKernelCreateThread("SceShellMusicCoreStateManager",
					    ThreadEntry, 0x100000EF, 0x5000u, 0, 0, NULL);
	if (thid < 0)
		return thid;

	MusicCoreStateMgr *argSelf = this;
	ret = sceKernelStartThread(thid, sizeof(argSelf), &argSelf);
	if (ret != 0)
		return ret;

	ret = sceKernelWaitSema(m_waitSema, 1, NULL);
	if (ret < 0)
		return ret;

	m_threadId = thid;
	return err;
}

/* 0x811E261C */
int MusicCoreStateMgr::PostCmdOpen(const void *initState, int extra, int playlistArg,
				   uint32_t tagLo, uint32_t tagHi, uint8_t urgent,
				   uint8_t defer)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	if (initState != NULL)
		memcpy(&payload.snapshot, initState, sizeof(payload.snapshot));
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	payload.extraWord = extra;
	payload.playlistArg = playlistArg;
	return SendCmd(makeCmdTag(tagLo, 0x1101u, urgent, 0), &payload, sizeof(payload), defer);
}

/* 0x811E27B0 */
int MusicCoreStateMgr::PostCmdClose(int mode, uint32_t tagLo, uint32_t tagHi,
				    uint8_t urgent, uint8_t flag)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.openMode = mode;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	payload.flagByteB = flag;
	return SendCmd(makeCmdTag(tagLo, 0x1102u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E28B8 */
int MusicCoreStateMgr::PostCmdSkip(const int *params, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent)
{
	if (params == NULL)
		return MUSICCORE_MQ_BAD_PARAM;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	payload.paramTrackStep = params[0];
	payload.paramVolume = params[1];
	payload.paramStartMs = params[2];
	payload.paramEndMs = params[3];
	payload.paramPosMs = params[4];
	return SendCmd(makeCmdTag(tagLo, 0x110Bu, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E29B2 */
int MusicCoreStateMgr::PostCmdPlay(int speed, uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramSpeed = speed;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1105u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E2AA8 */
int MusicCoreStateMgr::PostCmdStop(uint8_t fadeFlag, int repeatArg, int unused,
				   uint32_t tagLo, uint32_t tagHi,
				   uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.fadeFlag = fadeFlag;
	payload.paramSpeed = repeatArg;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1106u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E2BAC */
int MusicCoreStateMgr::PostCmdPause(int unused, uint32_t tagLo, uint32_t tagHi,
				    uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1107u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E2C98 */
int MusicCoreStateMgr::PostCmdSetRepeat(int repeatMode, uint32_t tagLo, uint32_t tagHi,
					uint8_t urgent)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramShuffle = repeatMode;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1108u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E2D8E */
int MusicCoreStateMgr::PostCmdSetShuffle(int shuffleMode, uint32_t tagLo, uint32_t tagHi,
					 uint8_t urgent)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramSpeed = shuffleMode;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1109u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E2E84 */
int MusicCoreStateMgr::PostCmdSuspend(int unused, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1103u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E2F70 */
int MusicCoreStateMgr::PostCmdLoadTrack(int playlistArg, uint32_t tagLo, uint32_t tagHi,
					int paramSpeed, uint8_t urgent, uint8_t defer,
					uint8_t flag)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.playlistArg = playlistArg;
	payload.paramSpeed = paramSpeed;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	payload.flagByteB = flag;
	return SendCmd(makeCmdTag(tagLo, 0x1104u, urgent, 0), &payload, sizeof(payload), defer);
}

/* 0x811E309A */
int MusicCoreStateMgr::PostCmdSetVolume(int volTarget, int volDuration, int unused,
					uint32_t tagLo, uint32_t tagHi,
					uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramVolTarget = volTarget;
	payload.paramVolDuration = volDuration;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x110Cu, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E319C */
int MusicCoreStateMgr::PostCmdSetEffect(int a, int b, int c, int d,
					int unused, uint32_t tagLo, uint32_t tagHi,
					uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramEffectA = a;
	payload.paramEffectB = b;
	payload.paramEffectC = c;
	payload.paramEffectD = d;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x110Du, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E32A2 */
int MusicCoreStateMgr::PostCmdSetEq(int eqMode, uint32_t tagLo, uint32_t tagHi,
				    uint8_t urgent)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramBgmPriority = eqMode;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x110Eu, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E3398 */
int MusicCoreStateMgr::PostCmdTrickPlay(const int *params, int trickArg, int unused,
					uint32_t tagLo, uint32_t tagHi,
					uint8_t urgent)
{
	(void)unused;
	if (params == NULL)
		return MUSICCORE_MQ_BAD_PARAM;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramTrackStep = params[0];
	payload.paramVolume = params[1];
	payload.paramStartMs = params[2];
	payload.paramEndMs = params[3];
	payload.paramPosMs = params[4];
	payload.paramSpeed = trickArg;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1111u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E34A2 */
int MusicCoreStateMgr::PostCmdSeek(int posMs, uint32_t tagLo, uint32_t tagHi,
				   int speed, uint8_t urgent)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.repeatArg = posMs;
	payload.paramSpeed = speed;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1112u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E35A8 */
int MusicCoreStateMgr::PostCmdNotify2(int unused, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1202u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E3694 */
int MusicCoreStateMgr::PostCmdNotify1(int mode, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.paramAlc = mode;
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1201u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E378A */
int MusicCoreStateMgr::PostCmdNotify0(int unused, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1200u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E3876 */
int MusicCoreStateMgr::PostCmdNotify4(int unused, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1204u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E3962 */
int MusicCoreStateMgr::PostCmdNotify5(int unused, uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	return SendCmd(makeCmdTag(tagLo, 0x1205u, urgent, (uint8_t)tagHi), &payload, sizeof(payload), 0);
}

/* 0x811E3A58 */
int MusicCoreStateMgr::PostCmdNotify6(int flagA, int flagB, int unused,
				      uint32_t tagLo, uint32_t tagHi,
				      uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	payload.flagByteC = (flagA == 1 || flagB == 1) ? 1u : 0u;
	return SendCmd(makeCmdTag(tagLo, 0x1206u, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E3B6A */
int MusicCoreStateMgr::PostCmdResetTrack(int unused, uint32_t tagLo, uint32_t tagHi,
					 uint8_t flag, uint8_t urgent)
{
	(void)unused;
	MusicCoreStateCmdPayload payload;
	payload.InitDefaults();
	payload.tagLo = tagLo;
	payload.tagHi = tagHi;
	payload.flagByte = flag;
	return SendCmd(makeCmdTag(tagLo, 0x110Fu, urgent, 0), &payload, sizeof(payload), 0);
}

/* 0x811E3C68 */
int MusicCoreStateMgr::CheckDeferItem(MusicCoreMsgItem *item, uint8_t *outDeferred)
{
	if (item == NULL || outDeferred == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	*outDeferred = 0;
	uint16_t waitCmd = 0x1100u;
	bool defer = m_sm.ShouldDeferCmd(item->cmdCode, &waitCmd);
	*outDeferred = defer ? 1u : 0u;
	if (!defer)
		return 0;

	int ret = m_msgQueue->RequeueItem(item, 1);
	if (ret != 0)
		return ret;

	for (uint32_t idx = 1; ; idx++) {
		MusicCoreMsgItem *candidate = NULL;
		ret = m_msgQueue->GetItemAt(&candidate, idx);
		if (ret != 0)
			return ret;
		if (candidate->cmdCode == waitCmd) {
			ret = m_msgQueue->MoveItemTo(candidate, 0);
			if (ret == 0) {
				uint32_t pending = m_msgQueue->GetPendingSignalCount();
				if (pending != 0)
					m_msgQueue->FlushDeferredSignals(pending);
			}
			return ret;
		}
	}
}

/* 0x811E3D38 */
int MusicCoreStateMgr::WorkerLoop()
{
	int ret = sceKernelSignalSema(m_waitSema, 1);
	if (ret < 0)
		return ret;

	MusicCoreStateCmdPayload cmdPayload;
	cmdPayload.InitDefaults();
	bool isIdle = false;
	uint8_t stopRequested = 0;

	for (;;) {
		MusicCoreMsgItem *item = NULL;
		for (;;) {
			item = NULL;
			int deqRet = m_msgQueue->DequeueItem(&item, NULL);
			if (deqRet == 0)
				break;
			if (deqRet != MUSICCORE_MQ_TIMEOUT && deqRet != MUSICCORE_MQ_WAIT_TIMEOUT)
				return 0;
			sceKernelDelayThread(5000);
		}
		if (item == NULL)
			continue;
		if (item->reqSize > sizeof(cmdPayload)) {
			m_msgQueue->CompleteItem(item);
			continue;
		}

		MusicCoreStateCmdTag tag;
		tag.handleId = item->cmdHandleId;
		tag.channel = item->cmdChannel;
		tag.reserved = item->cmdFlags & 0x7Fu;
		tag.urgent = (item->cmdFlags >> 7) & 1u;
		tag.cmdCode = item->cmdCode;

		sce_paf_memset(&cmdPayload, 0, sizeof(cmdPayload));
		sce_paf_memcpy(&cmdPayload, item->reqBuf, sizeof(cmdPayload));

		uint8_t deferred = 0;
		if (CheckDeferItem(item, &deferred) != 0)
			return 0;
		if (deferred == 1)
			continue;

		m_msgQueue->CompleteItem(item);
		item = NULL;

		if ((tag.cmdCode & 0x8000u) != 0) {
			if (tag.cmdCode == 0x8100u) {
				stopRequested = 1;
				if (isIdle)
					return 0;
				MusicCoreStateCmdPayload closeReq;
				closeReq.InitDefaults();
				MusicCoreStateSnapshot closeSnap;
				closeSnap.InitDefaults();
				int closeStatus[3] = { 7, -1, -1 };
				uint8_t closeFlag = 0;
				m_sm.DispatchCmd(0x1102u, &closeReq, &closeSnap, closeStatus, &closeFlag);
				if (closeSnap.stateCode == 0)
					return 0;
				isIdle = false;
			}
			continue;
		}

		MusicCoreStateResponse resp;
		resp.snapshot.InitDefaults();
		resp.extraOut[0] = 7;
		resp.extraOut[1] = -1;
		resp.extraOut[2] = -1;
		uint8_t outFlag = 0;
		int dispRet = m_sm.DispatchCmd(tag.cmdCode, &cmdPayload, &resp.snapshot,
					       resp.extraOut, &outFlag);
		resp.tag = tag;
		resp.resultCode = dispRet;
		resp.extraOut[4 - 2] = (int)cmdPayload.tagLo;
		resp.extraOut[4 - 1] = (int)cmdPayload.tagHi;
		m_cmdResponseCb(&resp, m_cbUserArg);
		isIdle = (resp.snapshot.stateCode == 0);
		if (stopRequested == 1) {
			if (isIdle)
				return 0;
			MusicCoreStateCmdPayload closeReq;
			closeReq.InitDefaults();
			MusicCoreStateSnapshot closeSnap;
			closeSnap.InitDefaults();
			int closeStatus[3] = { 7, -1, -1 };
			uint8_t closeFlag = 0;
			m_sm.DispatchCmd(0x1102u, &closeReq, &closeSnap, closeStatus, &closeFlag);
			if (closeSnap.stateCode == 0)
				return 0;
			isIdle = false;
		}
	}
}

/* 0x811E4020 */
int MusicCoreStateMgr::ThreadEntry(SceSize args, void *argp)
{
	(void)args;
	MusicCoreStateMgr *self = *reinterpret_cast<MusicCoreStateMgr **>(argp);
	int ret = 0;
	if (self != NULL)
		ret = self->WorkerLoop();
	SceThreadmgrCoredumpTime_sceKernelExitThread(1);
	return ret;
}

static inline void initEventSnapshot(MusicCoreStateSnapshot &s)
{
	s.stateCode = 0;
	s.subState = 0;
	s.trackIdLo = 0xFFFFFFFFu;
	s.trackIdHi = 0xFFFFFFFFu;
	s.contentIdLo = 0xFFFFFFFFu;
	s.contentIdHi = 0xFFFFFFFFu;
	s.albumIdLo = 0xFFFFFFFFu;
	s.albumIdHi = 0xFFFFFFFFu;
	s.speed = -2;
	s.shuffleMode = 0;
	s.loopStartMs = -1;
	s.loopEndMs = -1;
	s.playPosMs = -1;
	s.durationMs = 0;
	s.flagsA = 0;
	s.flagsB = 0;
	s.flagsC = 0;
	s.trackIndex = -1;
	s.trackCount = -1;
	s.volumeMode = 1;
	s.volume = 0x8000;
	s.eqMode = 0;
	s.effectMode = 0;
	s.effectParams[0] = 0;
	s.effectParams[1] = 0;
	s.effectParams[2] = 0;
	s.alcMode = 0;
	s.fadeMode = 0;
	s.extraParamA = 0;
	s.extraParamB = 0;
}

struct MusicCoreEventPacket {
	MusicCoreStateCmdTag tag;		/* +0x00..+0x07 */
	int paramA;				/* +0x08 */
	int paramB;				/* +0x0C */
	int paramC;				/* +0x10 */
	int paramD;				/* +0x14 */
	MusicCoreStateSnapshot snapshot;	/* +0x18..+0xAB */
	int tailParam;				/* +0xAC */
};

/* 0x811E4038 */
int MusicCoreStateMgr::OnSessionStarted()
{
	if (m_eventNotifyCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	MusicCoreEventPacket pkt;
	initEventSnapshot(pkt.snapshot);
	pkt.tag = makeEventTag(0x3205u);
	return m_eventNotifyCb(&pkt, m_cbUserArg, 0);
}

/* 0x811E40FC */
int MusicCoreStateMgr::OnSessionError(int err)
{
	if (m_eventNotifyCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	MusicCoreEventPacket pkt;
	initEventSnapshot(pkt.snapshot);
	pkt.tag = makeEventTag(0x3204u);
	pkt.paramA = err;
	return m_eventNotifyCb(&pkt, m_cbUserArg, 0);
}

/* 0x811E41C2 */
int MusicCoreStateMgr::OnVolumeUpdated(int pos)
{
	if (m_sm.m_curState != NULL)
		m_sm.m_curState->UpdateCachedVolume(pos);
	return 0;
}

/* 0x811E41D4 */
int MusicCoreStateMgr::OnTrackEnded()
{
	if (m_eventNotifyCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	MusicCoreEventPacket pkt;
	initEventSnapshot(pkt.snapshot);
	pkt.tag = makeEventTag(0x3201u);
	return m_eventNotifyCb(&pkt, m_cbUserArg, 0);
}

/* 0x811E4298 */
int MusicCoreStateMgr::OnTrackChanged(const void *info)
{
	if (m_eventNotifyCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	MusicCoreEventPacket pkt;
	initEventSnapshot(pkt.snapshot);
	pkt.tag = makeEventTag(0x3203u);
	if (info != NULL) {
		const int *src = reinterpret_cast<const int *>(info);
		pkt.snapshot.trackIdLo = (uint32_t)src[0];
		pkt.snapshot.trackIdHi = (uint32_t)src[1];
		pkt.snapshot.contentIdLo = (uint32_t)src[2];
		pkt.snapshot.contentIdHi = (uint32_t)src[3];
		pkt.snapshot.shuffleMode = src[4];
		pkt.snapshot.loopStartMs = src[5];
		pkt.snapshot.loopEndMs = src[6];
		pkt.snapshot.playPosMs = src[7];
		pkt.snapshot.durationMs = src[8];
		pkt.snapshot.metaExtra[0] = src[9];
		pkt.snapshot.metaExtra[1] = src[10];
		pkt.snapshot.metaExtra[2] = src[11];
		pkt.snapshot.metaExtra[3] = src[12];
		pkt.snapshot.extraParamA = src[13];
		pkt.snapshot.volumeMode = src[14];
	}
	return m_eventNotifyCb(&pkt, m_cbUserArg, 0);
}

/* 0x811E4398 */
int MusicCoreStateMgr::OnCodecNotify(int param)
{
	if (m_eventNotifyCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	MusicCoreEventPacket pkt;
	initEventSnapshot(pkt.snapshot);
	pkt.tag = makeEventTag(0x3206u);
	pkt.snapshot.playStatus = param;
	return m_eventNotifyCb(&pkt, m_cbUserArg, 0);
}

struct MusicCorePlayStateEventPacket {
	MusicCoreStateCmdTag tag;			/* +0x00..+0x07 */
	uint8_t active;				/* +0x08 */
	uint8_t activeAlign[3];
	int state;				/* +0x0C */
	uint8_t flag;				/* +0x10 */
	uint8_t flagAlign[3];
	MusicCoreStateSnapshot snapshot;	/* +0x14..+0xA7 */
	int pending;				/* +0xA8 */
	uint8_t extra;				/* +0xAC */
	uint8_t extraAlign[3];
};

/* 0x811E445E */
int MusicCoreStateMgr::OnPlayStateChanged(uint8_t active, int state, uint8_t flag,
					  const void *data, int *ioPending, int extra)
{
	if (m_eventNotifyCb == NULL)
		return MUSICCORE_MQ_NOT_INIT;
	if (active != 1 && *ioPending == 0)
		return 0;

	MusicCorePlayStateEventPacket pkt;
	pkt.snapshot.InitDefaults();
	pkt.tag = makeEventTag(0x3207u);
	pkt.active = active;
	if (active == 1) {
		pkt.state = state;
		pkt.flag = flag;
		if (data != NULL)
			memcpy(&pkt.snapshot, data, sizeof(pkt.snapshot) - 8);
	} else {
		pkt.state = 0;
		pkt.flag = 0;
		pkt.snapshot.InitDefaults();
	}
	pkt.pending = *ioPending;
	pkt.extra = (uint8_t)extra;
	int ret = m_eventNotifyCb(&pkt, m_cbUserArg, 0);
	if (ret == 0)
		*ioPending = 0;
	return ret;
}

/* 0x811E4644 */
int MusicCoreStateMgr::CodecTrackChangedThunk(MusicCoreStateMgr *self)
{
	return self->OnTrackChanged(NULL);
}

/* 0x811E464E */
int MusicCoreStateMgr::CodecErrorThunk(MusicCoreStateMgr *self)
{
	return self->OnSessionError(0);
}

/* 0x811E4658 */
int MusicCoreStateMgr::CodecEndOfTrackThunk(MusicCoreStateMgr *self)
{
	return self->OnTrackEnded();
}

/* 0x811E4662 */
int MusicCoreStateMgr::AudioProgressThunk(MusicCoreStateMgr *self, int pos)
{
	return self->OnVolumeUpdated(pos);
}
