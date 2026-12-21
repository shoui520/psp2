/*
 * musiccore_thread_base.cpp: MusicCoreThreadBase worker lifecycle
 * (3.650.011-CEX: 0x81206E14..0x81207087, vtable 0x81534564).
 */
#include "musiccore_pipeline.h"
#include "musiccore_heap.h"
#include "musiccore_thread_mgr.h"
#include <allocator/heap_allocator.h>
#include <std/new>
#include <stddef.h>

void musicCoreJoinAndDeleteThread(SceUID threadId);
void musicCoreExitThread();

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
