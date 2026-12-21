/*
 * musiccore_decoder_mgr.cpp: MusicCoreDecoderBase (DecoderMgr) state machine
 * (3.650.011-CEX: 0x811F6108..0x811F7163, 0x811F7292..0x811F7603).
 */
#include "musiccore_codec_helper.h"
#include "musiccore_pipeline.h"
#include "musiccore_heap.h"
#include "musiccore_thread.h"
#include "musiccore_thread_mgr.h"
#include <allocator/heap_allocator.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

static uint16_t s_startStageMask = 0x0110;	/* 0x81545000 */
static uint16_t s_eosStageMask = 0x0220;	/* 0x81545002 */
static uint16_t s_errStageMask = 0x0440;	/* 0x81545004 */

/* 0x811F64B6 */
__attribute__((noinline)) int MusicCoreDecoderEventQueue::Push(MusicCoreDecoderEvent ev)
{
	if (m_writeIdx < 0)
		return 66;
	m_buf[m_writeIdx] = ev;
	if (m_readIdx < 0)
		m_readIdx = m_writeIdx;
	if (m_capacity == m_writeIdx + 1) {
		if (m_readIdx != 0)
			m_writeIdx = 0;
		else
			m_writeIdx = -1;
	} else if (m_readIdx == m_writeIdx + 1) {
		m_writeIdx = -1;
	} else {
		++m_writeIdx;
	}
	return 0;
}

/* 0x811F6D94 */
int MusicCoreDecoderEventQueue::Pop(MusicCoreDecoderEvent *outEv)
{
	if (m_readIdx < 0)
		return 67;
	*outEv = m_buf[m_readIdx];
	m_buf[m_readIdx].type = 0x20000;
	m_buf[m_readIdx].err = -1;
	m_buf[m_readIdx].source = 0;
	m_buf[m_readIdx].flags = 0xFFFF;
	if (m_writeIdx < 0)
		m_writeIdx = m_readIdx;
	if (m_capacity == m_readIdx + 1) {
		if (m_writeIdx != 0)
			m_readIdx = 0;
		else
			m_readIdx = -1;
	} else if (m_writeIdx == m_readIdx + 1) {
		m_readIdx = -1;
	} else {
		++m_readIdx;
	}
	return 0;
}

/* 0x811F6108 */
MusicCoreDecoderBase::MusicCoreDecoderBase(MusicCoreParserThreadBase *parserThread,
					   MusicCorePipeBase *parserPipe,
					   MusicCoreDecoderThreadBase *decoderThread,
					   MusicCoreAIF *aif)
	: m_parserCache(parserThread),
	  m_codecObj(parserPipe),
	  m_ringBuf(decoderThread),
	  m_extraObj(aif),
	  m_unused(static_cast<MusicCoreStageInterface *>(aif)),
	  m_listener(NULL),
	  m_mgrState(1),
	  m_threadId(-1),
	  m_sema("SceShellMusicCoreDecoderMgr"),
	  m_evf("SceShellMusicCoreDecoderMgr"),
	  m_stageFlags(0),
	  m_cmd(0x10000),
	  m_cmdParser(NULL),
	  m_cmdStartMs(0),
	  m_cmdEndMs(0),
	  m_cmdSpeed(0),
	  m_cmdSeekSpeed(0),
	  m_cmdPauseParam(0),
	  m_unusedFlag(0),
	  m_pendingErr(-1),
	  m_fallbackPos(-1),
	  m_durationMs(0),
	  m_threadArg(NULL),
	  m_useThreadMgr(1)
{
	m_eventQueue.m_buf = m_eventBuf;
	m_eventQueue.m_capacity = 16;
	m_eventQueue.m_readIdx = -1;
	m_eventQueue.m_writeIdx = 0;

	if (aif != NULL)
		aif->SetPosListener(static_cast<MusicCorePosListener *>(this));

	if (decoderThread != NULL) {
		s_startStageMask |= 0x10u;
		s_eosStageMask |= 0x20u;
		s_errStageMask |= 0x40u;
	} else {
		s_startStageMask &= (uint16_t)~0x10u;
		s_eosStageMask &= (uint16_t)~0x20u;
		s_errStageMask &= (uint16_t)~0x40u;
	}

	m_threadArg = static_cast<MusicCoreDecoderBase **>(
		operator new(sizeof(MusicCoreDecoderBase *), musicCoreGetAllocator()));
	if (m_threadArg != NULL) {
		*m_threadArg = this;
		if (MusicCoreThreadMgr::GetInstance()->StartWorker(
			    3, &MusicCoreDecoderBase::ThreadEntry,
			    sizeof(MusicCoreDecoderBase *), m_threadArg, &m_threadId) != 0) {
			m_threadId = -1;
			operator delete(m_threadArg);
			m_threadArg = NULL;
		}
	}
}

