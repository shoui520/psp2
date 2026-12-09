/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * FetchDetailTask (0x810226dc..0x8102290c).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class FetchDetailTask : public SiTask {
public:
	__attribute__((noinline)) FetchDetailTask(IntrusivePtr<SiInvitationEntry> entry,
						  IntrusivePtr<SiSessionEntry> session)
	{
		m_entry = entry;
		m_session = session;
	}
	virtual ~FetchDetailTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_DETAIL; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_DETAIL_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL)
			return -1;
		return GetApp()->GetServiceClient()->FetchInvitationDetail(
			m_entry->GetInvitation()->GetInvitationId());
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
	IntrusivePtr<SiSessionEntry> m_session;
};

} /* anonymous namespace */

IntrusivePtr<SiTask> EnqueueFetchDetailTask(IntrusivePtr<SiInvitationEntry> entry,
					    IntrusivePtr<SiSessionEntry> session)
{
	FetchDetailTask *task = new FetchDetailTask(entry, session);
	if (task == NULL)
		return IntrusivePtr<SiTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
}

} /* namespace si_dlg */
