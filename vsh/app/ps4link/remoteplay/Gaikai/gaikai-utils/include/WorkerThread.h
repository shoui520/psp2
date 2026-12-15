#ifndef GAIKAI_UTILS_WORKER_THREAD_H
#define GAIKAI_UTILS_WORKER_THREAD_H

#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "Thread.h"

#include <string>

class WorkerThread {
public:
	typedef void (*Callback)(void *);

	WorkerThread(const char *name, int priority, int affinity, Callback tickCb, void *tickArg, bool runOnce, int stackSize)
		: m_name(name)
		, m_thread(0)
		, m_running(false)
		, m_stopRequested(false)
		, m_exitEvent(false, 0)
		, m_tickCb(tickCb)
		, m_tickArg(tickArg)
		, m_priority(priority)
		, m_affinity(affinity)
		, m_runOnce(runOnce)
		, m_startCb(0)
		, m_startArg(0)
		, m_endCb(0)
		, m_endArg(0)
		, m_stackSize(stackSize)
		, m_lock()
	{
	}

	~WorkerThread()
	{
		stop();
	}

	void setStartCallback(Callback cb, void *arg)
	{
		if (!m_running) {
			m_startCb = cb;
			m_startArg = arg;
		}
	}

	void setEndCallback(Callback cb, void *arg)
	{
		if (!m_running) {
			m_endCb = cb;
			m_endArg = arg;
		}
	}

	void start()
	{
		startImpl();
	}

	void stop()
	{
		stopImpl();
	}

private:
	void startImpl()
	{
		AutoLock lock(&m_lock);
		if (!m_running) {
			m_running = true;
			m_stopRequested = false;
			m_exitEvent.reset();
			m_thread = new GaikaiThread(std::string(m_name), m_priority, m_affinity, m_stackSize);
			m_thread->start(&WorkerThread::threadEntry, this);
		}
	}

	void stopImpl()
	{
		AutoLock lock(&m_lock);
		if (m_running) {
			m_stopRequested = true;
			m_exitEvent.wait();
			m_thread->join();
			delete m_thread;
			m_thread = 0;
			m_running = false;
		}
	}

	static void *threadEntry(void *arg)
	{
		WorkerThread *self = static_cast<WorkerThread *>(arg);
		if (self->m_startCb != 0)
			self->m_startCb(self->m_startArg);
		if (!self->m_stopRequested) {
			do {
				self->m_tickCb(self->m_tickArg);
			} while (!self->m_runOnce && !self->m_stopRequested);
		}
		if (self->m_endCb != 0)
			self->m_endCb(self->m_endArg);
		self->m_exitEvent.set();
		return 0;
	}

	const char *m_name;
	GaikaiThread *m_thread;
	bool m_running;
	bool m_stopRequested;
	GaikaiEvent m_exitEvent;
	Callback m_tickCb;
	void *m_tickArg;
	int m_priority;
	int m_affinity;
	bool m_runOnce;
	Callback m_startCb;
	void *m_startArg;
	Callback m_endCb;
	void *m_endArg;
	int m_stackSize;
	CriticalSection m_lock;
};

#endif