/* 0x811F6272 / 0x811F62FA */
MusicCoreDecoderBase::~MusicCoreDecoderBase()
{
	m_sema.Lock();
	m_mgrState = -1;
	m_cmd = (int)0xFFF1FFFF;
	m_evf.Set(0xFFFFFFFFu);
	m_sema.Unlock();

	if (m_useThreadMgr == 1)
		MusicCoreThreadMgr::GetInstance()->JoinWorker(m_threadId);
	else
		musicCoreJoinAndDeleteThread(m_threadId);

	if (m_threadArg != NULL) {
		operator delete(m_threadArg);
		m_threadArg = NULL;
	}
}

/* 0x811F630A */
bool MusicCoreDecoderBase::IsValid()
{
	if ((uint32_t)m_threadId < 0x80000000u && m_sema.IsValid() && m_evf.IsValid())
		return true;
	return false;
}

/* 0x811F6336 */
void MusicCoreDecoderBase::HandleCmdDraining(int cmd)
{
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	switch (cmd) {
	case 0x10001:
		if (m_listener != NULL)
			m_listener->OnStartComplete(33, -1);
		break;
	case 0x10002:
		m_mgrState = 0x220;
		break;
	case 0x10003:
		parser->SetParser(reinterpret_cast<MusicCoreParserBase *>(
			static_cast<uintptr_t>(m_cmdPauseParam)));
		if (m_listener != NULL)
			m_listener->OnSeekComplete(0);
		break;
	case 0x10004:
		m_mgrState = 0x240;
		break;
	case 0x10005:
		if (m_listener != NULL)
			m_listener->OnEndOfTrack(-1, 33);
		break;
	default:
		break;
	}
}

/* 0x811F639C */
void MusicCoreDecoderBase::HandleCmdPlaying(int cmd)
{
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	MusicCoreDecoderThreadBase *dec = static_cast<MusicCoreDecoderThreadBase *>(m_ringBuf);
	MusicCoreAIF *aif = static_cast<MusicCoreAIF *>(m_extraObj);
	MusicCoreStageInterface *aifStage = static_cast<MusicCoreStageInterface *>(m_unused);

	switch (cmd) {
	case 0x10001:
		if (m_listener != NULL)
			m_listener->OnStartComplete(33, -1);
		break;
	case 0x10002:
		aifStage->Stop();
		if (dec != NULL)
			static_cast<MusicCoreThreadBase *>(dec)->Stop();
		static_cast<MusicCoreThreadBase *>(parser)->Stop();
		m_mgrState = 0x220;
		break;
	case 0x10003: {
		int err = parser->SetNextParser(reinterpret_cast<MusicCoreParserBase *>(
			static_cast<uintptr_t>(m_cmdPauseParam)));
		if (m_listener != NULL)
			m_listener->OnSeekComplete(err);
		break;
	}
	case 0x10004:
		aifStage->Stop();
		if (dec != NULL)
			static_cast<MusicCoreThreadBase *>(dec)->Stop();
		static_cast<MusicCoreThreadBase *>(parser)->Stop();
		m_mgrState = 0x41;
		break;
	case 0x10005:
		if (m_listener == NULL)
			return;
		{
			int pos = aif->GetLastPos();
			if (pos < 0) {
				int spd = parser->GetSpeed();
				if (spd > 0) {
					pos = parser->GetStartMs();
					if (pos < 0)
						pos = 0;
				} else if (spd < 0) {
					pos = parser->GetEndMs();
					if (pos < 0) {
						pos = parser->GetDurationMs();
						if (pos < 0) {
							m_listener->OnEndOfTrack(-1, -1);
							return;
						}
					}
				} else {
					m_listener->OnEndOfTrack(-1, -1);
					return;
				}
			}
			m_listener->OnEndOfTrack(pos, 0);
		}
		break;
	default:
		break;
	}
}

