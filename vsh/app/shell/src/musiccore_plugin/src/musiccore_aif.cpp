/*
 * musiccore_aif.cpp: MusicCoreAIF, MusicCoreBufRefPipe, and
 * MusicCoreDecoderThreadBase
 * (3.650.011-CEX: 0x81208C34..0x81209B60).
 */
#include "musiccore_pipeline.h"
#include "musiccore_heap.h"
#include "musiccore_bufpool.h"
#include <kernel/threadmgr.h>
#include <allocator/heap_allocator.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/new>
#include <stddef.h>
#include <stdint.h>

void *operator new[](size_t size, paf::memory::HeapAllocator *alloc);

static MusicCoreAIF *s_activeAif = NULL;

/* =========================================================================
 * MusicCoreAIF (0x81208C34..0x8120960F, vtable 0x81534928 + -4 0x81534970)
 * ========================================================================= */

/* 0x81208C34 */
MusicCoreAIF::MusicCoreAIF(int chunkSize, int chunkCount,
			   MusicCorePipeProducer *producer,
			   MusicCoreAifStartCb cbStart,
			   MusicCoreAifStopCb cbStop,
			   MusicCoreAifPushCb cbPush,
			   MusicCoreAifFlushCb cbFlush,
			   void *cbUserArg)
	: m_eventListener(NULL),
	  m_chunkSize(chunkSize),
	  m_chunkCount(chunkCount),
	  m_backingBuf(NULL),
	  m_chunks(NULL),
	  m_silenceBuf(NULL),
	  m_readIdx(-1),
	  m_writeIdx(-1),
	  m_submittedData(0),
	  m_submittedSilence(0),
	  m_producer(producer),
	  m_consumer(NULL),
	  m_posListener(NULL),
	  m_lastPos(-1),
	  m_mutexId(-1),
	  m_started(0),
	  m_cbStart(cbStart),
	  m_cbStop(cbStop),
	  m_cbPush(cbPush),
	  m_cbFlush(cbFlush),
	  m_cbUserArg(cbUserArg)
{
	SceKernelMutexOptParam opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.ceilingPriority = 0x100000E1;
	SceUID uid = sceKernelCreateMutex("SceShellMusicCoreAIF", 0, 0, &opt);
	if (uid < 0)
		return;
	m_mutexId = uid;

	m_backingBuf = MusicCoreBufPoolMgr::GetInstance()->AllocKind2(3);
	m_silenceBuf = MusicCoreBufPoolMgr::GetInstance()->AllocKind2(4);
	m_chunks = static_cast<MusicCorePipeChunk *>(
		MusicCoreBufPoolMgr::GetInstance()->AllocKind2(5));
	if (m_backingBuf == NULL || m_chunks == NULL || m_silenceBuf == NULL) {
		if (m_backingBuf != NULL)
			MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_backingBuf);
		if (m_chunks != NULL)
			MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_chunks);
		if (m_silenceBuf != NULL)
			MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_silenceBuf);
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
		off += stride;
	}
	sce_paf_memset(m_silenceBuf, 0, 0x4000);
	m_readIdx = -1;
	m_writeIdx = 0;
}

/* 0x81208DFC / 0x81208E5E */
MusicCoreAIF::~MusicCoreAIF()
{
	if (m_backingBuf != NULL)
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_backingBuf);
	if (m_chunks != NULL)
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_chunks);
	if (m_silenceBuf != NULL)
		MusicCoreBufPoolMgr::GetInstance()->FreeKind2(m_silenceBuf);
	if (m_mutexId != -1) {
		sceKernelDeleteMutex(m_mutexId);
		m_mutexId = -1;
	}
}

/* 0x812FE62C (ICF) */
void MusicCoreAIF::SetListener(MusicCoreEventListener *listener)
{
	m_eventListener = listener;
}

/* 0x81208EC6 */
bool MusicCoreAIF::IsValid()
{
	if (m_mutexId != -1 && m_backingBuf != NULL && m_chunks != NULL)
		return true;
	return false;
}

/* 0x81208EDE */
int MusicCoreAIF::Start()
{
	s_activeAif = this;
	m_started = 1;
	if (m_cbStart == NULL) {
		sce_paf_printf_dummy();
		return -1;
	}
	int ret = m_cbStart(m_cbUserArg);
	if (ret == 0)
		return 0;
	if (ret == (int)0x8FFF0004)
		return 4;
	return -1;
}

/* 0x81208F1E */
int MusicCoreAIF::Stop()
{
	if (m_cbStop == NULL) {
		sce_paf_printf_dummy();
		return -1;
	}
	if (m_cbStop(m_cbUserArg) != 0)
		return -1;
	m_started = 0;
	s_activeAif = NULL;
	return 0;
}

