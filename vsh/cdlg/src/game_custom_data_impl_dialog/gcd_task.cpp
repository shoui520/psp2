/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * TaskManager background worker thread and serialized GcdTask queue.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

TaskManager::TaskManager()
	: paf::thread::Thread(0x10000102, 0x8000, "SceGameCustomDataDlgTaskManager", NULL),
	  m_lock("SceGameCustomDataDlgTask", 0),
	  m_sema("SceGameCustomDataDlgTask", 0, 256, 0),
	  m_started(false)
{
}

TaskManager::~TaskManager()
{
}

SceInt32 TaskManager::Start()
{
	if (paf::thread::Thread::Start() != 0)
		return -1;
	GetApp()->GetEventMgr().AddListener(this);
	m_started = true;
	return 0;
}

__attribute__((noinline)) IntrusivePtr<GcdTask> TaskManager::GetCurrentTask()
{
	IntrusivePtr<GcdTask> task;
	m_lock.Lock();
	task = m_current;
	m_lock.Unlock();
	return task;
}

void TaskManager::Stop()
{
	if (!m_started)
		return;
	GetApp()->GetEventMgr().RemoveListener(this);
	Cancel();
	m_lock.Lock();
	m_queue.clear();
	m_lock.Unlock();
	m_sema.Release();
	Join();
}

__attribute__((noinline)) void TaskManager::HandleCancelEvent(IntrusivePtr<DialogEvent> ev)
{
	IntrusivePtr<GcdTask> target(static_cast<GcdTask *>(ev->m_obj.Get()));
	if (target.Get() == NULL)
		return;

	IntrusivePtr<GcdTask> cur = GetCurrentTask();
	if (cur.Get() == NULL)
		return;

	if (cur.Get() == target.Get())
		GetApp()->GetServiceClient().AbortCurrent();
}

__attribute__((noinline)) SceInt32 TaskManager::OnSubEvent(IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_id == EV_TASK_CANCEL)
		HandleCancelEvent(ev);
	return 0;
}

SceInt32 TaskManager::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (ev->IsMainThread())
		return 0;
	return OnSubEvent(ev);
}

__attribute__((noinline)) IntrusivePtr<GcdTask> TaskManager::EnqueueInternal(IntrusivePtr<GcdTask> task, bool front)
{
	if (task.Get() == NULL)
		return IntrusivePtr<GcdTask>();

	m_lock.Lock();
	IntrusivePtr<GcdTask> cur = m_current;
	bool rejected = task->PruneQueueAndCurrent(m_queue, cur);
	if (rejected) {
		m_lock.Unlock();
		return IntrusivePtr<GcdTask>();
	}

	if (front)
		m_queue.push_front(task);
	else
		m_queue.push_back(task);
	m_sema.Release();
	IntrusivePtr<GcdTask> ret = task;
	m_lock.Unlock();
	return ret;
}

IntrusivePtr<GcdTask> TaskManager::Enqueue(IntrusivePtr<GcdTask> task)
{
	return EnqueueInternal(task, false);
}

void TaskManager::CancelByMask(SceInt32 mask)
{
	m_lock.Lock();
	for (paf::list<IntrusivePtr<GcdTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ) {
		if (((*it)->GetTypeBit() & mask) != 0)
			it = m_queue.erase(it);
		else
			++it;
	}
	if (m_current.Get() != NULL && (m_current->GetTypeBit() & mask) != 0)
		m_current->Cancel();
	m_lock.Unlock();
}

void TaskManager::RunTask(IntrusivePtr<GcdTask> task)
{
	IntrusivePtr<DialogEvent> ev(
		new DialogEvent(task->GetDoneEventId(), 0, 0, IntrusivePtr<RefObj>()));
	if (ev.Get() == NULL)
		return;

	SceInt32 res = task->Execute(ev);

	m_lock.Lock();
	m_current.Reset(NULL);
	m_lock.Unlock();

	if (IsCanceled())
		return;

	ev->m_valueA = res;
	ev->m_obj = IntrusivePtr<RefObj>(task.Get());
	GetApp()->GetEventMgr().PostMain(ev);
}

IntrusivePtr<GcdTask> TaskManager::PopNextTask()
{
	m_lock.Lock();
	IntrusivePtr<GcdTask> task;
	while (m_queue.size() != 0) {
		task = m_queue.front();
		if (task.Get() == NULL)
			break;
		m_queue.pop_front();
		if (!task->IsCanceled())
			break;
		task.Reset(NULL);
	}
	m_current = task;
	m_lock.Unlock();
	return task;
}

void TaskManager::EntryFunction()
{
	for (;;) {
		m_sema.Acquire();
		if (IsCanceled())
			break;

		IntrusivePtr<GcdTask> task = PopNextTask();
		if (task.Get() != NULL)
			RunTask(task);
	}
}

} /* namespace gcd_dlg */