/* 0x811F654E */
void MusicCoreDecoderBase::HandleCmdIdle(int cmd)
{
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	MusicCorePipeBase *pipe = static_cast<MusicCorePipeBase *>(m_codecObj);
	MusicCoreDecoderThreadBase *dec = static_cast<MusicCoreDecoderThreadBase *>(m_ringBuf);
	MusicCoreAIF *aif = static_cast<MusicCoreAIF *>(m_extraObj);
	MusicCoreStageInterface *aifStage = static_cast<MusicCoreStageInterface *>(m_unused);

	switch (cmd) {
	case 0x10001: {
		int err = parser->SetParser(m_cmdParser);
		if (err != 0) {
			if (m_listener != NULL)
				m_listener->OnStartComplete(err, -1);
			return;
		}
		parser->SetSpeed(m_cmdSpeed);
		parser->SetStartMs(static_cast<int>(m_cmdStartMs));
		parser->SetEndMs(static_cast<int>(m_cmdEndMs));
		int dur = parser->GetDurationMs();
		m_durationMs = dur;
		if (dur < 0 && dur != -2) {
			if (m_listener != NULL)
				m_listener->OnStartComplete(dur, -1);
			return;
		}
		if (m_cmdSpeed > 0) {
			m_fallbackPos = (static_cast<int>(m_cmdStartMs) >= 0)
						? static_cast<int>(m_cmdStartMs) : 0;
		} else if (m_cmdSpeed < 0) {
			m_fallbackPos = (static_cast<int>(m_cmdEndMs) >= 0)
						? static_cast<int>(m_cmdEndMs) : dur;
		}
		if (dec != NULL) {
			uint32_t cfgSize = 0;
			const void *cfg = parser->GetConfig(&cfgSize);
			dec->SetConfig(cfg, cfgSize);
		}
		int errParser = static_cast<MusicCoreThreadBase *>(parser)->Start();
		int errDec = 0;
		if (dec != NULL)
			errDec = static_cast<MusicCoreThreadBase *>(dec)->Start();
		int errAif = aifStage->Start();

		uint16_t okMask = 0;
		if (errParser == 0)
			okMask |= 0x400u;
		if (errDec == 0)
			okMask |= 0x40u;
		if (errAif == 0)
			okMask |= 0x4u;

		if ((s_errStageMask & okMask) != 0) {
			if (s_errStageMask != (uint16_t)(s_errStageMask & okMask)) {
				m_sema.Lock();
				MusicCoreDecoderEvent ev;
				ev.type = -1;
				if (errParser != 0) {
					ev.source = 1;
					ev.err = errParser;
				} else if (errDec != 0) {
					ev.source = 2;
					ev.err = errDec;
				} else {
					ev.source = 3;
					ev.err = errAif;
				}
				ev.flags = m_stageFlags;
				m_eventQueue.Push(ev);
				m_sema.Unlock();
			}
			m_mgrState = 0x110;
		} else {
			if ((okMask & 4u) != 0)
				aifStage->Stop();
			if (m_listener != NULL)
				m_listener->OnStartComplete(errParser, -1);
		}
		break;
	}
	case 0x10002:
		if (pipe != NULL)
			pipe->Reset();
		if (aif != NULL)
			aif->Reset();
		if (m_listener != NULL)
			m_listener->OnStopComplete(0);
		break;
	case 0x10003:
		if (m_listener != NULL)
			m_listener->OnSeekComplete(33);
		break;
	case 0x10004:
		if (m_listener != NULL)
			m_listener->OnPauseComplete(49);
		break;
	case 0x10005:
		if (m_listener != NULL)
			m_listener->OnEndOfTrack(-1, 33);
		break;
	default:
		break;
	}
}