/* 0x81208F50 */
void MusicCoreAIF::SetPosListener(MusicCorePosListener *listener)
{
	m_posListener = listener;
}

/* 0x8118F65C (ICF) */
int MusicCoreAIF::GetLastPos()
{
	return m_lastPos;
}

/* 0x81208F54 */
void MusicCoreAIF::SetLastPos(int posMs)
{
	m_lastPos = posMs;
}

/* 0x81208F58 */
void MusicCoreAIF::Reset()
{
	sceKernelLockMutex(m_mutexId, 1, NULL);
	m_readIdx = -1;
	m_writeIdx = 0;
	m_lastPos = -1;
	sceKernelUnlockMutex(m_mutexId, 1);

	if (m_cbFlush == NULL) {
		sce_paf_printf_dummy();
		return;
	}
	m_cbFlush(m_cbUserArg);

	sceKernelLockMutex(m_mutexId, 1, NULL);
	m_submittedData = 0;
	m_submittedSilence = 0;
	sceKernelUnlockMutex(m_mutexId, 1);
}

/* 0x81208FA4 */
bool MusicCoreAIF::HasData()
{
	return m_readIdx >= 0;
}

/* 0x81208FA4 (ICF) */
bool MusicCoreAIF::HasPending()
{
	return m_readIdx >= 0;
}

/* 0x81208FAE */
int MusicCoreAIF::AcquireWrite(MusicCorePipeChunk **outChunk)
{
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL) {
		*outChunk = NULL;
		return -1;
	}
	sceKernelLockMutex(m_mutexId, 1, NULL);
	if (m_writeIdx < 0 || m_submittedData + m_submittedSilence >= 16) {
		sceKernelUnlockMutex(m_mutexId, 1);
		*outChunk = NULL;
		return 66;
	}
	if (m_writeIdx >= m_chunkCount) {
		sceKernelUnlockMutex(m_mutexId, 1);
		*outChunk = NULL;
		return -1;
	}
	*outChunk = &m_chunks[m_writeIdx];
	sceKernelUnlockMutex(m_mutexId, 1);
	return 0;
}

/* 0x81209034 */
int MusicCoreAIF::CommitWrite(MusicCorePipeChunk *chunk)
{
	if (chunk == NULL)
		return 241;
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL)
		return -1;
	if (m_writeIdx >= m_chunkCount)
		return -1;
	if (m_cbPush == NULL) {
		sce_paf_printf_dummy();
		return -1;
	}
	uintptr_t diff = reinterpret_cast<uintptr_t>(chunk) - reinterpret_cast<uintptr_t>(m_chunks);
	if (diff % sizeof(MusicCorePipeChunk) != 0)
		return 241;
	int idx = static_cast<int>(diff) / static_cast<int>(sizeof(MusicCorePipeChunk));
	if (idx >= m_chunkCount)
		return 241;

	sceKernelLockMutex(m_mutexId, 1, NULL);
	if (idx != m_writeIdx) {
		sceKernelUnlockMutex(m_mutexId, 1);
		return 68;
	}

	bool needSilence = false;
	if (m_chunkCount == idx + 1) {
		if (m_readIdx == 0) {
			m_writeIdx = -1;
		} else {
			m_writeIdx = 0;
			if (m_readIdx < 0) {
				m_readIdx = idx;
				if (chunk->dataSize <= 0x2000)
					needSilence = true;
			}
		}
	} else if (m_readIdx == idx + 1) {
		m_writeIdx = -1;
	} else {
		++m_writeIdx;
		if (m_readIdx < 0) {
			m_readIdx = idx;
			if (chunk->dataSize <= 0x2000)
				needSilence = true;
		}
	}
	sceKernelUnlockMutex(m_mutexId, 1);

	int sampleRate = chunk->sampleRate;
	int dataSize = chunk->dataSize;
	int channels = chunk->channels;
	void *data = chunk->data;

	if (needSilence) {
		if (m_started != 1)
			m_started = 1;
		float silencePts = (m_lastPos < 0) ? chunk->ptsMs : static_cast<float>(m_lastPos);
		int ret = m_cbPush(m_cbUserArg, static_cast<int>(silencePts), channels,
				   sampleRate, 0x4000, m_silenceBuf,
				   &MusicCoreAIF::AudioOutputCallback);
		if (ret == 0) {
			sceKernelLockMutex(m_mutexId, 1, NULL);
			++m_submittedSilence;
			sceKernelUnlockMutex(m_mutexId, 1);
		} else if (ret != (int)0x8FFF0012) {
			return -1;
		}
	} else {
		if (m_started != 0)
			m_started = 0;
	}

	float pts = chunk->ptsMs;
	if (pts < 0.0f)
		pts = static_cast<float>(m_lastPos);
	int ret = m_cbPush(m_cbUserArg, static_cast<int>(pts), channels,
			   sampleRate, dataSize, data,
			   &MusicCoreAIF::AudioOutputCallback);
	if (ret == 0) {
		sceKernelLockMutex(m_mutexId, 1, NULL);
		++m_submittedData;
		sceKernelUnlockMutex(m_mutexId, 1);
	} else if (ret != (int)0x8FFF0012) {
		return -1;
	}

	if (m_posListener != NULL) {
		if (m_lastPos < 0) {
			m_posListener->OnPositionUpdate(static_cast<int>(chunk->ptsMs));
		} else if (m_lastPos / 1000 != static_cast<int>(chunk->ptsMs) / 1000) {
			m_posListener->OnPositionUpdate(static_cast<int>(chunk->ptsMs));
		}
	}
	m_lastPos = static_cast<int>(chunk->ptsMs);
	return 0;
}

