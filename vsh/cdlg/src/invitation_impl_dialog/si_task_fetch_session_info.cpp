/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * FetchSessionInfoTask (0x81022bb2..0x81022d14).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class FetchSessionInfoTask : public SiTask {
public:
	__attribute__((noinline)) explicit FetchSessionInfoTask(const paf::string &sessionId)
		: m_sessionId(sessionId)
	{
	}
	virtual ~FetchSessionInfoTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SESSION_INFO; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SESSION_INFO_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		const char *sid = NULL;
		if (!m_sessionId.empty()) {
			sid = m_sessionId.c_str();
		} else if (m_session.Get() != NULL) {
			sid = m_session->GetSession()->GetSessionId();
		} else if (m_entry.Get() != NULL) {
			sid = m_entry->GetSessionId().c_str();
		} else {
			return -1;
		}
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchSessionInfo(sid);
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
	IntrusivePtr<SiSessionEntry> m_session;
	paf::string m_sessionId;
};

} /* anonymous namespace */

SceInt32 EnqueueFetchSessionInfoTask(const paf::string &sessionId)
{
	FetchSessionInfoTask *task = new FetchSessionInfoTask(sessionId);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

} /* namespace si_dlg */