/* 0x811F67BC */
void MusicCoreDecoderBase::HandleEvErrorStopping(MusicCoreDecoderEvent ev)
{
	if (ev.type != 0x20002)
		return;
	MusicCorePipeBase *pipe = static_cast<MusicCorePipeBase *>(m_codecObj);
	MusicCoreAIF *aif = static_cast<MusicCoreAIF *>(m_extraObj);

	int pos = aif->GetLastPos();
	if (pos < 0)
		pos = m_fallbackPos;
	if (pipe != NULL)
		pipe->Reset();
	if (aif != NULL)
		aif->Reset();
	if (m_listener != NULL) {
		switch (m_mgrState) {
		case 0x1240:
			m_listener->OnPlaybackError(pos, static_cast<uint32_t>(m_pendingErr));
			m_listener->OnPauseComplete(m_pendingErr);
			break;
		case 0x1220:
			m_listener->OnPlaybackError(pos, static_cast<uint32_t>(m_pendingErr));
			m_listener->OnStopComplete(m_pendingErr);
			break;
		case 0x1210:
			m_listener->OnStartComplete(m_pendingErr, -1);
			break;
		case 0x1200:
			m_listener->OnPlaybackError(pos, static_cast<uint32_t>(m_pendingErr));
			break;
		default:
			break;
		}
	}
	m_mgrState = 1;
	m_pendingErr = -1;
}

/* 0x811F68A6 */
void MusicCoreDecoderBase::HandleEvSeeking(MusicCoreDecoderEvent ev)
{
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	MusicCorePipeBase *pipe = static_cast<MusicCorePipeBase *>(m_codecObj);
	MusicCoreDecoderThreadBase *dec = static_cast<MusicCoreDecoderThreadBase *>(m_ringBuf);
	MusicCoreAIF *aif = static_cast<MusicCoreAIF *>(m_extraObj);
	MusicCoreStageInterface *aifStage = static_cast<MusicCoreStageInterface *>(m_unused);

	if (ev.type == -1) {
		if (m_mgrState == 0x42) {
			aifStage->Stop();
			if (dec != NULL)
				static_cast<MusicCoreThreadBase *>(dec)->Stop();
			static_cast<MusicCoreThreadBase *>(parser)->Stop();
		}
		m_pendingErr = ev.err;
		m_mgrState = 0x1240;
		return;
	}
	switch (ev.type) {
	case 0x20001:
		if (m_mgrState == 0x42) {
			m_mgrState = 2;
			if (m_listener != NULL)
				m_listener->OnPauseComplete(0);
		}
		break;
	case 0x20002:
		if (m_mgrState == 0x41) {
			int pos = aif->GetLastPos();
			if (pipe != NULL)
				pipe->Reset();
			if (aif != NULL) {
				aif->Reset();
				aif->SetLastPos(pos);
			}
			if (pos < 0)
				pos = m_fallbackPos;
			parser->SeekMs(pos);
			parser->SetSpeed(m_cmdSeekSpeed);

			int errAif = aifStage->Start();
			int errDec = 0;
			if (dec != NULL)
				errDec = static_cast<MusicCoreThreadBase *>(dec)->Start();
			int errParser = static_cast<MusicCoreThreadBase *>(parser)->Start();

			uint16_t okMask = 0;
			if (errParser == 0)
				okMask |= 0x4u;
			if (errDec == 0)
				okMask |= 0x40u;
			if (errAif == 0)
				okMask |= 0x400u;

			if ((s_errStageMask & okMask) != 0) {
				if (s_errStageMask != (uint16_t)(s_errStageMask & okMask)) {
					m_sema.Lock();
					MusicCoreDecoderEvent errEv;
					errEv.type = -1;
					if (errParser != 0) {
						errEv.source = 3;
						errEv.err = errParser;
					} else if (errDec != 0) {
						errEv.source = 2;
						errEv.err = errDec;
					} else {
						errEv.source = 1;
						errEv.err = errAif;
					}
					errEv.flags = m_stageFlags;
					m_eventQueue.Push(errEv);
					m_sema.Unlock();
				}
				m_mgrState = 0x42;
			} else {
				if ((okMask & 4u) != 0)
					aifStage->Stop();
				if (m_listener != NULL) {
					m_listener->OnPlaybackError(pos, static_cast<uint32_t>(errAif));
					m_listener->OnPauseComplete(errAif);
				}
				m_mgrState = 1;
			}
		}
		break;
	case 0x20003:
		if (m_mgrState == 0x41)
			m_mgrState = 0x240;
		break;
	default:
		break;
	}
}

