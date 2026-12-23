#include <common/main_thread_call_list.h>
#include "quick_signup_task.h"

extern "C" {
int SceNpManager_27112D01();
int SceNpManager_E41932D4(int *handle, int flags);
int SceNpManager_D1D191FB(int handle);
int SceNpManager_96534006(int handle, int *result);
int SceNpManager_FAEA7A73();
int SceNpManager_EB16514C(int handle);
}

using paf::common::MainThreadCallList;

class QuickSignupClockTask : public TaskBase {
public:
	explicit QuickSignupClockTask(Callback1<int32_t> *callback)
		: TaskBase(callback), m_handle(0), m_canceled(false)
	{
	}

	virtual ~QuickSignupClockTask();
	virtual void Start();
	virtual void Abort();

private:
	static void Poll(void *userData);
	int m_handle;
	bool m_canceled;
};

void QuickSignupStartClockTask(Callback1<int32_t> *callback)
{
	SigninExtTaskStart(new QuickSignupClockTask(callback));
}

void QuickSignupClockTask::Poll(void *userData)
{
	QuickSignupClockTask *task = static_cast<QuickSignupClockTask *>(userData);
	int result = 0;
	if (SceNpManager_D1D191FB(task->m_handle) == 2) {
		int status = SceNpManager_96534006(task->m_handle, &result);
		if (status < 0)
			result = status;
		task->m_handle = 0;
		SceNpManager_FAEA7A73();
		if (task->m_canceled)
			result = -1;
		MainThreadCallList::Unregister(Poll, task);
		task->Complete(result);
	}
}

QuickSignupClockTask::~QuickSignupClockTask()
{
}

void QuickSignupClockTask::Start()
{
	int status = SceNpManager_27112D01();
	if (status < 0) {
		Complete(status);
		return;
	}
	status = SceNpManager_E41932D4(&m_handle, 0);
	if (status < 0) {
		Complete(status);
		return;
	}
	MainThreadCallList::Register(Poll, this);
}

void QuickSignupClockTask::Abort()
{
	m_canceled = true;
	if (m_handle != 0)
		SceNpManager_EB16514C(m_handle);
}
