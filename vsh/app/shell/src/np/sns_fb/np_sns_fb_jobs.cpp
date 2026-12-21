/*
 * np_sns_fb_jobs.cpp
 * Client registry, job base class, and worker thread for SceNpSnsFb server
 * (3.650.011-CEX: 0x81340C00..0x813417CB).
 */
#include "../ipc/np_ipc_internal.h"
#include "np_sns_fb_internal.h"

class TrophyLwMutex {
public:
	TrophyLwMutex();
	~TrophyLwMutex();
	int Init(const char *name, bool recursive);
	void Term();
	void Lock();
	void Unlock();
private:
	SceKernelLwMutexWork m_work;
};

class TrophyLwCond {
public:
	TrophyLwCond();
	~TrophyLwCond();
	int Init(const char *name, TrophyLwMutex *mutex);
	void Term();
	int Wait(unsigned int *timeout);
	int Signal();
private:
	SceKernelLwCondWork m_work;
};

extern int npSnsFbDestroyContext(int ctxId);
extern int npSnsFbCancelContext(int ctxId);

namespace sce {
namespace Np {
namespace SnsFb {

struct SnsFbContextNode {
	virtual ~SnsFbContextNode() {}
	int ctxId;
	SnsFbContextNode *next;
	SnsFbContextNode *prev;
};

typedef void (*SnsFbCleanupCb)(int ctxId);

class SnsFbClientNode : public SnsFbHeapObject {
public:
	SnsFbClientNode(int sessionId, int appId, SnsFbCleanupCb cleanupCb);
	virtual ~SnsFbClientNode();
	int AddContext(int ctxId);
	int RemoveContext(int ctxId);
	int CancelAllContexts(void);
	int DestroyAllContexts(void);
	void SetSuspended(void);
	void SetResumed(void);

	int m_sessionId;
	int m_appId;
	int m_param;
	SnsFbContextNode m_ctxHead;
	int m_active;
	SnsFbCleanupCb m_cleanupCb;
	SnsFbClientNode *m_next;
	SnsFbClientNode *m_prev;
};

static SnsFbClientNode *s_clientListHead = NULL;

class SnsFbClientList : public SnsFbHeapObject {
public:
	SnsFbClientList();
	virtual ~SnsFbClientList();

	int Init(SnsFbMutex *mutex);
	int AddClient(int sessionId, int appId, SnsFbCleanupCb cleanupCb);
	int RemoveClient(int sessionId);
	int SetClientParam(int sessionId, int param);
	int HasClient(int sessionId);
	int AddContext(int sessionId, int ctxId);
	int RemoveContext(int sessionId, int ctxId);
	int SuspendApp(int appId);
	int ResumeApp(int appId);
	void CancelOtherApps(int appId);

private:
	SnsFbMutex *m_mutex;		/* +0x04 */
};					/* sizeof == 0x08 */

SnsFbClientList::SnsFbClientList()
{
	s_clientListHead = NULL;
}

SnsFbClientList::~SnsFbClientList()
{
}

int SnsFbClientList::Init(SnsFbMutex *mutex)
{
	if (mutex == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	m_mutex = mutex;
	if (s_clientListHead != NULL) {
		return 0;
	}
	s_clientListHead = new SnsFbClientNode(0, -1, NULL);
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	return 0;
}

int SnsFbClientList::AddClient(int sessionId, int appId, SnsFbCleanupCb cleanupCb)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbClientNode *node = new SnsFbClientNode(sessionId, appId, cleanupCb);
	if (node == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	{
		SnsFbLockGuard lock(m_mutex);
		SnsFbClientNode *tail = s_clientListHead;
		while (tail->m_next != NULL) {
			tail = tail->m_next;
		}
		tail->m_next = node;
		node->m_next = NULL;
		node->m_prev = tail;
	}
	if (s_clientListHead != NULL) {
		SnsFbLockGuard lock(m_mutex);
	}
	return 0;
}

int SnsFbClientList::RemoveClient(int sessionId)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	int ret;
	{
		SnsFbLockGuard lock(m_mutex);
		SnsFbClientNode *cur = s_clientListHead->m_next;
		while (cur != NULL) {
			if (cur->m_sessionId == sessionId) {
				break;
			}
			cur = cur->m_next;
		}
		if (cur == NULL) {
			return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		}
		if (cur->m_prev != NULL) {
			cur->m_prev->m_next = cur->m_next;
		}
		if (cur->m_next != NULL) {
			cur->m_next->m_prev = cur->m_prev;
		}
		ret = cur->DestroyAllContexts();
		delete cur;
	}
	if (s_clientListHead != NULL) {
		SnsFbLockGuard lock(m_mutex);
	}
	return ret;
}

int SnsFbClientList::SetClientParam(int sessionId, int param)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbLockGuard lock(m_mutex);
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbClientNode *cur = s_clientListHead->m_next;
	while (cur != NULL) {
		if (cur->m_sessionId == sessionId) {
			cur->m_param = param;
			return 0;
		}
		cur = cur->m_next;
	}
	return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
}

int SnsFbClientList::HasClient(int sessionId)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbClientNode *found = NULL;
	{
		SnsFbLockGuard lock(m_mutex);
		if (s_clientListHead != NULL) {
			SnsFbClientNode *cur = s_clientListHead->m_next;
			while (cur != NULL) {
				if (cur->m_sessionId == sessionId) {
					found = cur;
					break;
				}
				cur = cur->m_next;
			}
		}
	}
	return found != NULL;
}

int SnsFbClientList::AddContext(int sessionId, int ctxId)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbLockGuard lock(m_mutex);
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbClientNode *cur = s_clientListHead->m_next;
	while (cur != NULL) {
		if (cur->m_sessionId == sessionId) {
			return cur->AddContext(ctxId);
		}
		cur = cur->m_next;
	}
	return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
}

