/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * TaskManager background worker thread and serialized SiTask queue.
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

TaskManager::TaskManager()
	: paf::thread::Thread(0x10000102, 0x8000, "SceSessionInvitationDlgTaskManager", NULL),
	  m_lock("SceSessionInvitationDlgTask", 0),
	  m_sema("SceSessionInvitationDlgTask", 0, 256, 0),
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

__attribute__((noinline)) IntrusivePtr<SiTask> TaskManager::GetCurrentTask()
{
	IntrusivePtr<SiTask> task;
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
	IntrusivePtr<SiTask> target(static_cast<SiTask *>(ev->m_obj.Get()));
	if (target.Get() == NULL)
		return;

	IntrusivePtr<SiTask> cur = GetCurrentTask();
	if (cur.Get() == NULL)
		return;

	if (cur.Get() == target.Get())
		GetApp()->GetServiceClient()->AbortCurrent();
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

__attribute__((noinline)) IntrusivePtr<SiTask> TaskManager::EnqueueInternal(IntrusivePtr<SiTask> task, bool front)
{
	if (task.Get() == NULL)
		return IntrusivePtr<SiTask>();

	m_lock.Lock();
	IntrusivePtr<SiTask> cur = m_current;
	bool rejected = task->PruneQueueAndCurrent(m_queue, cur);
	if (rejected) {
		m_lock.Unlock();
		return IntrusivePtr<SiTask>();
	}

	if (front)
		m_queue.push_front(task);
	else
		m_queue.push_back(task);
	m_sema.Release();
	IntrusivePtr<SiTask> ret = task;
	m_lock.Unlock();
	return ret;
}

IntrusivePtr<SiTask> TaskManager::Enqueue(IntrusivePtr<SiTask> task)
{
	return EnqueueInternal(task, false);
}

void TaskManager::CancelByMask(SceInt32 mask)
{
	m_lock.Lock();
	for (paf::list<IntrusivePtr<SiTask> >::iterator it = m_queue.begin();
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

bool TaskManager::HasTaskByMask(SceInt32 mask)
{
	m_lock.Lock();
	if (m_current.Get() != NULL && m_current->GetTypeBit() == mask) {
		m_lock.Unlock();
		return true;
	}
	for (paf::list<IntrusivePtr<SiTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		IntrusivePtr<SiTask> item = *it;
		if (item.Get() != NULL && item->GetTypeBit() == mask) {
			m_lock.Unlock();
			return true;
		}
	}
	m_lock.Unlock();
	return false;
}

void TaskManager::RunTask(IntrusivePtr<SiTask> task)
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

IntrusivePtr<SiTask> TaskManager::PopNextTask()
{
	m_lock.Lock();
	IntrusivePtr<SiTask> task;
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

		IntrusivePtr<SiTask> task = PopNextTask();
		if (task.Get() != NULL)
			RunTask(task);
	}
}

} /* namespace si_dlg */