/* 0x81209328 */
int MusicCoreAIF::AcquireRead(MusicCorePipeChunk **outChunk)
{
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL)
		return -1;
	sceKernelLockMutex(m_mutexId, 1, NULL);
	if (m_readIdx < 0) {
		sceKernelUnlockMutex(m_mutexId, 1);
		*outChunk = NULL;
		return 67;
	}
	if (m_readIdx >= m_chunkCount) {
		sceKernelUnlockMutex(m_mutexId, 1);
		*outChunk = NULL;
		m_producer->OnPipeOutputWait();
		return -1;
	}
	*outChunk = &m_chunks[m_readIdx];
	sceKernelUnlockMutex(m_mutexId, 1);
	return 0;
}

/* 0x8120939E */
int MusicCoreAIF::CommitRead(MusicCorePipeChunk *chunk)
{
	if (m_backingBuf == NULL || m_chunks == NULL)
		return 4;
	if (m_producer == NULL)
		return -1;
	if (m_readIdx >= m_chunkCount)
		return -1;
	uintptr_t diff = reinterpret_cast<uintptr_t>(chunk) - reinterpret_cast<uintptr_t>(m_chunks);
	if (diff % sizeof(MusicCorePipeChunk) != 0)
		return 241;
	int idx = static_cast<int>(diff) / static_cast<int>(sizeof(MusicCorePipeChunk));
	if (idx >= m_chunkCount)
		return 241;

	sceKernelLockMutex(m_mutexId, 1, NULL);
	if (idx != m_readIdx) {
		sceKernelUnlockMutex(m_mutexId, 1);
		return 68;
	}
	if (m_chunkCount == idx + 1) {
		if (m_writeIdx == 0) {
			if (m_started != 1)
				m_started = 1;
			m_readIdx = -1;
		} else {
			m_readIdx = 0;
			if (m_writeIdx < 0)
				m_writeIdx = idx;
		}
	} else if (m_writeIdx == idx + 1) {
		if (m_started != 1)
			m_started = 1;
		m_readIdx = -1;
	} else {
		++m_readIdx;
		if (m_writeIdx < 0)
			m_writeIdx = idx;
	}
	--m_submittedData;
	if (m_readIdx < 0 && m_eventListener != NULL)
		m_eventListener->OnThreadEvent(3, static_cast<MusicCoreStageInterface *>(this), 0);
	int readCtx = chunk->readCtx;
	sceKernelUnlockMutex(m_mutexId, 1);

	m_producer->OnPipeOutputReady(readCtx);
	return 0;
}

/* 0x812094B0 */
int MusicCoreAIF::OnAudioOutputDone(void *buf)
{
	sceKernelLockMutex(m_mutexId, 1, NULL);
	if (m_silenceBuf == buf) {
		--m_submittedSilence;
		sceKernelUnlockMutex(m_mutexId, 1);
		m_producer->OnPipeOutputReady(0);
		return 0;
	}
	if (m_readIdx < 0) {
		sceKernelUnlockMutex(m_mutexId, 1);
		return 0;
	}
	if (m_chunks[m_readIdx].data != buf) {
		sceKernelUnlockMutex(m_mutexId, 1);
		return (int)0x8FFF0002;
	}
	int idx = m_readIdx;
	sceKernelUnlockMutex(m_mutexId, 1);
	if (CommitRead(&m_chunks[idx]) != 0)
		return (int)0x8FFF0002;
	return 0;
}

