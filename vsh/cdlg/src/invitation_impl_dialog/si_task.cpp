/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * TaskManager (SceSessionInvitationDlgTaskManager) & SiTask base class.
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

/* --- SiTask --- */

SiTask::SiTask()
	: m_taskId(0),
	  m_canceled(false)
{
}

SiTask::~SiTask()
{
}

void SiTask::NotifyDone(SceInt32 result)
{
	(void)result;
}

/* --- TaskManager --- */

TaskManager::TaskManager()
	: paf::thread::Thread(0x10000102, 0x4000, "SceSessionInvitationDlgTaskManager", NULL),
	  m_lock("SceSessionInvitationDlgTask", 0),
	  m_sema("SceSessionInvitationDlgTask", 0, 0x7FFFFFFF, 0),
	  m_nextTaskId(1),
	  m_running(false)
{
}

TaskManager::~TaskManager()
{
	Stop();
}

SceInt32 TaskManager::Start()
{
	if (m_running)
		return SCE_OK;
	m_running = true;
	return paf::thread::Thread::Start();
}

void TaskManager::Stop()
{
	if (!m_running)
		return;

	m_running = false;
	CancelTasks(-1);
	Cancel();
	m_sema.Release();
	Join();

	m_lock.Lock();
	m_queue.clear();
	m_current.Reset(NULL);
	m_lock.Unlock();
}

SceInt32 TaskManager::Enqueue(const IntrusivePtr<SiTask> &task)
{
	if (task.Get() == NULL || !m_running)
		return -1;

	m_lock.Lock();
	SceInt32 id = m_nextTaskId++;
	task->SetTaskId(id);
	m_queue.push_back(task);
	m_lock.Unlock();

	m_sema.Release();
	return id;
}

void TaskManager::CancelTasks(SceInt32 taskType)
{
	m_lock.Lock();
	for (paf::list<IntrusivePtr<SiTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		if (it->Get() != NULL &&
		    (taskType < 0 || (*it)->GetType() == taskType)) {
			(*it)->SetCanceled(true);
			(*it)->OnCancel();
		}
	}
	if (m_current.Get() != NULL &&
	    (taskType < 0 || m_current->GetType() == taskType)) {
		m_current->SetCanceled(true);
		m_current->OnCancel();
	}
	m_lock.Unlock();
}

void TaskManager::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL)
		return;
	if (ev->m_id == EV_TASK_CANCEL)
		CancelTasks(static_cast<SceInt32>(ev->m_valueA));
}

void TaskManager::EntryFunction()
{
	while (m_running && !IsCanceled()) {
		m_sema.Acquire();
		if (!m_running || IsCanceled())
			break;

		IntrusivePtr<SiTask> task;
		m_lock.Lock();
		if (m_queue.size() > 0) {
			task = m_queue.front();
			m_queue.pop_front();
			m_current = task;
		}
		m_lock.Unlock();

		if (task.Get() != NULL && !task->IsCanceled())
			task->Execute();

		m_lock.Lock();
		m_current.Reset(NULL);
		m_lock.Unlock();
	}
}

} /* namespace si_dlg */
