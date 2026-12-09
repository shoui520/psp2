/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * UpdateFlagTask (0x81023c44..0x81023e60).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class UpdateFlagTask : public SiTask {
public:
	__attribute__((noinline)) UpdateFlagTask(IntrusivePtr<SiInvitationEntry> entry,
						 SceUInt32 flagMask)
		: m_entry(entry),
		  m_flagMask(flagMask)
	{
	}
	virtual ~UpdateFlagTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_UPDATE_FLAG; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_UPDATE_FLAG_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_entry.Get() == NULL)
			return -1;
		if ((m_flagMask & 1u) != 0 && m_entry->GetInvitation()->IsSeen())
			m_flagMask &= ~1u;
		if ((m_flagMask & 2u) != 0 && m_entry->GetInvitation()->IsUsed())
			m_flagMask &= ~2u;
		if (m_flagMask == 0)
			return 0;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->UpdateInvitationFlag(
			m_entry->GetInvitation()->GetInvitationId(), m_flagMask);
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
	SceUInt32 m_flagMask;
};

} /* anonymous namespace */

SceInt32 EnqueueUpdateFlagTask(IntrusivePtr<SiInvitationEntry> entry, SceUInt32 flagMask)
{
	if (entry.Get() == NULL)
		return -1;
	UpdateFlagTask *task = new UpdateFlagTask(entry, flagMask);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

} /* namespace si_dlg */
