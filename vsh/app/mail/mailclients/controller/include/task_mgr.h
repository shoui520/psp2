/*
 * MailTask base class (0x81042630..0x81042720) and TaskManager (0x81047980..0x81047FBC).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_TASK_MGR_H
#define VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_TASK_MGR_H

#include <stdint.h>
#include <std/list>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/ref_obj.h>
#include <thread/thread.h>
#include "controller/include/mail_event.h"

namespace mail {

class GroupInfo;
class MessageInfo;

class MailTask : public paf::common::RefObj {
public:
	MailTask();
	virtual ~MailTask();

	virtual int32_t GetTaskType() const { return 0; }
	virtual int32_t CheckDuplicate(paf::list<paf::intrusive_ptr<MailTask> > &queue,
				       paf::intrusive_ptr<MailTask> currentTask) = 0;
	virtual int32_t Execute(paf::intrusive_ptr<MailEvent> event) = 0;
	virtual void Cancel();
	virtual bool IsBlockingTask() const { return false; }
	virtual bool IsSameTask(paf::intrusive_ptr<MailTask> other) const;

	uint32_t m_objectId;				/* +0x08 */
	paf::intrusive_ptr<GroupInfo> m_group;		/* +0x0C */
	paf::intrusive_ptr<MessageInfo> m_message;	/* +0x10 */
	paf::vector<paf::string> m_stringList;		/* +0x14 (16B) */
	int32_t m_requestId;				/* +0x24 (-1) */
	paf::string m_paramStr;				/* +0x28 (12B) */
	bool m_canceled;				/* +0x34 */
};

class TaskManagerBase : public paf::common::RefObj {
public:
	TaskManagerBase() : m_objectId(0) {}
	virtual ~TaskManagerBase() {}
	virtual int32_t OnStart() = 0;

	uint32_t m_objectId;
};

class TaskManager : public TaskManagerBase, public paf::thread::Thread {
public:
	TaskManager(const char *threadName, const char *mutexName, const char *semName);
	virtual ~TaskManager();

	int32_t StartThread();
	int32_t StopThread();
	virtual int32_t OnStart() { return 0; }

	void EnqueueTask(paf::intrusive_ptr<MailTask> task, bool pushFront);
	void PushBack(paf::intrusive_ptr<MailTask> task);
	void PushFront(paf::intrusive_ptr<MailTask> task);
	void CancelTasksByType(int32_t taskType);
	void CancelAllTasks();
	bool HasBlockingTask();
	bool HasTaskOfType(int32_t taskType);

	virtual void EntryFunction();

	/* Thread base at +0x0C (12B) */
	paf::intrusive_ptr<MailTask> m_currentTask;		/* +0x18 */
	paf::list<paf::intrusive_ptr<MailTask> > m_tasks;	/* +0x1C (12B) */
	paf::thread::Mutex m_mutex;				/* +0x28 (32B) */
	paf::thread::Semaphore m_sem;				/* +0x48 (4B) */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_TASK_MGR_H */
