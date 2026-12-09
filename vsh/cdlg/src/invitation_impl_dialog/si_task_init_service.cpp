/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InitServiceTask (0x81023b20..0x81023c44).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class InitServiceTask : public SiTask {
public:
	InitServiceTask() {}
	virtual ~InitServiceTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INIT; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INIT_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		SceInt32 ret = GetApp()->GetServiceClient()->Initialize();
		if (si_core::CheckMessagesDbCorrupt())
			GetApp()->GetDataMgr()->SetDbCorrupt(true);
		return ret;
	}
};

} /* anonymous namespace */

SceInt32 EnqueueInitServiceTask()
{
	InitServiceTask *task = new InitServiceTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

} /* namespace si_dlg */
