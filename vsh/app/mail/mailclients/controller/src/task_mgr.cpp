/*
 * TaskManager implementation (0x81047980..0x81047FBC).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "controller/include/task_mgr.h"
#include "manager/include/group_info.h"
#include "data/include/message_info.h"

using namespace paf;
using namespace paf::common;

namespace mail {

class MailPlugin;

MailTask::MailTask()
	: RefObj()
	, m_objectId(0)
	, m_group()
	, m_message()
	, m_stringList()
	, m_requestId(-1)
	, m_paramStr()
	, m_canceled(false)
{
}

MailTask::~MailTask()
{
}

void MailTask::Cancel()
{
	m_canceled = true;
}

bool MailTask::IsSameTask(intrusive_ptr<MailTask> other) const
{
	if (other.get() == NULL)
		return false;
	if (other->GetTaskType() != GetTaskType())
		return false;
	return other->m_group.get() == m_group.get() &&
	       other->m_message.get() == m_message.get();
}

TaskManager::TaskManager(const char *threadName, const char *mutexName, const char *semName)
	: TaskManagerBase()
	, paf::thread::Thread(0x10000103, 0x4000, threadName, NULL)
	, m_currentTask()
	, m_tasks()
	, m_mutex(mutexName, 0)
	, m_sem(semName, 0, 255, 0)
{
}

TaskManager::~TaskManager()
{
}

int32_t TaskManager::StartThread()
{
	return Start();
}

int32_t TaskManager::StopThread()
{
	Cancel();
	{
		thread::MutexLock lock(&m_mutex);
		if (m_currentTask.get() != NULL)
			m_currentTask->Cancel();
	}
	m_sem.Release();
	Join();
	return 0;
}

void TaskManager::EnqueueTask(intrusive_ptr<MailTask> task, bool pushFront)
{
	thread::MutexLock lock(&m_mutex);
	int32_t dup = task->CheckDuplicate(m_tasks, m_currentTask);
	if (dup == 0) {
		if (pushFront)
			m_tasks.push_front(task);
		else
			m_tasks.push_back(task);
		m_sem.Release();
	}
}

void TaskManager::PushBack(intrusive_ptr<MailTask> task)
{
	EnqueueTask(task, false);
}

void TaskManager::PushFront(intrusive_ptr<MailTask> task)
{
	EnqueueTask(task, true);
}

void TaskManager::CancelTasksByType(int32_t taskType)
{
	thread::MutexLock lock(&m_mutex);
	for (list<intrusive_ptr<MailTask> >::iterator it = m_tasks.begin();
	     it != m_tasks.end(); ) {
		if ((*it)->GetTaskType() == taskType)
			it = m_tasks.erase(it);
		else
			++it;
	}
	if (m_currentTask.get() != NULL && m_currentTask->GetTaskType() == taskType) {
		m_currentTask->Cancel();
		m_currentTask = NULL;
	}
}

void TaskManager::CancelAllTasks()
{
	thread::MutexLock lock(&m_mutex);
	if (m_currentTask.get() != NULL) {
		m_currentTask->Cancel();
		m_currentTask = NULL;
	}
	m_tasks.clear();
}

bool TaskManager::HasBlockingTask()
{
	thread::MutexLock lock(&m_mutex);
	if (m_currentTask.get() != NULL && m_currentTask->IsBlockingTask()) {
		return true;
	}
	for (list<intrusive_ptr<MailTask> >::iterator it = m_tasks.begin();
	     it != m_tasks.end(); ++it) {
		intrusive_ptr<MailTask> task = *it;
		if (task.get() != NULL && task->IsBlockingTask()) {
			return true;
		}
	}
	return false;
}

bool TaskManager::HasTaskOfType(int32_t taskType)
{
	thread::MutexLock lock(&m_mutex);
	if (m_currentTask.get() != NULL && m_currentTask->GetTaskType() == taskType) {
		return true;
	}
	for (list<intrusive_ptr<MailTask> >::iterator it = m_tasks.begin();
	     it != m_tasks.end(); ++it) {
		intrusive_ptr<MailTask> task = *it;
		if (task.get() != NULL && task->GetTaskType() == taskType) {
			return true;
		}
	}
	return false;
}

void TaskManager::EntryFunction()
{
	while (true) {
		m_sem.Acquire();
		if (IsCanceled())
			break;

		m_mutex.Lock();
		if (m_tasks.size() == 0) {
			m_mutex.Unlock();
			continue;
		}

		intrusive_ptr<MailTask> task = m_tasks.front();
		m_tasks.pop_front();
		m_currentTask = task;
		m_mutex.Unlock();

		if (task.get() != NULL) {
			intrusive_ptr<MailEvent> ev(
				new MailEvent(4, 0, 0, 0, 0, intrusive_ptr<RefObj>(NULL)));
			if (ev.get() != NULL) {
				int32_t res = task->Execute(ev);
				m_mutex.Lock();
				m_currentTask = NULL;
				m_mutex.Unlock();
				if (!IsCanceled()) {
					ev->m_valueA = (int64_t)res;
					ev->m_obj = task;
					MailEventManager *evMgr =
						&PsnMailPlugin::GetInstance()->m_eventMgr;
					evMgr->EnqueueMainEvent(ev);
				}
			}
		}
	}
}

} /* namespace mail */
