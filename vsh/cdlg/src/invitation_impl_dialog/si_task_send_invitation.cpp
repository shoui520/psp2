/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SendInvitationTask (0x81023910..0x81023a18).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class SendInvitationTask : public SiTask {
public:
	SendInvitationTask() {}
	virtual ~SendInvitationTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SEND; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SEND_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->SendInvitation();
	}
};

} /* anonymous namespace */

SceInt32 EnqueueSendInvitationTask()
{
	SendInvitationTask *task = new SendInvitationTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

} /* namespace si_dlg */