/* 0x81209544 */
int MusicCoreAIF::AudioOutputCallback(void *buf)
{
	if (s_activeAif != NULL)
		return s_activeAif->OnAudioOutputDone(buf);
	return 0;
}

/* =========================================================================
 * MusicCoreBufRefPipe (0x81209610..0x81209AA7, vtable 0x815349AC)
 * ========================================================================= */

/* 0x81209610 */
MusicCoreBufRefPipe::MusicCoreBufRefPipe(int chunkCount,
					 MusicCorePipeProducer *producer,
					 MusicCorePipeConsumer *consumer)
	: m_chunkCount(chunkCount),
	  m_chunks(NULL),
	  m_readIdx(-1),
	  m_writeIdx(-1),
	  m_producer(producer),
	  m_consumer(consumer),
	  m_posListener(NULL),
	  m_lastPos(-1),
	  m_sema("SceShellMusicCoreBufRefPipe")
{
	m_chunks = new (musicCoreGetAllocator()) MusicCorePipeChunk[chunkCount];
	if (m_chunks == NULL)
		return;
	for (int i = 0; i < chunkCount; ++i) {
		m_chunks[i].data = NULL;
		m_chunks[i].capacity = 0;
		m_chunks[i].dataSize = -1;
		m_chunks[i].ptsMs = -1.0f;
		m_chunks[i].durationMs = -1.0f;
		m_chunks[i].sampleRate = -1;
		m_chunks[i].flags = 255;
		m_chunks[i].eos = 0;
	}
	m_readIdx = -1;
	m_writeIdx = 0;
}

/* 0x812096AA / 0x812096D4 */
__attribute__((noinline)) MusicCoreBufRefPipe::~MusicCoreBufRefPipe()
{
	if (m_chunks != NULL)
		operator delete[](m_chunks);
}

/* 0x81209704 */
void MusicCoreBufRefPipe::SetPosListener(MusicCorePosListener *listener)
{
	m_posListener = listener;
}

/* 0x81209708 */
bool MusicCoreBufRefPipe::IsValid()
{
	if (m_sema.IsValid() && m_chunks != NULL)
		return true;
	return false;
}

/* 0x811FF998 (ICF) */
int MusicCoreBufRefPipe::GetLastPos()
{
	return m_lastPos;
}

/* 0x81209724 */
void MusicCoreBufRefPipe::SetLastPos(int posMs)
{
	m_lastPos = posMs;
}

/* 0x81209728 */
void MusicCoreBufRefPipe::Reset()
{
	m_sema.Lock();
	if (m_readIdx >= 0 && m_chunks != NULL && m_producer != NULL) {
		int idx = m_readIdx;
		for (;;) {
			m_producer->OnPipeOutputReady(m_chunks[idx].readCtx);
			idx = (idx + 1) % m_chunkCount;
			if (idx == m_readIdx || idx == m_writeIdx)
				break;
		}
	}
	m_readIdx = -1;
	m_writeIdx = 0;
	m_lastPos = -1;
	m_sema.Unlock();
}

/* 0x81209794 */
bool MusicCoreBufRefPipe::HasData()
{
	return m_readIdx >= 0;
}

/* 0x81209794 (ICF) */
bool MusicCoreBufRefPipe::HasPending()
{
	return m_readIdx >= 0;
}

/* 0x812097A0 */
int MusicCoreBufRefPipe::AcquireWrite(MusicCorePipeChunk **outChunk)
{
	if (m_chunks == NULL)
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

/* 0x81209814 */
int MusicCoreBufRefPipe::CommitWrite(MusicCorePipeChunk *chunk)
{
	if (chunk == NULL)
		return 241;
	if (m_chunks == NULL)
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

/* 0x81209960 */
int MusicCoreBufRefPipe::AcquireRead(MusicCorePipeChunk **outChunk)
{
	if (m_chunks == NULL)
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

/* 0x812099D0 */
int MusicCoreBufRefPipe::CommitRead(MusicCorePipeChunk *chunk)
{
	if (m_chunks == NULL)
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
 * MusicCoreDecoderThreadBase (0x81209AA8..0x81209B5F, vtable 0x815349E8)
 * ========================================================================= */

/* 0x81209AA8 */
__attribute__((noinline)) MusicCoreDecoderThreadBase::MusicCoreDecoderThreadBase(int threadKind, const char *name)
	: MusicCoreFilterThreadBase(threadKind, name)
{
}

/* 0x81209ACC / 0x81209AF4 */
MusicCoreDecoderThreadBase::~MusicCoreDecoderThreadBase()
{
}
