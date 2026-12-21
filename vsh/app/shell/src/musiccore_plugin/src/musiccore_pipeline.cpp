/*
 * musiccore_pipeline.cpp: MusicCore stage interfaces, worker thread bases,
 * Pipe, BufRefPipe, and Audio Interface (AIF)
 * (3.650.011-CEX: 0x81206E14..0x81207E74, 0x81208C34..0x81209B60).
 */
#include "musiccore_pipeline.h"
#include "musiccore_codec_helper.h"
#include "musiccore_heap.h"
#include "musiccore_bufpool.h"
#include "musiccore_thread.h"
#include "musiccore_thread_mgr.h"
#include <kernel/threadmgr.h>
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

void *operator new[](size_t size, paf::memory::HeapAllocator *alloc);

/* =========================================================================
 * Base interfaces
 * ========================================================================= */

/* 0x81207850 / 0x8120785E */
MusicCoreEventListener::~MusicCoreEventListener()
{
}

/* 0x81207E50 / 0x81207E5E */
MusicCorePosListener::~MusicCorePosListener()
{
}

/* 0x81207E08 / 0x81207E16 */
__attribute__((noinline)) MusicCorePipeConsumer::~MusicCorePipeConsumer()
{
}

/* 0x81207E2C / 0x81207E3A */
__attribute__((noinline)) MusicCorePipeProducer::~MusicCorePipeProducer()
{
}

/* 0x81207088 / 0x81207096 */
MusicCoreStageInterface::~MusicCoreStageInterface()
{
}

/* 0x81207DE4 / 0x81207DF2 */
MusicCorePipeBase::~MusicCorePipeBase()
{
}

/* =========================================================================
 * MusicCoreThreadBase (0x81206E14..0x81207087, vtable 0x81534564)
 * ========================================================================= */

/* 0x81206E14 / 0x81206EA4 */
__attribute__((noinline)) MusicCoreThreadBase::MusicCoreThreadBase(int threadKind, const char *name)
	: m_listener(NULL),
	  m_evf(name),
	  m_sema(name),
	  m_threadId(-1),
	  m_threadState(2),
	  m_threadArg(NULL),
	  m_useThreadMgr(1)
{
	m_threadArg = static_cast<MusicCoreThreadBase **>(
		operator new(sizeof(MusicCoreThreadBase *), musicCoreGetAllocator()));
	if (m_threadArg != NULL) {
		*m_threadArg = this;
		if (MusicCoreThreadMgr::GetInstance()->StartWorker(
			    threadKind, &MusicCoreThreadBase::ThreadEntry,
			    sizeof(MusicCoreThreadBase *), m_threadArg, &m_threadId) != 0) {
			m_threadId = -1;
			operator delete(m_threadArg);
			m_threadArg = NULL;
		}
	}
}