/* 0x811F6AA4 */
void MusicCoreDecoderBase::HandleEvStarting(MusicCoreDecoderEvent ev)
{
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	MusicCoreDecoderThreadBase *dec = static_cast<MusicCoreDecoderThreadBase *>(m_ringBuf);
	MusicCoreStageInterface *aifStage = static_cast<MusicCoreStageInterface *>(m_unused);

	if (ev.type == -1) {
		aifStage->Stop();
		if (dec != NULL)
			static_cast<MusicCoreThreadBase *>(dec)->Stop();
		static_cast<MusicCoreThreadBase *>(parser)->Stop();
		m_pendingErr = ev.err;
		m_mgrState = 0x1210;
		return;
	}
	if (ev.type == 0x20001) {
		m_mgrState = 2;
		if (m_listener != NULL)
			m_listener->OnStartComplete(0, m_durationMs);
	}
}

/* 0x811F6B2E */
void MusicCoreDecoderBase::HandleEvStopping(MusicCoreDecoderEvent ev)
{
	if (ev.type == -1) {
		m_pendingErr = ev.err;
		switch (m_mgrState) {
		case 0x240:
			m_mgrState = 0x1240;
			break;
		case 0x220:
			m_mgrState = 0x1220;
			break;
		case 0x200:
			m_mgrState = 0x1200;
			break;
		default:
			break;
		}
		return;
	}
	if (ev.type != 0x20002)
		return;

	MusicCorePipeBase *pipe = static_cast<MusicCorePipeBase *>(m_codecObj);
	MusicCoreAIF *aif = static_cast<MusicCoreAIF *>(m_extraObj);

	int pos = aif->GetLastPos();
	if (pos < 0)
		pos = m_fallbackPos;
	if (m_listener != NULL) {
		switch (m_mgrState) {
		case 0x1220:
			if (pipe != NULL)
				pipe->Reset();
			if (aif != NULL)
				aif->Reset();
			m_listener->OnPlaybackError(pos, static_cast<uint32_t>(m_pendingErr));
			m_listener->OnStopComplete(m_pendingErr);
			break;
		case 0x240:
			if (pipe != NULL)
				pipe->Reset();
			if (aif != NULL)
				aif->Reset();
			m_listener->OnPlaybackError(pos, 0);
			m_listener->OnPauseComplete(33);
			break;
		case 0x220:
			if (pipe != NULL)
				pipe->Reset();
			if (aif != NULL)
				aif->Reset();
			m_listener->OnPlaybackError(pos, 0);
			m_listener->OnStopComplete(0);
			break;
		case 0x200:
			if (aif != NULL)
				aif->SetLastPos(-1);
			m_listener->OnPlaybackError(pos, 0);
			break;
		default:
			break;
		}
	}
	m_mgrState = 1;
}

