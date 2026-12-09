/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * FetchIndexIconTask (0x81022524..0x810226dc).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class FetchIndexIconTask : public SiTask {
public:
	__attribute__((noinline)) explicit FetchIndexIconTask(IntrusivePtr<SiInvitationEntry> entry)
		: m_entry(entry)
	{
	}
	virtual ~FetchIndexIconTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INDEX_ICON; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INDEX_ICON_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_entry.Get() == NULL)
			return -1;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchIndexIcon(
			m_entry->GetInvitation()->GetInvitationId());
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
};

} /* anonymous namespace */

IntrusivePtr<SiTask> EnqueueFetchIndexIconTask(IntrusivePtr<SiInvitationEntry> entry)
{
	if (entry.Get() == NULL || !entry->GetInvitation()->HasIndexIcon())
		return IntrusivePtr<SiTask>();
	FetchIndexIconTask *task = new FetchIndexIconTask(entry);
	if (task == NULL)
		return IntrusivePtr<SiTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
}

} /* namespace si_dlg */