/* 0x81206EAC / 0x81206F1C / 0x81206F2C */
__attribute__((noinline)) MusicCoreThreadBase::~MusicCoreThreadBase()
{
	m_sema.Lock();
	m_threadState = 3;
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

/* 0x81206F34 */
void MusicCoreThreadBase::SetListener(MusicCoreEventListener *listener)
{
	m_listener = listener;
}

/* 0x81206F38 */
bool MusicCoreThreadBase::IsThreadReady()
{
	if ((uint32_t)m_threadId < 0x80000000u && m_sema.IsValid() && m_evf.IsValid())
		return true;
	return false;
}

/* 0x81206F64 */
int MusicCoreThreadBase::Start()
{
	m_sema.Lock();
	if (m_threadState != 1) {
		m_threadState = 1;
		m_evf.Set(1u);
	}
	m_sema.Unlock();
	return 0;
}

/* 0x81206F9A */
int MusicCoreThreadBase::Stop()
{
	m_sema.Lock();
	if (m_threadState != 2) {
		m_threadState = 2;
		m_evf.Set(1u);
	}
	m_sema.Unlock();
	return 0;
}

/* 0x81206FD0 */
void MusicCoreThreadBase::ThreadMain()
{
	int curState = 2;
	for (;;) {
		m_sema.Lock();
		if (m_threadState == 2) {
			if (curState != 2) {
				curState = 2;
				if (m_listener != NULL)
					m_listener->OnThreadEvent(2, this, 0);
			}
			m_evf.WaitWithLock(&m_sema, 1u, NULL);
			m_sema.Unlock();
		} else if (m_threadState == 3) {
			m_sema.Unlock();
			return;
		} else if (m_threadState == 1) {
			if (curState != 1) {
				curState = 1;
				if (m_listener != NULL)
					m_listener->OnThreadEvent(1, this, 0);
			}
			m_sema.Unlock();
			RunLoop();
		}
	}
}

/* 0x81207062 */
int MusicCoreThreadBase::ThreadEntry(uint32_t args, void *argp)
{
	(void)args;
	MusicCoreThreadBase *self = *static_cast<MusicCoreThreadBase **>(argp);
	if (self == NULL)
		musicCoreExitThread();
	self->ThreadMain();
	musicCoreExitThread();
	return 1;
}

/* 0x8120707A */
__attribute__((noinline)) bool MusicCoreThreadBase::IsRunning()
{
	return m_threadState == 1;
}

/* =========================================================================
 * MusicCoreFilterThreadBase (0x812070AC..0x81207497, vtable 0x815345A8)
 * ========================================================================= */

/* 0x812070AC */
__attribute__((noinline)) MusicCoreFilterThreadBase::MusicCoreFilterThreadBase(int threadKind, const char *name)
	: MusicCoreThreadBase(threadKind, name),
	  m_inPipe(NULL),
	  m_outPipe(NULL)
{
}

/* 0x812070EC / 0x81207122 */
MusicCoreFilterThreadBase::~MusicCoreFilterThreadBase()
{
}

/* 0x8120715E */
void MusicCoreFilterThreadBase::SetInputPipe(MusicCorePipeBase *pipe)
{
	m_inPipe = pipe;
}

void MusicCoreFilterThreadBase::SetOutputPipe(MusicCorePipeBase *pipe)
{
	m_outPipe = pipe;
}

/* 0x81207162 */
int MusicCoreFilterThreadBase::OnPipeOutputReady(int arg)
{
	m_sema.Lock();
	int ret = OnPipeOutputEvent(arg);
	m_evf.Set(4u);
	m_sema.Unlock();
	return ret;
}

/* 0x81207192 */
int MusicCoreFilterThreadBase::OnPipeOutputWait()
{
	m_sema.Lock();
	m_evf.Set(4u);
	m_sema.Unlock();
	return 0;
}

/* 0x812071B4 */
int MusicCoreFilterThreadBase::OnPipeInputReady()
{
	m_sema.Lock();
	m_evf.Set(2u);
	m_sema.Unlock();
	return 0;
}

/* 0x812071B4 (ICF) */
int MusicCoreFilterThreadBase::OnPipeInputWait()
{
	m_sema.Lock();
	m_evf.Set(2u);
	m_sema.Unlock();
	return 0;
}

/* 0x812071D8 */
int MusicCoreFilterThreadBase::RunLoop()
{
	if (m_inPipe == NULL || m_outPipe == NULL)
		return 241;

	int ret = OnStart();
	if (ret != 0) {
		m_sema.Lock();
		if (m_listener != NULL)
			m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), ret);
		if (IsRunning())
			m_evf.WaitWithLock(&m_sema, 1u, NULL);
		m_sema.Unlock();
		return ret;
	}

	MusicCorePipeChunk *inChunk = NULL;
	MusicCorePipeChunk *outChunk = NULL;
	int starved = 0;

	for (;;) {
		m_sema.Lock();
		if (!IsRunning())
			break;
		if (m_outPipe->AcquireWrite(&outChunk) == 66) {
			m_evf.WaitWithLock(&m_sema, 5u, NULL);
			m_sema.Unlock();
			continue;
		}
		if (m_inPipe->AcquireRead(&inChunk) == 67) {
			starved = 1;
			if (m_listener != NULL)
				m_listener->OnThreadEvent(3, static_cast<MusicCoreThreadBase *>(this), 0);
			m_evf.WaitWithLock(&m_sema, 3u, NULL);
			m_sema.Unlock();
			continue;
		}
		if (starved != 0) {
			starved = 0;
			if (m_listener != NULL)
				m_listener->OnThreadEvent(4, static_cast<MusicCoreThreadBase *>(this), 0);
		}
		m_sema.Unlock();

		int procErr = OnProcess(inChunk, outChunk);
		if (procErr != 0) {
			m_sema.Lock();
			if (m_listener != NULL)
				m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), procErr);
			if (!IsRunning())
				break;
			m_evf.WaitWithLock(&m_sema, 1u, NULL);
			m_sema.Unlock();
			continue;
		}

		int wrErr = m_outPipe->CommitWrite(outChunk);
		if (wrErr != 0) {
			m_sema.Lock();
			if (m_listener != NULL)
				m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), wrErr);
			if (!IsRunning())
				break;
			m_evf.WaitWithLock(&m_sema, 5u, NULL);
			m_sema.Unlock();
			continue;
		}

		int rdErr = m_inPipe->CommitRead(inChunk);
		if (rdErr != 0) {
			m_sema.Lock();
			if (m_listener != NULL)
				m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), rdErr);
			if (!IsRunning())
				break;
			m_evf.WaitWithLock(&m_sema, 3u, NULL);
			m_sema.Unlock();
		}
	}

	m_sema.Unlock();
	ret = OnStop();
	if (ret != 0)
		return ret;
	return 0;
}