int SnsFbClientList::RemoveContext(int sessionId, int ctxId)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbLockGuard lock(m_mutex);
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbClientNode *cur = s_clientListHead->m_next;
	while (cur != NULL) {
		if (cur->m_sessionId == sessionId) {
			return cur->RemoveContext(ctxId);
		}
		cur = cur->m_next;
	}
	return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
}

int SnsFbClientList::SuspendApp(int appId)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbLockGuard lock(m_mutex);
	for (SnsFbClientNode *cur = s_clientListHead->m_next; cur != NULL; cur = cur->m_next) {
		if (cur->m_appId == appId) {
			cur->SetSuspended();
		}
	}
	return 0;
}

int SnsFbClientList::ResumeApp(int appId)
{
	if (s_clientListHead == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	SnsFbLockGuard lock(m_mutex);
	for (SnsFbClientNode *cur = s_clientListHead->m_next; cur != NULL; cur = cur->m_next) {
		if (cur->m_appId == appId) {
			cur->SetResumed();
		}
	}
	return 0;
}

void SnsFbClientList::CancelOtherApps(int appId)
{
	if (s_clientListHead == NULL) {
		return;
	}
	SnsFbLockGuard lock(m_mutex);
	for (SnsFbClientNode *cur = s_clientListHead->m_next; cur != NULL; cur = cur->m_next) {
		if (cur->m_appId != appId) {
			cur->CancelAllContexts();
		}
	}
}

/* ============================================================================
 * SnsFbJobBase (0x8134115C..0x8134120F, vtable 0x8153CEA4)
 * ============================================================================ */

SnsFbJobBase::SnsFbJobBase(const char *name)
	: m_reqId(-1)
	, m_name(name)
	, m_state(1)
	, m_next(NULL)
	, m_prev(NULL)
	, m_queue(NULL)
{
}

SnsFbJobBase::~SnsFbJobBase()
{
}

/* ============================================================================
 * SnsFbJobQueue & SnsFbJobThread (0x81341210..0x813417CB)
 * ============================================================================ */

class SnsFbJobThread;

class SnsFbJobQueue : public SnsFbHeapObject {
public:
	SnsFbJobQueue();
	virtual ~SnsFbJobQueue();

	int Init(const char *name, int priority, unsigned int stackSize, unsigned int attr);
	int Start(void);
	void Stop(void);
	void CancelAll(int err);
	int Enqueue(int reqId, SnsFbJobBase *job);
	int CancelJob(int reqId, int err);
	SnsFbJobBase *DequeueNext(void);
	__attribute__((noinline)) void CompleteJob(SnsFbJobBase *job);

	bool m_stopping;		/* +0x04 */
	TrophyLwMutex m_mutex;		/* +0x08 */
	TrophyLwCond m_cond;		/* +0x28 */
	SnsFbJobBase *m_waitHead;	/* +0x38 */
	SnsFbJobBase *m_waitTail;	/* +0x3C */
	SnsFbJobBase *m_runHead;	/* +0x40 */
	SnsFbJobBase *m_runTail;	/* +0x44 */
	SnsFbJobBase *m_doneHead;	/* +0x48 */
	SnsFbJobBase *m_doneTail;	/* +0x4C */
	SnsFbJobThread *m_thread;	/* +0x50 */
};

class SnsFbJobThread : public NpThreadBase, public SnsFbHeapObject {
public:
	explicit SnsFbJobThread(SnsFbJobQueue *queue);
	virtual ~SnsFbJobThread();
	virtual int Run(void);

	SnsFbJobQueue *m_queue;		/* +0x10 */
	int m_reserved;			/* +0x14 */
	bool m_stop;			/* +0x18 */
};

SnsFbJobThread::SnsFbJobThread(SnsFbJobQueue *queue)
	: m_queue(queue)
	, m_reserved(0)
	, m_stop(false)
{
}

SnsFbJobThread::~SnsFbJobThread()
{
}

int SnsFbJobThread::Run(void)
{
	while (!m_stop) {
		SnsFbJobBase *job = m_queue->DequeueNext();
		if (job != NULL) {
			job->m_result = job->Run();
			m_queue->CompleteJob(job);
		}
	}
	return 0;
}

void SnsFbJobBase::Finish(int err)
{
	if (m_state != 3) {
		return;
	}
	if (m_prev != NULL) {
		m_prev->m_next = m_next;
	} else if (m_queue->m_waitHead == this) {
		m_queue->m_waitHead = m_next;
	}
	if (m_next != NULL) {
		m_next->m_prev = m_prev;
	} else if (m_queue->m_waitTail == this) {
		m_queue->m_waitTail = m_prev;
	}
	if (m_state == 4) {
		m_state = 6;
	} else if (m_state == 3) {
		m_state = 5;
	}
	m_next = NULL;
	m_prev = m_queue->m_doneTail;
	if (m_queue->m_doneTail != NULL) {
		m_queue->m_doneTail->m_next = this;
	}
	if (m_queue->m_doneHead == NULL) {
		m_queue->m_doneHead = this;
	}
	m_queue->m_doneTail = this;
	m_result = err;
}

SnsFbJobQueue::SnsFbJobQueue()
	: m_stopping(false)
	, m_waitHead(NULL)
	, m_waitTail(NULL)
	, m_runHead(NULL)
	, m_runTail(NULL)
	, m_doneHead(NULL)
	, m_doneTail(NULL)
	, m_thread(NULL)
{
}

SnsFbJobQueue::~SnsFbJobQueue()
{
	Stop();
}

void SnsFbJobQueue::CancelAll(int err)
{
	m_mutex.Lock();
	for (SnsFbJobBase *cur = m_waitHead; cur != NULL; cur = cur->m_next) {
		cur->OnCancel(err);
	}
	for (SnsFbJobBase *cur = m_runHead; cur != NULL; cur = cur->m_next) {
		cur->OnCancel(err);
	}
	m_mutex.Unlock();
	for (;;) {
		SnsFbJobBase *cur = m_doneHead;
		while (cur != NULL && cur->m_state != 5) {
			cur = cur->m_next;
		}
		if (cur == NULL) {
			break;
		}
		if (cur->m_prev != NULL) {
			cur->m_prev->m_next = cur->m_next;
		} else {
			m_doneHead = cur->m_next;
		}
		if (cur->m_next != NULL) {
			cur->m_next->m_prev = cur->m_prev;
		} else {
			m_doneTail = cur->m_prev;
		}
		cur->Finish(cur->m_result);
		delete cur;
	}
}

void SnsFbJobQueue::Stop(void)
{
	CancelAll(NP_SNS_FB_JOB_ERROR_SHUTDOWN);
	if (m_thread != NULL) {
		m_thread->m_stop = true;
		m_stopping = true;
		if (m_cond.Signal() >= 0) {
			m_thread->Join(NULL);
		}
		m_thread->Delete();
		delete m_thread;
		m_thread = NULL;
	}
	m_cond.Term();
	m_mutex.Term();
}

int SnsFbJobQueue::Init(const char *name, int priority, unsigned int stackSize, unsigned int attr)
{
	(void)attr;
	int ret = npLwMutexCreate(reinterpret_cast<NpIpcLwMutex *>(&m_mutex), name, 0);
	if (ret < 0) {
		return ret;
	}
	ret = m_cond.Init(name, &m_mutex);
	if (ret >= 0) {
		m_thread = new SnsFbJobThread(this);
		if (m_thread != NULL) {
			ret = m_thread->Create(name, priority, stackSize);
			if (ret >= 0) {
				return 0;
			}
			delete m_thread;
			m_thread = NULL;
		}
		m_cond.Term();
	}
	m_mutex.Term();
	return ret;
}

int SnsFbJobQueue::Start(void)
{
	if (m_thread == NULL) {
		return NP_SNS_FB_JOB_ERROR_NO_THREAD;
	}
	m_stopping = false;
	int ret = m_thread->Start();
	if (ret < 0) {
		m_stopping = true;
		return ret;
	}
	return 0;
}

int SnsFbJobQueue::Enqueue(int reqId, SnsFbJobBase *job)
{
	if (m_stopping) {
		return NP_SNS_FB_JOB_ERROR_STOPPING;
	}
	m_mutex.Lock();
	SnsFbJobBase *cur;
	for (cur = m_waitHead; cur != NULL; cur = cur->m_next) {
		if (cur->m_reqId == reqId) {
			m_mutex.Unlock();
			return NP_SNS_FB_JOB_ERROR_DUPLICATE;
		}
	}
	for (cur = m_runHead; cur != NULL; cur = cur->m_next) {
		if (cur->m_reqId == reqId) {
			m_mutex.Unlock();
			return NP_SNS_FB_JOB_ERROR_DUPLICATE;
		}
	}
	for (cur = m_doneHead; cur != NULL; cur = cur->m_next) {
		if (cur->m_reqId == reqId) {
			m_mutex.Unlock();
			return NP_SNS_FB_JOB_ERROR_DUPLICATE;
		}
	}
	job->m_queue = this;
	job->m_reqId = reqId;
	job->m_next = NULL;
	job->m_prev = m_waitTail;
	job->m_state = 3;
	if (m_waitTail != NULL) {
		m_waitTail->m_next = job;
	}
	if (m_waitHead == NULL) {
		m_waitHead = job;
	}
	m_waitTail = job;
	m_mutex.Unlock();
	int ret = m_cond.Signal();
	return (ret >= 0) ? 0 : ret;
}

int SnsFbJobQueue::CancelJob(int reqId, int err)
{
	m_mutex.Lock();
	for (SnsFbJobBase *cur = m_waitHead; cur != NULL; cur = cur->m_next) {
		if (cur->m_reqId == reqId) {
			cur->OnCancel(err);
			m_mutex.Unlock();
			return 0;
		}
	}
	for (SnsFbJobBase *cur = m_runHead; cur != NULL; cur = cur->m_next) {
		if (cur->m_reqId == reqId) {
			cur->OnCancel(err);
			m_mutex.Unlock();
			return 0;
		}
	}
	m_mutex.Unlock();
	return NP_SNS_FB_JOB_ERROR_NOT_FOUND;
}

SnsFbJobBase *SnsFbJobQueue::DequeueNext(void)
{
	m_mutex.Lock();
	while (m_waitHead == NULL && !m_stopping) {
		m_cond.Wait(NULL);
	}
	SnsFbJobBase *job = m_waitHead;
	if (job != NULL) {
		m_waitHead = job->m_next;
		if (m_waitHead != NULL) {
			m_waitHead->m_prev = NULL;
		} else {
			m_waitTail = NULL;
		}
		job->m_state = 4;
		job->m_next = NULL;
		job->m_prev = m_runTail;
		if (m_runTail != NULL) {
			m_runTail->m_next = job;
		}
		if (m_runHead == NULL) {
			m_runHead = job;
		}
		m_runTail = job;
	}
	m_mutex.Unlock();
	return job;
}

void SnsFbJobQueue::CompleteJob(SnsFbJobBase *job)
{
	m_mutex.Lock();
	if (job->m_prev != NULL) {
		job->m_prev->m_next = job->m_next;
	} else {
		m_runHead = job->m_next;
	}
	if (job->m_next != NULL) {
		job->m_next->m_prev = job->m_prev;
	} else {
		m_runTail = job->m_prev;
	}
	job->m_state = 5;
	job->m_next = NULL;
	job->m_prev = m_doneTail;
	if (m_doneTail != NULL) {
		m_doneTail->m_next = job;
	}
	if (m_doneHead == NULL) {
		m_doneHead = job;
	}
	m_doneTail = job;
	m_mutex.Unlock();
}

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */
