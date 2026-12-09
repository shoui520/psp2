/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * FetchSessionImageTask (0x8102290c..0x81022bb2).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class FetchSessionImageTask : public SiTask {
public:
	__attribute__((noinline)) explicit FetchSessionImageTask(IntrusivePtr<SiSessionEntry> session)
		: m_session(session)
	{
	}
	explicit FetchSessionImageTask(const paf::string &sessionId)
		: m_sessionId(sessionId)
	{
	}
	virtual ~FetchSessionImageTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SESSION_IMAGE; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SESSION_IMAGE_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_session.Get() == NULL && m_sessionId.empty())
			return -1;
		const char *sid = m_sessionId.c_str();
		if (m_session.Get() != NULL)
			sid = m_session->GetSession()->GetSessionId();
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchSessionImage(sid);
	}

private:
	IntrusivePtr<SiSessionEntry> m_session;
	paf::string m_sessionId;
};

} /* anonymous namespace */

IntrusivePtr<SiTask> EnqueueFetchSessionImageTask(IntrusivePtr<SiSessionEntry> session)
{
	if (session.Get() == NULL)
		return IntrusivePtr<SiTask>();
	FetchSessionImageTask *task = new FetchSessionImageTask(session);
	if (task == NULL)
		return IntrusivePtr<SiTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
}

SceInt32 EnqueueFetchSessionImageTask(const paf::string &sessionId)
{
	if (sessionId.empty())
		return -1;
	FetchSessionImageTask *task = new FetchSessionImageTask(sessionId);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

} /* namespace si_dlg */