/* =========================================================================
 * MusicCoreSourceThreadBase (0x81207498..0x81207757, vtable 0x81534618)
 * ========================================================================= */

/* 0x81207498 */
__attribute__((noinline)) MusicCoreSourceThreadBase::MusicCoreSourceThreadBase(int threadKind, const char *name)
	: MusicCoreThreadBase(threadKind, name),
	  m_outPipe(NULL)
{
}

/* 0x812074C8 / 0x812074F0 */
__attribute__((noinline)) MusicCoreSourceThreadBase::~MusicCoreSourceThreadBase()
{
}

/* 0x8120751C */
void MusicCoreSourceThreadBase::SetOutputPipe(MusicCorePipeBase *pipe)
{
	m_outPipe = pipe;
}

/* 0x81207520 */
int MusicCoreSourceThreadBase::OnPipeOutputReady(int arg)
{
	m_sema.Lock();
	int ret = OnPipeOutputEvent(arg);
	m_evf.Set(4u);
	m_sema.Unlock();
	return ret;
}

/* 0x81207550 */
int MusicCoreSourceThreadBase::OnPipeOutputWait()
{
	m_sema.Lock();
	m_evf.Set(4u);
	m_sema.Unlock();
	return 0;
}

/* 0x81207572 */
int MusicCoreSourceThreadBase::RunLoop()
{
	if (m_outPipe == NULL)
		return 241;

	int ret = OnStart();
	if (ret != 0) {
		m_sema.Lock();
		if (m_listener != NULL)
			m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), ret);
		if (IsRunning())
			m_evf.WaitWithLock(&m_sema, 1u, NULL);
		m_sema.Unlock();
		return ret;
	}

	MusicCorePipeChunk *outChunk = NULL;
	int firstIter = 1;
	int eosNotified = 0;

	for (;;) {
		m_sema.Lock();
		if (firstIter == 0 && !IsRunning())
			break;
		if (m_outPipe->AcquireWrite(&outChunk) == 66) {
			m_evf.WaitWithLock(&m_sema, 5u, NULL);
			m_sema.Unlock();
			continue;
		}
		m_sema.Unlock();

		int procErr = OnProcess(outChunk);
		if (procErr != 0) {
			m_sema.Lock();
			if (procErr == 5) {
				if (eosNotified == 0) {
					eosNotified = 1;
					if (m_listener != NULL)
						m_listener->OnThreadEvent(3, static_cast<MusicCoreThreadBase *>(this), 0);
				}
			} else {
				if (m_listener != NULL)
					m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), procErr);
			}
			if (!IsRunning())
				break;
			m_evf.WaitWithLock(&m_sema, 1u, NULL);
			m_sema.Unlock();
			firstIter = 0;
		} else {
			if (eosNotified != 0) {
				if (m_listener != NULL)
					m_listener->OnThreadEvent(4, static_cast<MusicCoreThreadBase *>(this), 0);
				eosNotified = 0;
			}
			m_outPipe->CommitWrite(outChunk);
			firstIter = 0;
		}
	}

	m_sema.Unlock();
	ret = OnStop();
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnThreadEvent(-1, static_cast<MusicCoreThreadBase *>(this), ret);
		return ret;
	}
	return 0;
}

/* =========================================================================
 * MusicCoreParserThreadBase (0x81207874..0x812078FB, vtable 0x8153467C)
 * ========================================================================= */

/* 0x81207874 */
__attribute__((noinline)) MusicCoreParserThreadBase::MusicCoreParserThreadBase(int threadKind, const char *name)
	: MusicCoreSourceThreadBase(threadKind, name)
{
}

/* 0x81207894 / 0x812078B6 */
MusicCoreParserThreadBase::~MusicCoreParserThreadBase()
{
}

/* =========================================================================
 * MusicCorePipe (0x812078FC..0x81207DE3, vtable 0x81534704)
 * ========================================================================= */

