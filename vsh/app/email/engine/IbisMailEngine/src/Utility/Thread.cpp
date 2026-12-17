#include "Thread.h"
#include <kernel/processmgr.h>

SceUInt64 IbisThread::GetProcessTimeWide()
{
	return sceKernelGetProcessTimeWide();
}

int IbisThread::Sleep(int millis)
{
	return sceKernelDelayThread(static_cast<SceUInt>(millis * 1000));
}

IbisThread::IbisThread(const char *name, SceSize stackSize, int priority, int cpuAffinityMask)
	: m_mutex(name)
{
	m_threadId = sceKernelCreateThread(name, ThreadEntry, priority, stackSize, 0, cpuAffinityMask, NULL);
	m_selfPtr = this;
	m_isFinished = true;
	m_stopped = 1;
}

int IbisThread::Join()
{
	if (m_threadId >= 0)
		return sceKernelWaitThreadEnd(m_threadId, NULL, NULL);
	return m_threadId;
}

void IbisThread::Stop()
{
	IbisScopedLock lock(&m_mutex);
	m_isFinished = true;
}

IbisThread::~IbisThread()
{
	Stop();
	if (m_threadId >= 0) {
		sceKernelWaitThreadEnd(m_threadId, NULL, NULL);
		if (m_threadId >= 0)
			sceKernelDeleteThread(m_threadId);
	}
}

int IbisThread::Start()
{
	if (m_threadId < 0)
		return m_threadId;

	IbisScopedLock lock(&m_mutex);
	if (!m_isFinished)
		return 0;

	if (m_threadId >= 0)
		sceKernelWaitThreadEnd(m_threadId, NULL, NULL);

	m_stopped = 0;
	m_isFinished = false;
	int err = sceKernelStartThread(m_threadId, sizeof(m_selfPtr), &m_selfPtr);
	if (err != 0) {
		m_isFinished = true;
		m_stopped = 1;
		return err;
	}
	return 0;
}

int IbisThread::ThreadEntry(SceSize, void *argp)
{
	IbisThread *thread = *static_cast<IbisThread **>(argp);
	thread->Run();
	thread->m_isFinished = true;
	thread->m_stopped = 1;
	return 0;
}
