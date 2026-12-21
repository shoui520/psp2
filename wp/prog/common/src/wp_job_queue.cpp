#include "../inc/wp_job_queue.h"
#include "../inc/sh_heap.h"

#include <new>

struct WpJobQueueDefaultHandler {
	WpJobQueueDefaultHandler() : m_state(0) {}
	virtual ~WpJobQueueDefaultHandler() {}
	virtual void onNotify() {}
	uint32_t m_state;
};

static WpJobQueueDefaultHandler g_wpJobQueueDefaultHandler;

extern int wpCharaCreateSemaphore(SceUID *sema, const char *name, int initVal, int maxVal);
extern int wpCharaDeleteSemaphore(SceUID *sema);
extern int wpCharaWaitSemaphore(SceUID *sema);
extern int wpCharaSignalSemaphore(SceUID *sema, int signal);
extern int wpCharaPrintf(const char *fmt, ...);

WpJobQueue::WpJobQueue(WpJob **buffer, unsigned int capacity)
	: m_buffer(buffer), m_capacity(capacity), m_head(0), m_tail(0)
{
}

void WpJobQueue::push(WpJob *job)
{
	unsigned int *tailAddr = const_cast<unsigned int *>(&m_tail);
	unsigned int idx;
	do {
		idx = __ldrex(tailAddr);
	} while (__strex(idx + 1u, tailAddr) != 0);
	m_buffer[idx] = job;
}

WpJob *WpJobQueue::pop()
{
	unsigned int *headAddr = const_cast<unsigned int *>(&m_head);
	unsigned int *tailAddr = const_cast<unsigned int *>(&m_tail);
	for (;;) {
		unsigned int head;
		do {
			head = __ldrex(headAddr);
		} while (__strex(head, headAddr) != 0);

		unsigned int tail;
		do {
			tail = __ldrex(tailAddr);
			if (head != tail)
				break;
		} while (__strex(head, tailAddr) != 0);
		if (tail == head)
			return NULL;

		unsigned int prevHead;
		do {
			prevHead = __ldrex(headAddr);
			if (prevHead != head)
				break;
		} while (__strex(head + 1u, headAddr) != 0);
		if (prevHead == head)
			return m_buffer[head];
	}
}

void wpJobWorkerEntry(void *arg)
{
	WpJobWorker *worker = static_cast<WpJobWorker *>(arg);
	do {
		wpCharaSignalSemaphore(&worker->m_pool->m_doneSema, 1);
		wpCharaWaitSemaphore(&worker->m_pool->m_workSema);
		if (worker->m_pool->m_stopRequested == 1)
			break;
		WpJobQueue *queue = worker->m_queue;
		for (WpJob *job = queue->pop(); job != NULL; job = queue->pop())
			job->execute();
	} while (worker->m_pool->m_stopRequested == 0);
	wpCharaPrintf("Terminate WorkerThread\n");
}

void WpJobWorkerPool::create(int priority, unsigned int stackSize)
{
	m_activeQueue = NULL;
	m_stopRequested = 0;
	wpCharaCreateSemaphore(&m_doneSema, NULL, 0, 2);
	wpCharaCreateSemaphore(&m_workSema, NULL, 0, 2);
	const unsigned int affinities[2] = { 7u, 7u };
	for (int i = 0; i < 2; ++i) {
		if (m_workers[i] != NULL) {
			delete m_workers[i];
			m_workers[i] = NULL;
		}
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(WpJobWorker), false);
		WpJobWorker *worker = NULL;
		if (mem != NULL) {
			worker = new (mem) WpJobWorker();
			worker->m_pool = NULL;
			worker->m_queue = NULL;
		}
		m_workers[i] = worker;
		worker->m_pool = this;
		m_workers[i]->m_thread.start("JobWorker", &wpJobWorkerEntry,
					       m_workers[i], affinities[i],
					       priority, stackSize);
	}
	wpCharaWaitSemaphore(&m_doneSema);
	wpCharaWaitSemaphore(&m_doneSema);
}

void WpJobWorkerPool::dispatch(WpJobQueue *queue)
{
	m_activeQueue = queue;
	m_workers[0]->m_queue = queue;
	m_workers[1]->m_queue = queue;
	wpCharaSignalSemaphore(&m_workSema, 2);
}

int WpJobWorkerPool::flush()
{
	WpJobQueue *queue = m_activeQueue;
	if (queue != NULL) {
		for (WpJob *job = queue->pop(); job != NULL; job = queue->pop())
			job->execute();
		wpCharaWaitSemaphore(&m_doneSema);
		wpCharaWaitSemaphore(&m_doneSema);
	}
	m_activeQueue = NULL;
	m_workers[0]->m_queue = NULL;
	m_workers[1]->m_queue = NULL;
	return 0;
}

void WpJobWorkerPool::destroy()
{
	if (m_stopRequested != 0)
		return;
	m_stopRequested = 1;
	WpJobQueue *queue = m_activeQueue;
	if (queue != NULL) {
		for (WpJob *job = queue->pop(); job != NULL; job = queue->pop())
			job->execute();
		wpCharaWaitSemaphore(&m_doneSema);
		wpCharaWaitSemaphore(&m_doneSema);
	}
	m_activeQueue = NULL;
	m_workers[0]->m_queue = NULL;
	m_workers[1]->m_queue = NULL;
	wpCharaSignalSemaphore(&m_workSema, 2);
	for (int i = 0; i < 2; ++i) {
		m_workers[i]->m_thread.join();
		if (m_workers[i] != NULL)
			delete m_workers[i];
		m_workers[i] = NULL;
	}
	wpCharaDeleteSemaphore(&m_doneSema);
	wpCharaDeleteSemaphore(&m_workSema);
}