/* 0x812078FC */
MusicCorePipe::MusicCorePipe(int chunkSize, int chunkCount,
			     MusicCorePipeProducer *producer,
			     MusicCorePipeConsumer *consumer)
	: m_chunkSize(chunkSize),
	  m_chunkCount(chunkCount),
	  m_backingBuf(NULL),
	  m_chunks(NULL),
	  m_readIdx(-1),
	  m_writeIdx(-1),
	  m_producer(producer),
	  m_consumer(consumer),
	  m_posListener(NULL),
	  m_lastPos(-1),
	  m_sema("SceShellMusicCorePipe")
{
	m_backingBuf = MusicCoreBufPoolMgr::GetInstance()->AllocKind2(6);
	m_chunks = new (musicCoreGetAllocator()) MusicCorePipeChunk[chunkCount];
	if (m_backingBuf == NULL || m_chunks == NULL) {
		if (m_backingBuf != NULL)
			MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_backingBuf);
		if (m_chunks != NULL) {
			operator delete(m_chunks);
			m_chunks = NULL;
		}
		return;
	}

	uintptr_t base = reinterpret_cast<uintptr_t>(m_backingBuf);
	int stride = chunkSize + 2;
	int off = 0;
	for (int i = 0; i < chunkCount; ++i) {
		m_chunks[i].data = reinterpret_cast<void *>((base + off + 1) & ~1u);
		m_chunks[i].capacity = chunkSize;
		m_chunks[i].dataSize = -1;
		m_chunks[i].ptsMs = -1.0f;
		m_chunks[i].durationMs = -1.0f;
		m_chunks[i].sampleRate = -1;
		m_chunks[i].flags = 255;
		m_chunks[i].eos = 0;
		off += stride;
	}
	m_readIdx = -1;
	m_writeIdx = 0;
}

/* 0x81207A04 / 0x81207A3C */
__attribute__((noinline)) MusicCorePipe::~MusicCorePipe()
{
	if (m_backingBuf != NULL)
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_backingBuf);
	if (m_chunks != NULL)
		operator delete[](m_chunks);
}

/* 0x810E4AF4 (ICF) */
void MusicCorePipe::SetPosListener(MusicCorePosListener *listener)
{
	m_posListener = listener;
}

/* 0x81207A78 */
bool MusicCorePipe::IsValid()
{
	if (m_sema.IsValid() && m_backingBuf != NULL && m_chunks != NULL)
		return true;
	return false;
}

/* 0x811D4E58 (ICF) */
int MusicCorePipe::GetLastPos()
{
	return m_lastPos;
}

/* 0x81207A98 */
void MusicCorePipe::SetLastPos(int posMs)
{
	m_lastPos = posMs;
}

/* 0x81207A9C */
void MusicCorePipe::Reset()
{
	m_sema.Lock();
	m_readIdx = -1;
	m_writeIdx = 0;
	m_lastPos = -1;
	m_sema.Unlock();
}

/* 0x81207AC0 */
bool MusicCorePipe::HasData()
{
	return m_readIdx >= 0;
}

/* 0x81207AC0 (ICF) */
bool MusicCorePipe::HasPending()
{
	return m_readIdx >= 0;
}

/* 0x81207ACA */
int MusicCorePipe::AcquireWrite(MusicCorePipeChunk **outChunk)
{
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL || m_consumer == NULL) {
		*outChunk = NULL;
		return -1;
	}
	m_sema.Lock();
	if (m_writeIdx < 0) {
		m_sema.Unlock();
		*outChunk = NULL;
		m_consumer->OnPipeInputWait();
		return 66;
	}
	if (m_writeIdx >= m_chunkCount) {
		m_sema.Unlock();
		*outChunk = NULL;
		return -1;
	}
	*outChunk = &m_chunks[m_writeIdx];
	m_sema.Unlock();
	return 0;
}

/* 0x81207B42 */
int MusicCorePipe::CommitWrite(MusicCorePipeChunk *chunk)
{
	if (chunk == NULL)
		return 241;
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL || m_consumer == NULL)
		return -1;
	if (m_writeIdx >= m_chunkCount)
		return -1;
	uintptr_t diff = reinterpret_cast<uintptr_t>(chunk) - reinterpret_cast<uintptr_t>(m_chunks);
	if (diff % sizeof(MusicCorePipeChunk) != 0)
		return 241;
	int idx = static_cast<int>(diff) / static_cast<int>(sizeof(MusicCorePipeChunk));
	if (idx >= m_chunkCount)
		return 241;

	m_sema.Lock();
	if (idx != m_writeIdx) {
		m_sema.Unlock();
		return 68;
	}
	if (m_chunkCount == idx + 1) {
		if (m_readIdx == 0) {
			m_writeIdx = -1;
		} else {
			m_writeIdx = 0;
			if (m_readIdx < 0)
				m_readIdx = idx;
		}
	} else if (m_readIdx == idx + 1) {
		m_writeIdx = -1;
	} else {
		++m_writeIdx;
		if (m_readIdx < 0)
			m_readIdx = idx;
	}
	m_sema.Unlock();

	m_consumer->OnPipeInputReady();
	if (m_posListener != NULL) {
		if (m_lastPos < 0) {
			m_posListener->OnPositionUpdate(static_cast<int>(chunk->ptsMs));
		} else {
			float pts = chunk->ptsMs;
			if (static_cast<float>(m_lastPos / 1000) != pts / 1000.0f)
				m_posListener->OnPositionUpdate(static_cast<int>(pts));
		}
	}
	m_lastPos = static_cast<int>(chunk->ptsMs);
	return 0;
}

