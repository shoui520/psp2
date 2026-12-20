#pragma once

#include <kernel.h>
#include <stddef.h>
#include <stdint.h>

namespace JfConcurrent {

class ThreadBase {
public:
	ThreadBase() {}
	~ThreadBase() {}
};

class ThreadImpl;

class Thread : public ThreadBase {
public:
	Thread();
	~Thread();
	int start(const char *name, void (*entryFn)(void *), void *arg,
		  unsigned int affinity, int priority, SceSize stackSize);
	void join();

	ThreadImpl *m_impl;
};

} // namespace JfConcurrent

struct WpJob {
	virtual ~WpJob() {}
	virtual void execute() = 0;
};

class WpJobQueueBase {
public:
	virtual ~WpJobQueueBase() {}
	virtual void push(WpJob *job) = 0;
	virtual WpJob *pop() = 0;
};

class WpJobQueue : public WpJobQueueBase {
public:
	WpJobQueue(WpJob **buffer, unsigned int capacity);
	virtual ~WpJobQueue() {}
	virtual void push(WpJob *job);
	virtual WpJob *pop();

	WpJob **m_buffer;
	unsigned int m_capacity;
	volatile unsigned int m_head;
	volatile unsigned int m_tail;
};

struct WpJobWorkerPool;

struct WpJobWorker {
	JfConcurrent::Thread m_thread;
	WpJobWorkerPool *m_pool;
	WpJobQueue *m_queue;
};

struct WpJobWorkerPool {
	WpJobWorkerPool()
		: m_activeQueue(NULL)
		, m_stopRequested(0)
	{
		m_workers[0] = NULL;
		m_workers[1] = NULL;
	}
	virtual ~WpJobWorkerPool()
	{
		destroy();
		for (int i = 0; i < 2; ++i) {
			if (m_workers[i] != NULL) {
				delete m_workers[i];
				m_workers[i] = NULL;
			}
		}
	}

	WpJobWorker *m_workers[2];
	SceUID m_doneSema;
	SceUID m_workSema;
	WpJobQueue *m_activeQueue;
	uint8_t m_stopRequested;

	void create(int priority, unsigned int stackSize);
	void dispatch(WpJobQueue *queue);
	int flush();
	void destroy();
};
