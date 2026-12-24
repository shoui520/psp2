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

WorkerBase::WorkerBase(MsgApiCore *core, const char *name, SceSize stackSize)
	: paf::thread::Thread(0x100000FB, stackSize, name, NULL)
	, m_core(core)
{
	m_queueMutex.Create(name);
	m_cancelMutex.Create((paf::string(name) + "Cancel").c_str());
	m_queueSema.Create(name, 0, 0x7FFFFFFF);
	Start();
}

WorkerBase::~WorkerBase()
{
	StopWorker();
}

void WorkerBase::StopWorker()
{
	Cancel();
	{
		ScopedLock lock(&m_queueMutex);
		if (m_currentTask)
			CancelActiveTask(m_currentTask->m_id, 0x10000);
	}
	m_queueSema.Signal();
	Join();
}

SceInt32 WorkerBase::CancelTask(SceInt32 taskId, SceUInt64 flags,
				IntrusivePtr<MsgApiTask> &outRemovedTask)
{
	ScopedLock lock(&m_queueMutex);
	for (paf::list<IntrusivePtr<MsgApiTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		if ((*it)->m_id == taskId) {
			IntrusivePtr<MsgApiTask> task = *it;
			task->m_cancelled = true;
			m_queue.erase(it);
			outRemovedTask = task;
			return 0;
		}
	}

	if (m_currentTask && m_currentTask->m_id == taskId) {
		m_currentTask->m_cancelled = true;
		return CancelActiveTask(m_currentTask->m_id, flags);
	}
	return 0;
}

void WorkerBase::Enqueue(IntrusivePtr<MsgApiTask> task)
{
	ScopedLock lock(&m_queueMutex);
	m_queue.push_back(task);
	m_queueSema.Signal();
}

bool WorkerBase::IsReady()
{
	return m_queueMutex.IsCreated() && m_queueSema.m_created && m_cancelMutex.IsCreated();
}

SceInt32 WorkerBase::CancelActiveTask(SceInt32 taskId, SceUInt64 flags)
{
	(void)taskId;
	(void)flags;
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
			if (m_queue.size() == 0)
				continue;
			m_currentTask = m_queue.front();
			m_queue.pop_front();
		}

		if (m_currentTask) {
			ProcessTask(m_currentTask.Get());
			ScopedLock lock(&m_queueMutex);
			m_currentTask = NULL;
		}
	}
	m_queue.clear();
}

} /* namespace msg_api */