/* 0x81207C94 */
int MusicCorePipe::AcquireRead(MusicCorePipeChunk **outChunk)
{
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL || m_consumer == NULL)
		return -1;
	m_sema.Lock();
	if (m_readIdx < 0) {
		m_sema.Unlock();
		*outChunk = NULL;
		return 67;
	}
	if (m_readIdx >= m_chunkCount) {
		m_sema.Unlock();
		*outChunk = NULL;
		m_producer->OnPipeOutputWait();
		return -1;
	}
	*outChunk = &m_chunks[m_readIdx];
	m_sema.Unlock();
	return 0;
}

/* 0x81207D08 */
int MusicCorePipe::CommitRead(MusicCorePipeChunk *chunk)
{
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL || m_consumer == NULL)
		return -1;
	if (m_readIdx >= m_chunkCount)
		return -1;
	uintptr_t diff = reinterpret_cast<uintptr_t>(chunk) - reinterpret_cast<uintptr_t>(m_chunks);
	if (diff % sizeof(MusicCorePipeChunk) != 0)
		return 241;
	int idx = static_cast<int>(diff) / static_cast<int>(sizeof(MusicCorePipeChunk));
	if (idx >= m_chunkCount)
		return 241;

	m_sema.Lock();
	if (idx != m_readIdx) {
		m_sema.Unlock();
		return 68;
	}
	if (m_chunkCount == idx + 1) {
		if (m_writeIdx == 0) {
			m_readIdx = -1;
		} else {
			m_readIdx = 0;
			if (m_writeIdx < 0)
				m_writeIdx = idx;
		}
	} else if (m_writeIdx == idx + 1) {
		m_readIdx = -1;
	} else {
		++m_readIdx;
		if (m_writeIdx < 0)
			m_writeIdx = idx;
	}
	int readCtx = chunk->readCtx;
	m_sema.Unlock();

	m_producer->OnPipeOutputReady(readCtx);
	return 0;
}

/* =========================================================================
 * Factory helpers (0x81207758..0x8120784F)
 * ========================================================================= */

/* 0x81207758 */
MusicCorePipe *musicCoreCreatePipe(int chunkSize, int chunkCount,
				   MusicCorePipeProducer *producer,
				   MusicCorePipeConsumer *consumer)
{
	return new (musicCoreGetAllocator()) MusicCorePipe(chunkSize, chunkCount, producer, consumer);
}

/* 0x81207790 */
MusicCoreBufRefPipe *musicCoreCreateBufRefPipe(int chunkCount,
					       MusicCorePipeProducer *producer,
					       MusicCorePipeConsumer *consumer)
{
	return new (musicCoreGetAllocator()) MusicCoreBufRefPipe(chunkCount, producer, consumer);
}

/* 0x812077BE */
MusicCoreAIF *musicCoreCreateAif(int chunkSize, int chunkCount,
				 MusicCorePipeProducer *producer,
				 void *cbStart, void *cbStop,
				 void *cbPush, void *cbFlush, void *cbUserArg)
{
	return new (musicCoreGetAllocator()) MusicCoreAIF(
		chunkSize, chunkCount, producer,
		reinterpret_cast<MusicCoreAifStartCb>(cbStart),
		reinterpret_cast<MusicCoreAifStopCb>(cbStop),
		reinterpret_cast<MusicCoreAifPushCb>(cbPush),
		reinterpret_cast<MusicCoreAifFlushCb>(cbFlush),
		cbUserArg);
}

/* 0x81207814 */
MusicCoreDecoderBase *musicCoreCreateDecoderMgr(MusicCoreParserThreadBase *parserThread,
						MusicCorePipeBase *parserPipe,
						MusicCoreDecoderThreadBase *decoderThread,
						MusicCoreAIF *aif)
{
	return new (musicCoreGetAllocator()) MusicCoreDecoderBase(
		parserThread, parserPipe, decoderThread, aif);
}
