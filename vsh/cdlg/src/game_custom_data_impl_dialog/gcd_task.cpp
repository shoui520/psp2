/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * TaskManager (SceGameCustomDataDlgTask) worker thread and serialized job queue.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

/* --- GcdTask --- */

GcdTask::GcdTask()
	: m_taskId(0),
	  m_canceled(false)
{
}

GcdTask::~GcdTask()
{
}

void GcdTask::NotifyDone(SceInt32 result)
{
	(void)result;
}

/* --- TaskManager --- */

TaskManager::TaskManager()
	: paf::thread::Thread(0x10000102, 0x8000, "SceGameCustomDataDlgTaskManager", NULL),
	  m_lock("SceGameCustomDataDlgTask", 0),
	  m_sema("SceGameCustomDataDlgTask", 0, 0x7FFFFFFF, 0),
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

SceInt32 TaskManager::Enqueue(const IntrusivePtr<GcdTask> &task)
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
	for (paf::list<IntrusivePtr<GcdTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ) {
		if ((*it).Get() != NULL && (taskType < 0 || (*it)->GetType() == taskType)) {
			(*it)->SetCanceled(true);
			(*it)->OnCancel();
			it = m_queue.erase(it);
		} else {
			++it;
		}
	}
	if (m_current.Get() != NULL && (taskType < 0 || m_current->GetType() == taskType)) {
		m_current->SetCanceled(true);
		m_current->OnCancel();
	}
	m_lock.Unlock();
}

void TaskManager::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	(void)ev;
}

void TaskManager::EntryFunction()
{
	while (m_running && !IsCanceled()) {
		m_sema.Acquire();
		if (!m_running || IsCanceled())
			break;

		IntrusivePtr<GcdTask> job;
		m_lock.Lock();
		if (m_queue.size() > 0) {
			job = m_queue.front();
			m_queue.pop_front();
			m_current = job;
		}
		m_lock.Unlock();

		if (job.Get() != NULL && !job->IsCanceled())
			job->Execute();

		m_lock.Lock();
		m_current.Reset(NULL);
		m_lock.Unlock();
	}
}

} /* namespace gcd_dlg */
