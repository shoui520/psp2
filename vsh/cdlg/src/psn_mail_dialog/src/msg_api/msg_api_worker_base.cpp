/*
 * Implementation of msg_api::WorkerBase (separate TU so derived workers call
 * WorkerBase::C2/D2 out-of-line rather than inlining the subobject thunks).
 */
#include <stddef.h>
#include <scetypes.h>
#include "msg_api_workers.h"

namespace paf {
template <>
__attribute__((noinline)) void
list<msg_api::IntrusivePtr<msg_api::MsgApiTask>,
     allocator<msg_api::IntrusivePtr<msg_api::MsgApiTask> > >::clear()
{
	if (head != NULL) {
		_Node *cur = head->next;
		while (cur != head) {
			_Node *next = cur->next;
			destroy(&cur->value);
			operator delete(cur);
			cur = next;
		}
		head->prev = head;
		head->next = head;
		count = 0;
	}
}
}

namespace msg_api {

WorkerBase::WorkerBase(const char *name, SceSize stackSize, MsgApiCore *core)
	: paf::thread::Thread(0x100000FB, stackSize, name, NULL)
	, m_core(core)
	, m_initialized(false)
{
	if (m_queueMutex.Create(name) == 0 &&
	    m_queueSema.Create(name, 0, 256) == 0) {
		paf::string cancelName = paf::string(name) + "Cancel";
		if (m_cancelMutex.Create(cancelName.c_str()) == 0)
			m_initialized = true;
	}
}

WorkerBase::~WorkerBase()
{
	StopWorker();
}

bool WorkerBase::StartWorker()
{
	if (!m_initialized)
		return false;
	return paf::thread::Thread::Start() == 0;
}

void WorkerBase::StopWorker()
{
	Cancel();
	{
		ScopedLock lock(&m_queueMutex);
		if (m_currentTask)
			CancelActiveTask(m_currentTask->m_id, 0x10000, 0);
	}
	m_queueSema.Signal();
	Join();
}

void WorkerBase::Enqueue(const IntrusivePtr<MsgApiTask> &task)
{
	ScopedLock lock(&m_queueMutex);
	m_queue.push_back(task);
	m_queueSema.Signal();
}

SceInt32 WorkerBase::CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra)
{
	(void)taskId;
	(void)reason;
	(void)extra;
	return 0;
}

SceInt32 WorkerBase::CancelTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra,
				IntrusivePtr<MsgApiTask> *outRemovedTask)
{
	ScopedLock lock(&m_queueMutex);
	for (paf::list<IntrusivePtr<MsgApiTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		IntrusivePtr<MsgApiTask> task = *it;
		if (task && task->m_id == taskId) {
			task->m_cancelled = true;
			m_queue.erase(it);
			if (outRemovedTask != NULL)
				*outRemovedTask = task;
			return 0;
		}
	}

	if (m_currentTask && m_currentTask->m_id == taskId) {
		m_currentTask->m_cancelled = true;
		return CancelActiveTask(m_currentTask->m_id, reason, extra);
	}
	return 0;
}

void WorkerBase::EntryFunction()
{
	for (;;) {
		m_queueSema.Wait(NULL);
		if (IsCanceled())
			break;

		{
			ScopedLock lock(&m_queueMutex);
			if (m_queue.size() != 0) {
				m_currentTask = m_queue.front();
				m_queue.pop_front();
			}
		}

		if (m_currentTask) {
			ProcessTask(m_currentTask.Get());
			ScopedLock lock(&m_queueMutex);
			m_currentTask.Reset(NULL);
		}
	}
	ScopedLock lock(&m_queueMutex);
	m_queue.clear();
}

} /* namespace msg_api */