/* 0x811F6CA2 */
void MusicCoreDecoderBase::HandleEvPlaying(MusicCoreDecoderEvent ev)
{
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	MusicCorePipeBase *pipe = static_cast<MusicCorePipeBase *>(m_codecObj);
	MusicCoreDecoderThreadBase *dec = static_cast<MusicCoreDecoderThreadBase *>(m_ringBuf);
	MusicCoreAIF *aif = static_cast<MusicCoreAIF *>(m_extraObj);
	MusicCoreStageInterface *aifStage = static_cast<MusicCoreStageInterface *>(m_unused);

	if (ev.type == -1) {
		aifStage->Stop();
		if (dec != NULL)
			static_cast<MusicCoreThreadBase *>(dec)->Stop();
		static_cast<MusicCoreThreadBase *>(parser)->Stop();
		m_pendingErr = ev.err;
		m_mgrState = 0x1200;
		return;
	}
	if (ev.type == 0x20003) {
		bool hasMore = false;
		if (pipe != NULL)
			hasMore = pipe->HasData();
		if (parser != NULL && !parser->HasNextParser() && aif != NULL)
			hasMore = hasMore || aif->HasData();
		if (!hasMore) {
			m_mgrState = 0x200;
			if (parser != NULL && !parser->HasNextParser())
				aifStage->Stop();
			if (dec != NULL)
				static_cast<MusicCoreThreadBase *>(dec)->Stop();
			static_cast<MusicCoreThreadBase *>(parser)->Stop();
		}
	} else if (ev.type == 0x20005) {
		if (m_listener != NULL)
			m_listener->OnPlaybackReady();
	}
}

/* 0x811F6E4C */
void MusicCoreDecoderBase::ThreadMain()
{
	m_sema.Lock();
	while (m_cmd != (int)0xFFF1FFFF) {
		MusicCoreDecoderEvent ev;
		if (m_eventQueue.Pop(&ev) == 0) {
			int st = m_mgrState;
			m_sema.Unlock();
			switch (st) {
			case 2:
				HandleEvPlaying(ev);
				break;
			case 0x41:
			case 0x42:
				HandleEvSeeking(ev);
				break;
			case 0x110:
				HandleEvStarting(ev);
				break;
			case 0x200:
			case 0x220:
			case 0x240:
				HandleEvStopping(ev);
				break;
			case 0x1200:
			case 0x1210:
			case 0x1220:
			case 0x1240:
				HandleEvErrorStopping(ev);
				break;
			default:
				break;
			}
			m_sema.Lock();
			continue;
		}
		if (m_cmd == 0x10000) {
			m_evf.WaitWithLock(&m_sema, 3u, NULL);
			continue;
		}
		int cmd = m_cmd;
		int st = m_mgrState;
		m_cmd = 0x10000;
		m_sema.Unlock();
		switch (st) {
		case 1:
			HandleCmdIdle(cmd);
			break;
		case 2:
			HandleCmdPlaying(cmd);
			break;
		case 0x200:
			HandleCmdDraining(cmd);
			break;
		default:
			switch (cmd) {
			case 0x10001:
				if (m_listener != NULL)
					m_listener->OnStartComplete(33, -1);
				break;
			case 0x10002:
				if (m_listener != NULL)
					m_listener->OnStopComplete(33);
				break;
			case 0x10004:
				if (m_listener != NULL)
					m_listener->OnPauseComplete(33);
				break;
			case 0x10005:
				if (m_listener != NULL)
					m_listener->OnEndOfTrack(-1, 33);
				break;
			default:
				break;
			}
			break;
		}
		m_sema.Lock();
	}
	m_sema.Unlock();
}

/* 0x811F714C */
int MusicCoreDecoderBase::ThreadEntry(uint32_t args, void *argp)
{
	(void)args;
	if (argp == NULL)
		return -1;
	MusicCoreDecoderBase *self = *static_cast<MusicCoreDecoderBase **>(argp);
	self->ThreadMain();
	musicCoreExitThread();
	return 1;
}

/* 0x811F7292 */
void MusicCoreDecoderBase::OnThreadEvent(int event, void *sender, int err)
{
	if (event == 5)
		return;

	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	MusicCoreDecoderThreadBase *dec = static_cast<MusicCoreDecoderThreadBase *>(m_ringBuf);
	void *parserThreadPtr = (parser != NULL) ? static_cast<MusicCoreThreadBase *>(parser) : NULL;
	void *decThreadPtr = (dec != NULL) ? static_cast<MusicCoreThreadBase *>(dec) : NULL;
	void *aifPtr = m_unused;

	uint16_t src = 0;
	int pushed = 0;
	m_sema.Lock();
	switch (event) {
	case 1:
		if (sender == parserThreadPtr) {
			src = 1;
			m_stageFlags |= 0x100u;
		} else if (sender == decThreadPtr) {
			src = 2;
			m_stageFlags |= 0x10u;
		} else if (sender == aifPtr) {
			src = 3;
			m_stageFlags |= 0x1u;
		}
		if (s_startStageMask != (uint16_t)(s_startStageMask & m_stageFlags)) {
			m_sema.Unlock();
			return;
		}
		{
			MusicCoreDecoderEvent ev = { 0x20001, err, src, m_stageFlags };
			m_eventQueue.Push(ev);
		}
		break;
	case 2:
		if (sender == parserThreadPtr) {
			m_stageFlags &= (uint16_t)~0x100u;
			m_stageFlags &= (uint16_t)~0x200u;
			src = 1;
		} else if (sender == decThreadPtr) {
			m_stageFlags &= (uint16_t)~0x10u;
			m_stageFlags &= (uint16_t)~0x20u;
			src = 2;
		} else if (sender == aifPtr) {
			m_stageFlags &= (uint16_t)~0x1u;
			m_stageFlags &= (uint16_t)~0x2u;
			src = 3;
		}
		if ((m_stageFlags & s_startStageMask) != 0) {
			m_sema.Unlock();
			return;
		}
		{
			MusicCoreDecoderEvent ev = { 0x20002, err, src, m_stageFlags };
			m_eventQueue.Push(ev);
		}
		break;
	case 3:
		if (sender == parserThreadPtr) {
			src = 1;
			m_stageFlags |= 0x200u;
			MusicCoreDecoderEvent ev = { 0x20005, err, 1, m_stageFlags };
			m_eventQueue.Push(ev);
			pushed = 1;
		} else if (sender == decThreadPtr) {
			src = 2;
			m_stageFlags |= 0x20u;
		} else if (sender == aifPtr) {
			src = 3;
			m_stageFlags |= 0x2u;
		}
		if (s_eosStageMask == (uint16_t)(m_stageFlags & s_eosStageMask)) {
			MusicCoreDecoderEvent ev = { 0x20003, err, src, m_stageFlags };
			m_eventQueue.Push(ev);
		} else if (pushed == 0) {
			m_sema.Unlock();
			return;
		}
		break;
	case 4:
		if (sender == parserThreadPtr)
			m_stageFlags &= (uint16_t)~0x200u;
		else if (sender == decThreadPtr)
			m_stageFlags &= (uint16_t)~0x20u;
		else if (sender == aifPtr)
			m_stageFlags &= (uint16_t)~0x2u;
		m_sema.Unlock();
		return;
	case -1:
		if (sender == parserThreadPtr)
			src = 1;
		else if (sender == decThreadPtr)
			src = 2;
		else if (sender == aifPtr)
			src = 3;
		{
			MusicCoreDecoderEvent ev = { -1, err, src, m_stageFlags };
			m_eventQueue.Push(ev);
		}
		break;
	default:
		m_sema.Unlock();
		return;
	}
	m_evf.Set(2u);
	m_sema.Unlock();
}

/* 0x811F7594 */
void MusicCoreDecoderBase::OnPositionUpdate(int posMs)
{
	if (m_listener == NULL)
		return;
	MusicCoreParserThreadBase *parser = static_cast<MusicCoreParserThreadBase *>(m_parserCache);
	if (parser->GetSpeed() == 0)
		return;
	int mode = 2;
	if (parser->GetSpeed() != 1) {
		mode = (parser->GetSpeed() > 0) ? 3 : 4;
	}
	typedef void (*NotifyPosFn)(MusicCoreCodecListenerBase *, int, int);
	void **vt = *reinterpret_cast<void ***>(m_listener);
	reinterpret_cast<NotifyPosFn>(vt[4])(m_listener, posMs, mode);
}
